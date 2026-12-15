#pragma once

#include <daxa/types.hpp>
#include <daxa/gpu_resources.hpp>

/// Vulkan Video decoding.
///
/// Everything here requires ImplicitFeatureFlagBits::VIDEO_DECODE. Video images are ordinary daxa images created with the
/// video usages (ImageUsageFlagBits::VIDEO_DECODE_*). They are video-profile independent and, like all daxa images, stay in
/// the GENERAL layout (VK_KHR_unified_image_layouts). With the feature enabled every buffer can be a decode bitstream source.
/// Decode commands are recorded on QueueType::VIDEO_DECODE command recorders and submitted to QUEUE_VIDEO_DECODE_0.
/// Codec specific data is described with daxa structs (H264SequenceParameterSet, ...), converted to the Vulkan video std structs
/// when a decode is recorded. Session parameters (SPS/PPS) are passed inline
/// with every decode (VK_KHR_video_maintenance2), so there are no session parameter objects.
namespace daxa
{
    struct VideoCodecFlagsProperties
    {
        using Data = u32;
    };
    using VideoCodecFlags = Flags<VideoCodecFlagsProperties>;
    struct VideoCodecFlagBits
    {
        static inline constexpr VideoCodecFlags NONE = {0x00000000};
        static inline constexpr VideoCodecFlags H264_DECODE = {0x00000001};
        static inline constexpr VideoCodecFlags H265_DECODE = {0x00000002};
        static inline constexpr VideoCodecFlags AV1_DECODE = {0x00000004};
    };

    struct VideoDecodeProperties
    {
        /// Codecs the video decode queue supports. Only H.264 can currently be decoded through daxa.
        VideoCodecFlags codecs = {};
    };

    enum struct VideoChromaSubsampling
    {
        MONOCHROME = 0x00000001,
        YUV_420 = 0x00000002,
        YUV_422 = 0x00000004,
        YUV_444 = 0x00000008,
        MAX_ENUM = 0x7fffffff,
    };

    enum struct H264PictureLayout
    {
        PROGRESSIVE = 0,
        INTERLACED_INTERLEAVED_LINES = 0x00000001,
        INTERLACED_SEPARATE_PLANES = 0x00000002,
        MAX_ENUM = 0x7fffffff,
    };

    /// Matches StdVideoH264ProfileIdc.
    enum struct H264ProfileIdc
    {
        BASELINE = 66,
        MAIN = 77,
        HIGH = 100,
        HIGH_10 = 110,
        HIGH_422 = 122,
        HIGH_444_PREDICTIVE = 244,
        INVALID = 0x7FFFFFFF,
    };

    /// Matches StdVideoH264LevelIdc.
    enum struct H264LevelIdc
    {
        L1_0 = 0,
        L1_1 = 1,
        L1_2 = 2,
        L1_3 = 3,
        L2_0 = 4,
        L2_1 = 5,
        L2_2 = 6,
        L3_0 = 7,
        L3_1 = 8,
        L3_2 = 9,
        L4_0 = 10,
        L4_1 = 11,
        L4_2 = 12,
        L5_0 = 13,
        L5_1 = 14,
        L5_2 = 15,
        L6_0 = 16,
        L6_1 = 17,
        L6_2 = 18,
        INVALID = 0x7FFFFFFF,
    };

    struct H264VideoProfile
    {
        H264ProfileIdc profile_idc = H264ProfileIdc::HIGH;
        H264PictureLayout picture_layout = H264PictureLayout::PROGRESSIVE;
    };

    struct VideoProfile
    {
        VideoChromaSubsampling chroma_subsampling = VideoChromaSubsampling::YUV_420;
        u32 luma_bit_depth = 8;
        u32 chroma_bit_depth = 8;
        /// One alternative per codec. More codecs are appended, the index of existing ones never changes.
        Variant<H264VideoProfile> codec = H264VideoProfile{};
    };

    struct H264DecodeCapabilities
    {
        H264LevelIdc max_level_idc = {};
        Offset2D field_offset_granularity = {};
    };

    struct VideoDecodeCapabilities
    {
        Extent2D min_coded_extent = {};
        Extent2D max_coded_extent = {};
        Extent2D picture_access_granularity = {};
        u64 min_bitstream_buffer_offset_alignment = {};
        u64 min_bitstream_buffer_size_alignment = {};
        u32 max_dpb_slots = {};
        u32 max_active_reference_pictures = {};
        /// The decode output may be written into the DPB image itself (one image with DPB and DST usage).
        bool dpb_and_output_coincide = {};
        /// The decode output may be written into a separate image (DST usage) from the DPB.
        bool dpb_and_output_distinct = {};
        Variant<H264DecodeCapabilities> codec = H264DecodeCapabilities{};
    };

    struct VideoFormatProperties
    {
        Format format = {};
        ImageUsageFlags supported_usage = {};
        ImageCreateFlags supported_flags = {};
    };

    struct VideoSessionInfo
    {
        VideoProfile profile = {};
        Format picture_format = Format::G8_B8R8_2PLANE_420_UNORM;
        Format reference_picture_format = Format::G8_B8R8_2PLANE_420_UNORM;
        Extent2D max_coded_extent = {};
        u32 max_dpb_slots = {};
        u32 max_active_reference_pictures = {};
        SmallString name = {};
    };

    /**
     * @brief   A Vulkan video session with its bound memory.
     *          Holds the decoder state (DPB slot associations), so it must only be used by one decode queue timeline at a time.
     *
     * THREADSAFETY:
     * * the object itself is immutable after creation
     * * recording decodes with the same session must be externally synchronized
     */
    struct DAXA_EXPORT_CXX VideoSession : ManagedPtr<VideoSession, daxa_VideoSession>
    {
        VideoSession() = default;

        /// THREADSAFETY:
        /// * reference MUST NOT be read after the object is destroyed.
        [[nodiscard]] auto info() const -> VideoSessionInfo const &;
        /// @return the decode capabilities of the session's profile.
        [[nodiscard]] auto capabilities() const -> VideoDecodeCapabilities const &;

      protected:
        template <typename T, typename H_T>
        friend struct ManagedPtr;
        static auto inc_refcnt(ImplHandle const * object) -> u64;
        static auto dec_refcnt(ImplHandle const * object) -> u64;
    };

    /// Picture inside an image used by a decode: one array layer of an image with video usage.
    struct VideoPictureResource
    {
        ImageId image = {};
        u32 array_layer = {};
        Offset2D coded_offset = {};
        Extent2D coded_extent = {};
    };

    // --- H.264 codec structs ---
    // Daxa's description of the H.264 parameter sets and picture info (field names follow the H.264 spec / Vulkan std headers).
    // They are converted into the Vulkan video std structs when a decode is recorded.

    static inline constexpr u32 H264_CPB_CNT_LIST_SIZE = 32;
    static inline constexpr u32 H264_SCALING_LIST_4X4_NUM_LISTS = 6;
    static inline constexpr u32 H264_SCALING_LIST_4X4_NUM_ELEMENTS = 16;
    static inline constexpr u32 H264_SCALING_LIST_8X8_NUM_LISTS = 6;
    static inline constexpr u32 H264_SCALING_LIST_8X8_NUM_ELEMENTS = 64;
    static inline constexpr u32 H264_FIELD_ORDER_COUNT_LIST_SIZE = 2;

    /// Matches StdVideoH264ChromaFormatIdc.
    enum struct H264ChromaFormatIdc
    {
        MONOCHROME = 0,
        YUV_420 = 1,
        YUV_422 = 2,
        YUV_444 = 3,
        INVALID = 0x7FFFFFFF,
    };

    /// Matches StdVideoH264PocType.
    enum struct H264PocType
    {
        TYPE_0 = 0,
        TYPE_1 = 1,
        TYPE_2 = 2,
        INVALID = 0x7FFFFFFF,
    };

    /// Matches StdVideoH264AspectRatioIdc.
    enum struct H264AspectRatioIdc
    {
        UNSPECIFIED = 0,
        SQUARE = 1,
        R_12_11 = 2,
        R_10_11 = 3,
        R_16_11 = 4,
        R_40_33 = 5,
        R_24_11 = 6,
        R_20_11 = 7,
        R_32_11 = 8,
        R_80_33 = 9,
        R_18_11 = 10,
        R_15_11 = 11,
        R_64_33 = 12,
        R_160_99 = 13,
        R_4_3 = 14,
        R_3_2 = 15,
        R_2_1 = 16,
        EXTENDED_SAR = 255,
        INVALID = 0x7FFFFFFF,
    };

    /// Matches StdVideoH264WeightedBipredIdc.
    enum struct H264WeightedBipredIdc
    {
        DEFAULT = 0,
        EXPLICIT = 1,
        IMPLICIT = 2,
        INVALID = 0x7FFFFFFF,
    };

    struct H264SpsVuiFlags
    {
        u32 aspect_ratio_info_present_flag : 1 = {};
        u32 overscan_info_present_flag : 1 = {};
        u32 overscan_appropriate_flag : 1 = {};
        u32 video_signal_type_present_flag : 1 = {};
        u32 video_full_range_flag : 1 = {};
        u32 color_description_present_flag : 1 = {};
        u32 chroma_loc_info_present_flag : 1 = {};
        u32 timing_info_present_flag : 1 = {};
        u32 fixed_frame_rate_flag : 1 = {};
        u32 bitstream_restriction_flag : 1 = {};
        u32 nal_hrd_parameters_present_flag : 1 = {};
        u32 vcl_hrd_parameters_present_flag : 1 = {};
    };

    struct H264SpsFlags
    {
        u32 constraint_set0_flag : 1 = {};
        u32 constraint_set1_flag : 1 = {};
        u32 constraint_set2_flag : 1 = {};
        u32 constraint_set3_flag : 1 = {};
        u32 constraint_set4_flag : 1 = {};
        u32 constraint_set5_flag : 1 = {};
        u32 direct_8x8_inference_flag : 1 = {};
        u32 mb_adaptive_frame_field_flag : 1 = {};
        u32 frame_mbs_only_flag : 1 = {};
        u32 delta_pic_order_always_zero_flag : 1 = {};
        u32 separate_colour_plane_flag : 1 = {};
        u32 gaps_in_frame_num_value_allowed_flag : 1 = {};
        u32 qpprime_y_zero_transform_bypass_flag : 1 = {};
        u32 frame_cropping_flag : 1 = {};
        u32 seq_scaling_matrix_present_flag : 1 = {};
        u32 vui_parameters_present_flag : 1 = {};
    };

    struct H264PpsFlags
    {
        u32 transform_8x8_mode_flag : 1 = {};
        u32 redundant_pic_cnt_present_flag : 1 = {};
        u32 constrained_intra_pred_flag : 1 = {};
        u32 deblocking_filter_control_present_flag : 1 = {};
        u32 weighted_pred_flag : 1 = {};
        u32 bottom_field_pic_order_in_frame_present_flag : 1 = {};
        u32 entropy_coding_mode_flag : 1 = {};
        u32 pic_scaling_matrix_present_flag : 1 = {};
    };

    struct H264DecodePictureFlags
    {
        u32 field_pic_flag : 1 = {};
        u32 is_intra : 1 = {};
        u32 idr_pic_flag : 1 = {};
        u32 bottom_field_flag : 1 = {};
        u32 is_reference : 1 = {};
        u32 complementary_field_pair : 1 = {};
    };

    struct H264DecodeReferenceFlags
    {
        u32 top_field_flag : 1 = {};
        u32 bottom_field_flag : 1 = {};
        u32 used_for_long_term_reference : 1 = {};
        u32 is_non_existing : 1 = {};
    };

    struct H264HrdParameters
    {
        u8 cpb_cnt_minus1 = {};
        u8 bit_rate_scale = {};
        u8 cpb_size_scale = {};
        u32 bit_rate_value_minus1[H264_CPB_CNT_LIST_SIZE] = {};
        u32 cpb_size_value_minus1[H264_CPB_CNT_LIST_SIZE] = {};
        u8 cbr_flag[H264_CPB_CNT_LIST_SIZE] = {};
        u32 initial_cpb_removal_delay_length_minus1 = {};
        u32 cpb_removal_delay_length_minus1 = {};
        u32 dpb_output_delay_length_minus1 = {};
        u32 time_offset_length = {};
    };

    struct H264SequenceParameterSetVui
    {
        H264SpsVuiFlags flags = {};
        H264AspectRatioIdc aspect_ratio_idc = {};
        u16 sar_width = {};
        u16 sar_height = {};
        u8 video_format = {};
        u8 colour_primaries = {};
        u8 transfer_characteristics = {};
        u8 matrix_coefficients = {};
        u32 num_units_in_tick = {};
        u32 time_scale = {};
        u8 max_num_reorder_frames = {};
        u8 max_dec_frame_buffering = {};
        u8 chroma_sample_loc_type_top_field = {};
        u8 chroma_sample_loc_type_bottom_field = {};
        Optional<H264HrdParameters> hrd_parameters = {};
    };

    struct H264ScalingLists
    {
        u16 scaling_list_present_mask = {};
        u16 use_default_scaling_matrix_mask = {};
        u8 scaling_list_4x4[H264_SCALING_LIST_4X4_NUM_LISTS][H264_SCALING_LIST_4X4_NUM_ELEMENTS] = {};
        u8 scaling_list_8x8[H264_SCALING_LIST_8X8_NUM_LISTS][H264_SCALING_LIST_8X8_NUM_ELEMENTS] = {};
    };

    struct H264SequenceParameterSet
    {
        H264SpsFlags flags = {};
        H264ProfileIdc profile_idc = {};
        H264LevelIdc level_idc = {};
        H264ChromaFormatIdc chroma_format_idc = {};
        u8 seq_parameter_set_id = {};
        u8 bit_depth_luma_minus8 = {};
        u8 bit_depth_chroma_minus8 = {};
        u8 log2_max_frame_num_minus4 = {};
        H264PocType pic_order_cnt_type = {};
        i32 offset_for_non_ref_pic = {};
        i32 offset_for_top_to_bottom_field = {};
        u8 log2_max_pic_order_cnt_lsb_minus4 = {};
        u8 max_num_ref_frames = {};
        u32 pic_width_in_mbs_minus1 = {};
        u32 pic_height_in_map_units_minus1 = {};
        u32 frame_crop_left_offset = {};
        u32 frame_crop_right_offset = {};
        u32 frame_crop_top_offset = {};
        u32 frame_crop_bottom_offset = {};
        /// num_ref_frames_in_pic_order_cnt_cycle entries (at most 255).
        Span<i32 const> offset_for_ref_frame = {};
        Optional<H264ScalingLists> scaling_lists = {};
        Optional<H264SequenceParameterSetVui> vui = {};
    };

    struct H264PictureParameterSet
    {
        H264PpsFlags flags = {};
        u8 seq_parameter_set_id = {};
        u8 pic_parameter_set_id = {};
        u8 num_ref_idx_l0_default_active_minus1 = {};
        u8 num_ref_idx_l1_default_active_minus1 = {};
        H264WeightedBipredIdc weighted_bipred_idc = {};
        i8 pic_init_qp_minus26 = {};
        i8 pic_init_qs_minus26 = {};
        i8 chroma_qp_index_offset = {};
        i8 second_chroma_qp_index_offset = {};
        Optional<H264ScalingLists> scaling_lists = {};
    };

    struct H264DecodeStdPictureInfo
    {
        H264DecodePictureFlags flags = {};
        u8 seq_parameter_set_id = {};
        u8 pic_parameter_set_id = {};
        u16 frame_num = {};
        u16 idr_pic_id = {};
        i32 pic_order_cnt[H264_FIELD_ORDER_COUNT_LIST_SIZE] = {};
    };

    struct H264DecodeStdReferenceInfo
    {
        H264DecodeReferenceFlags flags = {};
        u16 frame_num = {};
        i32 pic_order_cnt[H264_FIELD_ORDER_COUNT_LIST_SIZE] = {};
    };

    // --- End H.264 codec structs ---

    struct VideoReferenceSlot
    {
        /// DPB slot index of the picture.
        i32 slot_index = -1;
        VideoPictureResource picture = {};
        Variant<H264DecodeStdReferenceInfo> codec_info = H264DecodeStdReferenceInfo{};
    };

    struct H264DecodePictureInfo
    {
        H264DecodeStdPictureInfo picture_info = {};
        /// Offsets of each slice in the bitstream range, relative to src_buffer_offset.
        Span<u32 const> slice_offsets = {};
        /// Active parameter sets of the picture, passed inline.
        H264SequenceParameterSet sps = {};
        H264PictureParameterSet pps = {};
    };

    struct VideoDecodeInfo
    {
        VideoSession const & session;
        /// Resets the session state before decoding. Must be set for the first decode of a session and after seeking.
        bool reset_session = false;
        BufferId src_buffer = {};
        u64 src_buffer_offset = {};
        u64 src_buffer_range = {};
        VideoPictureResource dst_picture = {};
        /// The DPB slot the decoded picture is reconstructed into (when it is used as a reference later).
        Optional<VideoReferenceSlot> setup_reference_slot = {};
        /// Active reference pictures.
        Span<VideoReferenceSlot const> reference_slots = {};
        Variant<H264DecodePictureInfo> codec_info = H264DecodePictureInfo{};
    };
} // namespace daxa
