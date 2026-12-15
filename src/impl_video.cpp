#include "impl_core.hpp"

#include "impl_video.hpp"

#include "impl_device.hpp"
#include "impl_command_recorder.hpp"
#include "impl_instance.hpp"

#include <span>
#include <cstring>
#include <bit>

// --- Begin Helpers ---

namespace
{
    constexpr u8 VIDEO_CODEC_INDEX_H264 = 0;

    // Vulkan profile chain built from a daxa_VideoProfile. Must stay at a fixed address while in use (self referencing pNext).
    struct VideoProfileChain
    {
        VkVideoDecodeH264ProfileInfoKHR h264 = {};
        VkVideoProfileInfoKHR profile = {};
        VkVideoProfileListInfoKHR list = {};

        VideoProfileChain() = default;
        VideoProfileChain(VideoProfileChain const &) = delete;
        auto operator=(VideoProfileChain const &) -> VideoProfileChain & = delete;

        auto initialize(daxa_VideoProfile const & daxa_profile) -> daxa_Result
        {
            if (daxa_profile.codec.index != VIDEO_CODEC_INDEX_H264)
            {
                return DAXA_RESULT_ERROR_VIDEO_PROFILE_CODEC_NOT_SUPPORTED_KHR;
            }
            h264 = VkVideoDecodeH264ProfileInfoKHR{
                .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_PROFILE_INFO_KHR,
                .pNext = nullptr,
                .stdProfileIdc = static_cast<StdVideoH264ProfileIdc>(daxa_profile.codec.values.h264.profile_idc),
                .pictureLayout = static_cast<VkVideoDecodeH264PictureLayoutFlagBitsKHR>(daxa_profile.codec.values.h264.picture_layout),
            };
            profile = VkVideoProfileInfoKHR{
                .sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_INFO_KHR,
                .pNext = &h264,
                .videoCodecOperation = VK_VIDEO_CODEC_OPERATION_DECODE_H264_BIT_KHR,
                .chromaSubsampling = static_cast<VkVideoChromaSubsamplingFlagsKHR>(daxa_profile.chroma_subsampling),
                .lumaBitDepth = to_vk_bit_depth(daxa_profile.luma_bit_depth),
                .chromaBitDepth = to_vk_bit_depth(daxa_profile.chroma_bit_depth),
            };
            list = VkVideoProfileListInfoKHR{
                .sType = VK_STRUCTURE_TYPE_VIDEO_PROFILE_LIST_INFO_KHR,
                .pNext = nullptr,
                .profileCount = 1,
                .pProfiles = &profile,
            };
            if (profile.lumaBitDepth == VK_VIDEO_COMPONENT_BIT_DEPTH_INVALID_KHR)
            {
                return DAXA_RESULT_ERROR_VIDEO_PROFILE_FORMAT_NOT_SUPPORTED_KHR;
            }
            return DAXA_RESULT_SUCCESS;
        }

        static auto to_vk_bit_depth(u32 bits) -> VkVideoComponentBitDepthFlagsKHR
        {
            switch (bits)
            {
            case 8: return VK_VIDEO_COMPONENT_BIT_DEPTH_8_BIT_KHR;
            case 10: return VK_VIDEO_COMPONENT_BIT_DEPTH_10_BIT_KHR;
            case 12: return VK_VIDEO_COMPONENT_BIT_DEPTH_12_BIT_KHR;
            default: return VK_VIDEO_COMPONENT_BIT_DEPTH_INVALID_KHR;
            }
        }
    };

    auto video_supported(daxa_Device self) -> bool
    {
        return (self->properties.implicit_features & DAXA_IMPLICIT_FEATURE_FLAG_VIDEO_DECODE) != 0 &&
               self->video.vkCreateVideoSessionKHR != nullptr;
    }

    // Queries the Vulkan capabilities for a profile and converts them. Also returns the std header version for session creation.
    auto query_decode_capabilities(daxa_Device self, VideoProfileChain const & chain, daxa_VideoDecodeCapabilities & out, VkExtensionProperties * out_std_header) -> daxa_Result
    {
        VkVideoDecodeH264CapabilitiesKHR h264 = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_CAPABILITIES_KHR, .pNext = nullptr, .maxLevelIdc = {}, .fieldOffsetGranularity = {}};
        VkVideoDecodeCapabilitiesKHR decode = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_CAPABILITIES_KHR, .pNext = &h264, .flags = {}};
        VkVideoCapabilitiesKHR caps = {};
        caps.sType = VK_STRUCTURE_TYPE_VIDEO_CAPABILITIES_KHR;
        caps.pNext = &decode;
        auto const result = static_cast<daxa_Result>(self->video.vkGetPhysicalDeviceVideoCapabilitiesKHR(self->vk_physical_device, &chain.profile, &caps));
        if (result != DAXA_RESULT_SUCCESS)
        {
            return result;
        }
        out = daxa_VideoDecodeCapabilities{};
        out.min_coded_extent = caps.minCodedExtent;
        out.max_coded_extent = caps.maxCodedExtent;
        out.picture_access_granularity = caps.pictureAccessGranularity;
        out.min_bitstream_buffer_offset_alignment = caps.minBitstreamBufferOffsetAlignment;
        out.min_bitstream_buffer_size_alignment = caps.minBitstreamBufferSizeAlignment;
        out.max_dpb_slots = caps.maxDpbSlots;
        out.max_active_reference_pictures = caps.maxActiveReferencePictures;
        out.dpb_and_output_coincide = static_cast<daxa_Bool8>((decode.flags & VK_VIDEO_DECODE_CAPABILITY_DPB_AND_OUTPUT_COINCIDE_BIT_KHR) != 0);
        out.dpb_and_output_distinct = static_cast<daxa_Bool8>((decode.flags & VK_VIDEO_DECODE_CAPABILITY_DPB_AND_OUTPUT_DISTINCT_BIT_KHR) != 0);
        out.codec.index = VIDEO_CODEC_INDEX_H264;
        out.codec.values.h264 = daxa_H264DecodeCapabilities{
            .max_level_idc = static_cast<daxa_H264LevelIdc>(h264.maxLevelIdc),
            .field_offset_granularity = h264.fieldOffsetGranularity,
        };
        if (out_std_header != nullptr)
        {
            *out_std_header = caps.stdHeaderVersion;
        }
        return DAXA_RESULT_SUCCESS;
    }

    auto make_picture_resource(daxa_Device device, daxa_VideoPictureResource const & picture) -> VkVideoPictureResourceInfoKHR
    {
        return VkVideoPictureResourceInfoKHR{
            .sType = VK_STRUCTURE_TYPE_VIDEO_PICTURE_RESOURCE_INFO_KHR,
            .pNext = nullptr,
            .codedOffset = picture.coded_offset,
            .codedExtent = picture.coded_extent,
            .baseArrayLayer = picture.array_layer,
            // The default view spans all array layers (2D_ARRAY for layered images), array_layer selects the picture.
            .imageViewBinding = device->slot(picture.image).view_slot.vk_image_view,
        };
    }
    // --- H.264 conversion: daxa codec structs -> Vulkan video std structs ---
    // Enum values and flag bitfields are identical (asserted in cpp_wrapper.cpp), the rest is copied field by field.

    template <typename STD_T, typename DAXA_T>
    auto to_std_flags(DAXA_T const & flags) -> STD_T
    {
        static_assert(sizeof(STD_T) == sizeof(DAXA_T));
        return std::bit_cast<STD_T>(flags);
    }

    auto to_std(daxa_H264ScalingLists const & in) -> StdVideoH264ScalingLists
    {
        StdVideoH264ScalingLists out = {};
        out.scaling_list_present_mask = in.scaling_list_present_mask;
        out.use_default_scaling_matrix_mask = in.use_default_scaling_matrix_mask;
        static_assert(sizeof(out.ScalingList4x4) == sizeof(in.scaling_list_4x4) && sizeof(out.ScalingList8x8) == sizeof(in.scaling_list_8x8));
        std::memcpy(out.ScalingList4x4, in.scaling_list_4x4, sizeof(out.ScalingList4x4));
        std::memcpy(out.ScalingList8x8, in.scaling_list_8x8, sizeof(out.ScalingList8x8));
        return out;
    }

    auto to_std(daxa_H264HrdParameters const & in) -> StdVideoH264HrdParameters
    {
        StdVideoH264HrdParameters out = {};
        out.cpb_cnt_minus1 = in.cpb_cnt_minus1;
        out.bit_rate_scale = in.bit_rate_scale;
        out.cpb_size_scale = in.cpb_size_scale;
        static_assert(sizeof(out.bit_rate_value_minus1) == sizeof(in.bit_rate_value_minus1) && sizeof(out.cbr_flag) == sizeof(in.cbr_flag));
        std::memcpy(out.bit_rate_value_minus1, in.bit_rate_value_minus1, sizeof(out.bit_rate_value_minus1));
        std::memcpy(out.cpb_size_value_minus1, in.cpb_size_value_minus1, sizeof(out.cpb_size_value_minus1));
        std::memcpy(out.cbr_flag, in.cbr_flag, sizeof(out.cbr_flag));
        out.initial_cpb_removal_delay_length_minus1 = in.initial_cpb_removal_delay_length_minus1;
        out.cpb_removal_delay_length_minus1 = in.cpb_removal_delay_length_minus1;
        out.dpb_output_delay_length_minus1 = in.dpb_output_delay_length_minus1;
        out.time_offset_length = in.time_offset_length;
        return out;
    }

    // Owns everything the Vulkan SPS/PPS point to. Must stay at a fixed address while the std structs are in use.
    struct StdParameterSets
    {
        StdVideoH264SequenceParameterSet sps = {};
        StdVideoH264ScalingLists sps_scaling_lists = {};
        StdVideoH264SequenceParameterSetVui vui = {};
        StdVideoH264HrdParameters hrd = {};
        StdVideoH264PictureParameterSet pps = {};
        StdVideoH264ScalingLists pps_scaling_lists = {};

        StdParameterSets() = default;
        StdParameterSets(StdParameterSets const &) = delete;
        auto operator=(StdParameterSets const &) -> StdParameterSets & = delete;

        void initialize(daxa_H264SequenceParameterSet const & in_sps, daxa_H264PictureParameterSet const & in_pps)
        {
            sps.flags = to_std_flags<StdVideoH264SpsFlags>(in_sps.flags);
            sps.profile_idc = static_cast<StdVideoH264ProfileIdc>(in_sps.profile_idc);
            sps.level_idc = static_cast<StdVideoH264LevelIdc>(in_sps.level_idc);
            sps.chroma_format_idc = static_cast<StdVideoH264ChromaFormatIdc>(in_sps.chroma_format_idc);
            sps.seq_parameter_set_id = in_sps.seq_parameter_set_id;
            sps.bit_depth_luma_minus8 = in_sps.bit_depth_luma_minus8;
            sps.bit_depth_chroma_minus8 = in_sps.bit_depth_chroma_minus8;
            sps.log2_max_frame_num_minus4 = in_sps.log2_max_frame_num_minus4;
            sps.pic_order_cnt_type = static_cast<StdVideoH264PocType>(in_sps.pic_order_cnt_type);
            sps.offset_for_non_ref_pic = in_sps.offset_for_non_ref_pic;
            sps.offset_for_top_to_bottom_field = in_sps.offset_for_top_to_bottom_field;
            sps.log2_max_pic_order_cnt_lsb_minus4 = in_sps.log2_max_pic_order_cnt_lsb_minus4;
            sps.num_ref_frames_in_pic_order_cnt_cycle = static_cast<u8>(in_sps.offset_for_ref_frame_count);
            sps.max_num_ref_frames = in_sps.max_num_ref_frames;
            sps.pic_width_in_mbs_minus1 = in_sps.pic_width_in_mbs_minus1;
            sps.pic_height_in_map_units_minus1 = in_sps.pic_height_in_map_units_minus1;
            sps.frame_crop_left_offset = in_sps.frame_crop_left_offset;
            sps.frame_crop_right_offset = in_sps.frame_crop_right_offset;
            sps.frame_crop_top_offset = in_sps.frame_crop_top_offset;
            sps.frame_crop_bottom_offset = in_sps.frame_crop_bottom_offset;
            sps.pOffsetForRefFrame = in_sps.offset_for_ref_frame_count > 0 ? in_sps.offset_for_ref_frame : nullptr;
            if (in_sps.scaling_lists.has_value)
            {
                sps_scaling_lists = to_std(in_sps.scaling_lists.value);
                sps.pScalingLists = &sps_scaling_lists;
            }
            if (in_sps.vui.has_value)
            {
                auto const & in_vui = in_sps.vui.value;
                vui.flags = to_std_flags<StdVideoH264SpsVuiFlags>(in_vui.flags);
                vui.aspect_ratio_idc = static_cast<StdVideoH264AspectRatioIdc>(in_vui.aspect_ratio_idc);
                vui.sar_width = in_vui.sar_width;
                vui.sar_height = in_vui.sar_height;
                vui.video_format = in_vui.video_format;
                vui.colour_primaries = in_vui.colour_primaries;
                vui.transfer_characteristics = in_vui.transfer_characteristics;
                vui.matrix_coefficients = in_vui.matrix_coefficients;
                vui.num_units_in_tick = in_vui.num_units_in_tick;
                vui.time_scale = in_vui.time_scale;
                vui.max_num_reorder_frames = in_vui.max_num_reorder_frames;
                vui.max_dec_frame_buffering = in_vui.max_dec_frame_buffering;
                vui.chroma_sample_loc_type_top_field = in_vui.chroma_sample_loc_type_top_field;
                vui.chroma_sample_loc_type_bottom_field = in_vui.chroma_sample_loc_type_bottom_field;
                if (in_vui.hrd_parameters.has_value)
                {
                    hrd = to_std(in_vui.hrd_parameters.value);
                    vui.pHrdParameters = &hrd;
                }
                sps.pSequenceParameterSetVui = &vui;
            }

            pps.flags = to_std_flags<StdVideoH264PpsFlags>(in_pps.flags);
            pps.seq_parameter_set_id = in_pps.seq_parameter_set_id;
            pps.pic_parameter_set_id = in_pps.pic_parameter_set_id;
            pps.num_ref_idx_l0_default_active_minus1 = in_pps.num_ref_idx_l0_default_active_minus1;
            pps.num_ref_idx_l1_default_active_minus1 = in_pps.num_ref_idx_l1_default_active_minus1;
            pps.weighted_bipred_idc = static_cast<StdVideoH264WeightedBipredIdc>(in_pps.weighted_bipred_idc);
            pps.pic_init_qp_minus26 = in_pps.pic_init_qp_minus26;
            pps.pic_init_qs_minus26 = in_pps.pic_init_qs_minus26;
            pps.chroma_qp_index_offset = in_pps.chroma_qp_index_offset;
            pps.second_chroma_qp_index_offset = in_pps.second_chroma_qp_index_offset;
            if (in_pps.scaling_lists.has_value)
            {
                pps_scaling_lists = to_std(in_pps.scaling_lists.value);
                pps.pScalingLists = &pps_scaling_lists;
            }
        }
    };

    auto to_std(daxa_H264DecodeStdPictureInfo const & in) -> StdVideoDecodeH264PictureInfo
    {
        StdVideoDecodeH264PictureInfo out = {};
        out.flags = to_std_flags<StdVideoDecodeH264PictureInfoFlags>(in.flags);
        out.seq_parameter_set_id = in.seq_parameter_set_id;
        out.pic_parameter_set_id = in.pic_parameter_set_id;
        out.frame_num = in.frame_num;
        out.idr_pic_id = in.idr_pic_id;
        out.PicOrderCnt[0] = in.pic_order_cnt[0];
        out.PicOrderCnt[1] = in.pic_order_cnt[1];
        return out;
    }

    auto to_std(daxa_H264DecodeStdReferenceInfo const & in) -> StdVideoDecodeH264ReferenceInfo
    {
        StdVideoDecodeH264ReferenceInfo out = {};
        out.flags = to_std_flags<StdVideoDecodeH264ReferenceInfoFlags>(in.flags);
        out.FrameNum = in.frame_num;
        out.PicOrderCnt[0] = in.pic_order_cnt[0];
        out.PicOrderCnt[1] = in.pic_order_cnt[1];
        return out;
    }
} // namespace

auto daxa::VideoFunctions::load(VkInstance vk_instance, VkDevice vk_device) -> bool
{
#define DAXA_LOAD_INSTANCE_FN(NAME) NAME = r_cast<PFN_##NAME>(vkGetInstanceProcAddr(vk_instance, #NAME))
#define DAXA_LOAD_DEVICE_FN(NAME) NAME = r_cast<PFN_##NAME>(vkGetDeviceProcAddr(vk_device, #NAME))
    DAXA_LOAD_INSTANCE_FN(vkGetPhysicalDeviceVideoCapabilitiesKHR);
    DAXA_LOAD_INSTANCE_FN(vkGetPhysicalDeviceVideoFormatPropertiesKHR);
    DAXA_LOAD_DEVICE_FN(vkCreateVideoSessionKHR);
    DAXA_LOAD_DEVICE_FN(vkDestroyVideoSessionKHR);
    DAXA_LOAD_DEVICE_FN(vkGetVideoSessionMemoryRequirementsKHR);
    DAXA_LOAD_DEVICE_FN(vkBindVideoSessionMemoryKHR);
    DAXA_LOAD_DEVICE_FN(vkCmdBeginVideoCodingKHR);
    DAXA_LOAD_DEVICE_FN(vkCmdEndVideoCodingKHR);
    DAXA_LOAD_DEVICE_FN(vkCmdControlVideoCodingKHR);
    DAXA_LOAD_DEVICE_FN(vkCmdDecodeVideoKHR);
#undef DAXA_LOAD_INSTANCE_FN
#undef DAXA_LOAD_DEVICE_FN
    bool const all_loaded =
        vkGetPhysicalDeviceVideoCapabilitiesKHR && vkGetPhysicalDeviceVideoFormatPropertiesKHR && vkCreateVideoSessionKHR &&
        vkDestroyVideoSessionKHR && vkGetVideoSessionMemoryRequirementsKHR && vkBindVideoSessionMemoryKHR && vkCmdBeginVideoCodingKHR &&
        vkCmdEndVideoCodingKHR && vkCmdControlVideoCodingKHR && vkCmdDecodeVideoKHR;
    if (!all_loaded)
    {
        *this = {};
    }
    return all_loaded;
}

// --- End Helpers ---

// --- Begin API Functions ---

auto daxa_dvc_video_decode_capabilities(daxa_Device self, daxa_VideoProfile const * profile, daxa_VideoDecodeCapabilities * out_capabilities) -> daxa_Result
{
    if (profile == nullptr || out_capabilities == nullptr)
    {
        _DAXA_RETURN_IF_ERROR(DAXA_RESULT_ERROR_INVALID_POINTER_PARAMETER, DAXA_RESULT_ERROR_INVALID_POINTER_PARAMETER);
    }
    if (!video_supported(self))
    {
        return DAXA_RESULT_ERROR_VIDEO_DECODE_NOT_SUPPORTED;
    }
    VideoProfileChain chain = {};
    auto result = chain.initialize(*profile);
    if (result != DAXA_RESULT_SUCCESS)
    {
        return result;
    }
    // Not routed through _DAXA_RETURN_IF_ERROR: an unsupported profile is an expected answer, not an error.
    return query_decode_capabilities(self, chain, *out_capabilities, nullptr);
}

auto daxa_dvc_video_decode_formats(daxa_Device self, daxa_VideoProfile const * profile, daxa_ImageUsageFlags usage, uint32_t * out_format_count, daxa_VideoFormatProperties * out_formats) -> daxa_Result
{
    if (profile == nullptr || out_format_count == nullptr)
    {
        _DAXA_RETURN_IF_ERROR(DAXA_RESULT_ERROR_INVALID_POINTER_PARAMETER, DAXA_RESULT_ERROR_INVALID_POINTER_PARAMETER);
    }
    if (!video_supported(self))
    {
        return DAXA_RESULT_ERROR_VIDEO_DECODE_NOT_SUPPORTED;
    }
    VideoProfileChain chain = {};
    auto result = chain.initialize(*profile);
    if (result != DAXA_RESULT_SUCCESS)
    {
        return result;
    }
    VkPhysicalDeviceVideoFormatInfoKHR const format_info{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VIDEO_FORMAT_INFO_KHR,
        .pNext = &chain.list,
        .imageUsage = usage,
    };
    u32 count = 0;
    result = static_cast<daxa_Result>(self->video.vkGetPhysicalDeviceVideoFormatPropertiesKHR(self->vk_physical_device, &format_info, &count, nullptr));
    if (result != DAXA_RESULT_SUCCESS)
    {
        return result;
    }
    if (out_formats == nullptr)
    {
        *out_format_count = count;
        return DAXA_RESULT_SUCCESS;
    }
    std::vector<VkVideoFormatPropertiesKHR> formats(count, VkVideoFormatPropertiesKHR{
                                                               .sType = VK_STRUCTURE_TYPE_VIDEO_FORMAT_PROPERTIES_KHR,
                                                               .pNext = nullptr,
                                                               .format = {},
                                                               .componentMapping = {},
                                                               .imageCreateFlags = {},
                                                               .imageType = {},
                                                               .imageTiling = {},
                                                               .imageUsageFlags = {},
                                                           });
    result = static_cast<daxa_Result>(self->video.vkGetPhysicalDeviceVideoFormatPropertiesKHR(self->vk_physical_device, &format_info, &count, formats.data()));
    if (result != DAXA_RESULT_SUCCESS && result != DAXA_RESULT_INCOMPLETE)
    {
        return result;
    }
    // Only optimal tiling 2D formats are usable as daxa images.
    u32 written = 0;
    for (u32 i = 0; i < count && written < *out_format_count; ++i)
    {
        if (formats[i].imageTiling != VK_IMAGE_TILING_OPTIMAL || formats[i].imageType != VK_IMAGE_TYPE_2D)
        {
            continue;
        }
        out_formats[written++] = daxa_VideoFormatProperties{
            .format = formats[i].format,
            .supported_usage = formats[i].imageUsageFlags,
            .supported_flags = formats[i].imageCreateFlags,
        };
    }
    *out_format_count = written;
    return DAXA_RESULT_SUCCESS;
}

auto daxa_dvc_create_video_session(daxa_Device self, daxa_VideoSessionInfo const * info, daxa_VideoSession * out_session) -> daxa_Result
{
    daxa_Result result = DAXA_RESULT_SUCCESS;
    if (!video_supported(self))
    {
        result = DAXA_RESULT_ERROR_VIDEO_DECODE_NOT_SUPPORTED;
    }
    _DAXA_RETURN_IF_ERROR(result, result)

    auto ret = daxa_ImplVideoSession{};
    ret.device = self;
    ret.info = *info;

    VideoProfileChain chain = {};
    result = chain.initialize(info->profile);
    _DAXA_RETURN_IF_ERROR(result, result)

    VkExtensionProperties std_header_version = {};
    result = query_decode_capabilities(self, chain, ret.capabilities, &std_header_version);
    _DAXA_RETURN_IF_ERROR(result, result)

    bool const info_valid =
        info->max_coded_extent.width >= ret.capabilities.min_coded_extent.width &&
        info->max_coded_extent.height >= ret.capabilities.min_coded_extent.height &&
        info->max_coded_extent.width <= ret.capabilities.max_coded_extent.width &&
        info->max_coded_extent.height <= ret.capabilities.max_coded_extent.height &&
        info->max_dpb_slots <= ret.capabilities.max_dpb_slots &&
        info->max_active_reference_pictures <= ret.capabilities.max_active_reference_pictures;
    if (!info_valid)
    {
        result = DAXA_RESULT_ERROR_INVALID_VIDEO_SESSION_INFO;
    }
    _DAXA_RETURN_IF_ERROR(result, result)

    VkVideoSessionCreateInfoKHR const session_info{
        .sType = VK_STRUCTURE_TYPE_VIDEO_SESSION_CREATE_INFO_KHR,
        .pNext = nullptr,
        .queueFamilyIndex = self->queue_families[DAXA_QUEUE_TYPE_VIDEO_DECODE].vk_index,
        // VK_KHR_video_maintenance2: SPS/PPS are passed with every decode, no session parameter objects.
        .flags = VK_VIDEO_SESSION_CREATE_INLINE_SESSION_PARAMETERS_BIT_KHR,
        .pVideoProfile = &chain.profile,
        .pictureFormat = info->picture_format,
        .maxCodedExtent = info->max_coded_extent,
        .referencePictureFormat = info->reference_picture_format,
        .maxDpbSlots = info->max_dpb_slots,
        .maxActiveReferencePictures = info->max_active_reference_pictures,
        .pStdHeaderVersion = &std_header_version,
    };
    result = static_cast<daxa_Result>(self->video.vkCreateVideoSessionKHR(self->vk_device, &session_info, daxa_vk_alloc(), &ret.vk_video_session));
    _DAXA_RETURN_IF_ERROR(result, result)
    defer
    {
        if (result != DAXA_RESULT_SUCCESS)
        {
            auto zombie = VideoSessionZombie{.vk_video_session = ret.vk_video_session, .allocations = std::move(ret.allocations)};
            destroy_video_session_zombie(self, zombie);
        }
    };

    // Bind the session's memory, allocated through VMA.
    u32 requirement_count = 0;
    result = static_cast<daxa_Result>(self->video.vkGetVideoSessionMemoryRequirementsKHR(self->vk_device, ret.vk_video_session, &requirement_count, nullptr));
    _DAXA_RETURN_IF_ERROR(result, result)
    std::vector<VkVideoSessionMemoryRequirementsKHR> requirements(requirement_count, VkVideoSessionMemoryRequirementsKHR{
                                                                                         .sType = VK_STRUCTURE_TYPE_VIDEO_SESSION_MEMORY_REQUIREMENTS_KHR,
                                                                                         .pNext = nullptr,
                                                                                         .memoryBindIndex = 0,
                                                                                         .memoryRequirements = {},
                                                                                     });
    result = static_cast<daxa_Result>(self->video.vkGetVideoSessionMemoryRequirementsKHR(self->vk_device, ret.vk_video_session, &requirement_count, requirements.data()));
    _DAXA_RETURN_IF_ERROR(result, result)

    std::vector<VkBindVideoSessionMemoryInfoKHR> binds = {};
    binds.reserve(requirement_count);
    for (auto const & requirement : requirements)
    {
        VmaAllocationCreateInfo const allocation_info{
            .flags = {},
            .usage = VMA_MEMORY_USAGE_UNKNOWN,
            .requiredFlags = {},
            .preferredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
            .memoryTypeBits = requirement.memoryRequirements.memoryTypeBits,
            .pool = nullptr,
            .pUserData = nullptr,
            .priority = 0.5f,
        };
        VmaAllocation allocation = {};
        VmaAllocationInfo allocation_result = {};
        result = static_cast<daxa_Result>(vmaAllocateMemory(self->vma_allocator, &requirement.memoryRequirements, &allocation_info, &allocation, &allocation_result));
        _DAXA_RETURN_IF_ERROR(result, result)
        ret.allocations.push_back(allocation);
        binds.push_back(VkBindVideoSessionMemoryInfoKHR{
            .sType = VK_STRUCTURE_TYPE_BIND_VIDEO_SESSION_MEMORY_INFO_KHR,
            .pNext = nullptr,
            .memoryBindIndex = requirement.memoryBindIndex,
            .memory = allocation_result.deviceMemory,
            .memoryOffset = allocation_result.offset,
            .memorySize = requirement.memoryRequirements.size,
        });
    }
    if (!binds.empty())
    {
        result = static_cast<daxa_Result>(self->video.vkBindVideoSessionMemoryKHR(self->vk_device, ret.vk_video_session, static_cast<u32>(binds.size()), binds.data()));
        _DAXA_RETURN_IF_ERROR(result, result)
    }

    if ((self->instance->info.flags & InstanceFlagBits::DEBUG_UTILS) != InstanceFlagBits::NONE && info->name.size != 0)
    {
        VkDebugUtilsObjectNameInfoEXT const name_info{
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
            .pNext = nullptr,
            .objectType = VK_OBJECT_TYPE_VIDEO_SESSION_KHR,
            .objectHandle = std::bit_cast<uint64_t>(ret.vk_video_session),
            .pObjectName = info->name.data,
        };
        self->vkSetDebugUtilsObjectNameEXT(self->vk_device, &name_info);
    }

    ret.ref_count = 1;
    self->inc_child_refcnt();
    *out_session = daxa_new<daxa_ImplVideoSession>();
    **out_session = std::move(ret);
    return DAXA_RESULT_SUCCESS;
}

auto daxa_video_session_info(daxa_VideoSession self) -> daxa_VideoSessionInfo const *
{
    return &self->info;
}

auto daxa_video_session_capabilities(daxa_VideoSession self) -> daxa_VideoDecodeCapabilities const *
{
    return &self->capabilities;
}

auto daxa_video_session_get_vk_video_session(daxa_VideoSession self) -> VkVideoSessionKHR
{
    return self->vk_video_session;
}

auto daxa_video_session_inc_refcnt(daxa_VideoSession self) -> u64
{
    return self->inc_refcnt();
}

auto daxa_video_session_dec_refcnt(daxa_VideoSession self) -> u64
{
    return self->dec_refcnt(
        &daxa_ImplVideoSession::zero_ref_callback,
        self->device->instance);
}

auto daxa_cmd_decode_video(daxa_CommandRecorder self, daxa_VideoDecodeInfo const * info) -> daxa_Result
{
    if (self->command_arena == nullptr)
    {
        return DAXA_RESULT_ERROR_CMD_LIST_ALREADY_COMPLETED;
    }
    daxa_Result result = DAXA_RESULT_SUCCESS;
    if (self->info.queue_type != DAXA_QUEUE_TYPE_VIDEO_DECODE)
    {
        result = DAXA_RESULT_ERROR_VIDEO_DECODE_ON_NON_VIDEO_QUEUE;
    }
    _DAXA_RETURN_IF_ERROR(result, result)
    daxa_Device const device = self->device;
    bool const info_valid =
        info->session != nullptr && *info->session != nullptr &&
        info->codec_info.index == VIDEO_CODEC_INDEX_H264 &&
        (*info->session)->info.profile.codec.index == VIDEO_CODEC_INDEX_H264 &&
        info->codec_info.values.h264.sps.offset_for_ref_frame_count <= 255 &&
        (info->codec_info.values.h264.sps.offset_for_ref_frame_count == 0 || info->codec_info.values.h264.sps.offset_for_ref_frame != nullptr) &&
        (info->reference_slot_count == 0 || info->reference_slots != nullptr);
    if (!info_valid)
    {
        result = DAXA_RESULT_ERROR_INVALID_VIDEO_DECODE_INFO;
    }
    _DAXA_RETURN_IF_ERROR(result, result)
    daxa_VideoSession const session = *info->session;

    // Validate and remember every resource the decode touches.
    auto const check_and_remember_image = [&](daxa_ImageId image) -> daxa_Result
    {
        if (!daxa_dvc_is_image_valid(device, image))
        {
            return DAXA_RESULT_INVALID_IMAGE_ID;
        }
        self->command_arena->used_images.push_back(std::bit_cast<ImageId>(image));
        return DAXA_RESULT_SUCCESS;
    };
    if (!daxa_dvc_is_buffer_valid(device, info->src_buffer))
    {
        result = DAXA_RESULT_INVALID_BUFFER_ID;
    }
    _DAXA_RETURN_IF_ERROR(result, result)
    self->command_arena->used_buffers.push_back(std::bit_cast<BufferId>(info->src_buffer));
    result = check_and_remember_image(info->dst_picture.image);
    _DAXA_RETURN_IF_ERROR(result, result)
    if (info->setup_reference_slot.has_value)
    {
        result = check_and_remember_image(info->setup_reference_slot.value.picture.image);
        _DAXA_RETURN_IF_ERROR(result, result)
    }
    auto const references = std::span{info->reference_slots, info->reference_slot_count};
    for (auto const & reference : references)
    {
        if (reference.codec_info.index != VIDEO_CODEC_INDEX_H264 || reference.slot_index < 0)
        {
            result = DAXA_RESULT_ERROR_INVALID_VIDEO_DECODE_INFO;
        }
        _DAXA_RETURN_IF_ERROR(result, result)
        result = check_and_remember_image(reference.picture.image);
        _DAXA_RETURN_IF_ERROR(result, result)
    }

    daxa_cmd_flush_barriers(self);
    VkCommandBuffer const cmd = self->command_arena->vk_command_buffer;

    // Reference slot infos. The begin coding info lists the references plus the setup picture (with slot index -1).
    usize const reference_count = references.size();
    usize const slot_count = reference_count + (info->setup_reference_slot.has_value ? 1 : 0);
    std::vector<VkVideoPictureResourceInfoKHR> resources(slot_count);
    std::vector<StdVideoDecodeH264ReferenceInfo> std_reference_infos(slot_count);
    std::vector<VkVideoDecodeH264DpbSlotInfoKHR> dpb_infos(slot_count);
    std::vector<VkVideoReferenceSlotInfoKHR> slots(slot_count);
    for (usize i = 0; i < reference_count; ++i)
    {
        resources[i] = make_picture_resource(device, references[i].picture);
        std_reference_infos[i] = to_std(references[i].codec_info.values.h264);
        dpb_infos[i] = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_DPB_SLOT_INFO_KHR, .pNext = nullptr, .pStdReferenceInfo = &std_reference_infos[i]};
        slots[i] = {.sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR, .pNext = &dpb_infos[i], .slotIndex = references[i].slot_index, .pPictureResource = &resources[i]};
    }
    VkVideoReferenceSlotInfoKHR setup_slot = {};
    if (info->setup_reference_slot.has_value)
    {
        auto const & setup = info->setup_reference_slot.value;
        if (setup.codec_info.index != VIDEO_CODEC_INDEX_H264 || setup.slot_index < 0)
        {
            result = DAXA_RESULT_ERROR_INVALID_VIDEO_DECODE_INFO;
        }
        _DAXA_RETURN_IF_ERROR(result, result)
        resources[reference_count] = make_picture_resource(device, setup.picture);
        std_reference_infos[reference_count] = to_std(setup.codec_info.values.h264);
        dpb_infos[reference_count] = {.sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_DPB_SLOT_INFO_KHR, .pNext = nullptr, .pStdReferenceInfo = &std_reference_infos[reference_count]};
        setup_slot = {.sType = VK_STRUCTURE_TYPE_VIDEO_REFERENCE_SLOT_INFO_KHR, .pNext = &dpb_infos[reference_count], .slotIndex = setup.slot_index, .pPictureResource = &resources[reference_count]};
        // The picture being set up is not yet a valid reference: it is bound with slot index -1.
        slots[reference_count] = setup_slot;
        slots[reference_count].slotIndex = -1;
    }

    if (info->reset_session != 0)
    {
        // Resetting deactivates every DPB slot, so it gets its own coding scope without bound references.
        VkVideoBeginCodingInfoKHR const reset_begin{
            .sType = VK_STRUCTURE_TYPE_VIDEO_BEGIN_CODING_INFO_KHR,
            .pNext = nullptr,
            .flags = 0,
            .videoSession = session->vk_video_session,
            .videoSessionParameters = VK_NULL_HANDLE,
            .referenceSlotCount = 0,
            .pReferenceSlots = nullptr,
        };
        device->video.vkCmdBeginVideoCodingKHR(cmd, &reset_begin);
        VkVideoCodingControlInfoKHR const control{
            .sType = VK_STRUCTURE_TYPE_VIDEO_CODING_CONTROL_INFO_KHR,
            .pNext = nullptr,
            .flags = VK_VIDEO_CODING_CONTROL_RESET_BIT_KHR,
        };
        device->video.vkCmdControlVideoCodingKHR(cmd, &control);
        VkVideoEndCodingInfoKHR const reset_end{.sType = VK_STRUCTURE_TYPE_VIDEO_END_CODING_INFO_KHR, .pNext = nullptr, .flags = 0};
        device->video.vkCmdEndVideoCodingKHR(cmd, &reset_end);
    }

    VkVideoBeginCodingInfoKHR const begin_coding{
        .sType = VK_STRUCTURE_TYPE_VIDEO_BEGIN_CODING_INFO_KHR,
        .pNext = nullptr,
        .flags = 0,
        .videoSession = session->vk_video_session,
        .videoSessionParameters = VK_NULL_HANDLE,
        .referenceSlotCount = static_cast<u32>(slot_count),
        .pReferenceSlots = slots.data(),
    };
    device->video.vkCmdBeginVideoCodingKHR(cmd, &begin_coding);

    auto const & h264 = info->codec_info.values.h264;
    StdParameterSets std_parameter_sets = {};
    std_parameter_sets.initialize(h264.sps, h264.pps);
    StdVideoDecodeH264PictureInfo const std_picture_info = to_std(h264.picture_info);
    VkVideoDecodeH264InlineSessionParametersInfoKHR const inline_parameters{
        .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_INLINE_SESSION_PARAMETERS_INFO_KHR,
        .pNext = nullptr,
        .pStdSPS = &std_parameter_sets.sps,
        .pStdPPS = &std_parameter_sets.pps,
    };
    VkVideoDecodeH264PictureInfoKHR const h264_picture{
        .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_H264_PICTURE_INFO_KHR,
        .pNext = &inline_parameters,
        .pStdPictureInfo = &std_picture_info,
        .sliceCount = static_cast<u32>(h264.slice_offset_count),
        .pSliceOffsets = h264.slice_offsets,
    };
    VkVideoDecodeInfoKHR const decode_info{
        .sType = VK_STRUCTURE_TYPE_VIDEO_DECODE_INFO_KHR,
        .pNext = &h264_picture,
        .flags = 0,
        .srcBuffer = device->hot_slot(info->src_buffer).vk_buffer,
        .srcBufferOffset = info->src_buffer_offset,
        .srcBufferRange = info->src_buffer_range,
        .dstPictureResource = make_picture_resource(device, info->dst_picture),
        .pSetupReferenceSlot = info->setup_reference_slot.has_value ? &setup_slot : nullptr,
        .referenceSlotCount = static_cast<u32>(reference_count),
        .pReferenceSlots = slots.data(),
    };
    device->video.vkCmdDecodeVideoKHR(cmd, &decode_info);

    VkVideoEndCodingInfoKHR const end_coding{.sType = VK_STRUCTURE_TYPE_VIDEO_END_CODING_INFO_KHR, .pNext = nullptr, .flags = 0};
    device->video.vkCmdEndVideoCodingKHR(cmd, &end_coding);
    return DAXA_RESULT_SUCCESS;
}

// --- End API Functions ---

// --- Begin Internals ---

void destroy_video_session_zombie(daxa_Device device, daxa::VideoSessionZombie & zombie)
{
    if (zombie.vk_video_session != VK_NULL_HANDLE)
    {
        device->video.vkDestroyVideoSessionKHR(device->vk_device, zombie.vk_video_session, daxa_vk_alloc());
    }
    for (VmaAllocation allocation : zombie.allocations)
    {
        vmaFreeMemory(device->vma_allocator, allocation);
    }
    zombie = {};
}

void daxa_ImplVideoSession::zero_ref_callback(ImplHandle const * handle)
{
    auto * self = rc_cast<daxa_VideoSession>(handle);
    {
        // The lock must be released before dropping the device reference:
        // destroying the device collects garbage, which locks zombies_mtx again.
        std::unique_lock const lock{self->device->zombies_mtx};
        u64 const submit_timeline = self->device->global_submit_timeline.load(std::memory_order::relaxed);
        self->device->video_session_zombies.emplace_front(
            submit_timeline,
            VideoSessionZombie{
                .vk_video_session = self->vk_video_session,
                .allocations = std::move(self->allocations),
            });
    }
    self->device->dec_child_refcnt(
        daxa_ImplDevice::zero_ref_callback,
        self->device->instance);
    daxa_delete(self);
}

// --- End Internals ---
