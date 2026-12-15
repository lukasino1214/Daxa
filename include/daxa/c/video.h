#ifndef __DAXA_VIDEO_H__
#define __DAXA_VIDEO_H__

#include <daxa/c/types.h>
#include <daxa/c/gpu_resources.h>

// Vulkan Video decoding.
//
// Everything here requires DAXA_IMPLICIT_FEATURE_FLAG_VIDEO_DECODE. Video images are ordinary daxa images created with the
// video usages (DAXA_IMAGE_USE_FLAG_VIDEO_DECODE_*). They are video-profile independent and, like all daxa images, stay in the
// GENERAL layout (VK_KHR_unified_image_layouts). With the feature enabled every buffer can be a decode bitstream source.
// Decode commands are recorded on DAXA_QUEUE_TYPE_VIDEO_DECODE command recorders and submitted to DAXA_QUEUE_VIDEO_DECODE_0.
// Codec specific data is described with daxa structs (daxa_H264SequenceParameterSet, ...), converted to the Vulkan video std
// structs when a decode is recorded. Session parameters (SPS/PPS) are passed inline
// with every decode (VK_KHR_video_maintenance2), so there are no session parameter objects.

// Matches VkVideoCodecOperationFlagBitsKHR.
typedef uint32_t daxa_VideoCodecFlags;
static daxa_VideoCodecFlags const DAXA_VIDEO_CODEC_FLAG_NONE = 0x00000000;
static daxa_VideoCodecFlags const DAXA_VIDEO_CODEC_FLAG_H264_DECODE = 0x00000001;
static daxa_VideoCodecFlags const DAXA_VIDEO_CODEC_FLAG_H265_DECODE = 0x00000002;
static daxa_VideoCodecFlags const DAXA_VIDEO_CODEC_FLAG_AV1_DECODE = 0x00000004;

typedef struct
{
    // Codecs the video decode queue supports. Only H.264 can currently be decoded through daxa.
    daxa_VideoCodecFlags codecs;
} daxa_VideoDecodeProperties;

// Matches VkVideoChromaSubsamplingFlagBitsKHR.
typedef enum
{
    DAXA_VIDEO_CHROMA_SUBSAMPLING_MONOCHROME = 0x00000001,
    DAXA_VIDEO_CHROMA_SUBSAMPLING_420 = 0x00000002,
    DAXA_VIDEO_CHROMA_SUBSAMPLING_422 = 0x00000004,
    DAXA_VIDEO_CHROMA_SUBSAMPLING_444 = 0x00000008,
    DAXA_VIDEO_CHROMA_SUBSAMPLING_MAX_ENUM = 0x7FFFFFFF,
} daxa_VideoChromaSubsampling;

// Matches VkVideoDecodeH264PictureLayoutFlagBitsKHR.
typedef enum
{
    DAXA_H264_PICTURE_LAYOUT_PROGRESSIVE = 0,
    DAXA_H264_PICTURE_LAYOUT_INTERLACED_INTERLEAVED_LINES = 0x00000001,
    DAXA_H264_PICTURE_LAYOUT_INTERLACED_SEPARATE_PLANES = 0x00000002,
    DAXA_H264_PICTURE_LAYOUT_MAX_ENUM = 0x7FFFFFFF,
} daxa_H264PictureLayout;

// Matches StdVideoH264ProfileIdc.
typedef enum
{
    DAXA_H264_PROFILE_IDC_BASELINE = 66,
    DAXA_H264_PROFILE_IDC_MAIN = 77,
    DAXA_H264_PROFILE_IDC_HIGH = 100,
    DAXA_H264_PROFILE_IDC_HIGH_10 = 110,
    DAXA_H264_PROFILE_IDC_HIGH_422 = 122,
    DAXA_H264_PROFILE_IDC_HIGH_444_PREDICTIVE = 244,
    DAXA_H264_PROFILE_IDC_INVALID = 0x7FFFFFFF,
} daxa_H264ProfileIdc;

// Matches StdVideoH264LevelIdc.
typedef enum
{
    DAXA_H264_LEVEL_IDC_1_0 = 0,
    DAXA_H264_LEVEL_IDC_1_1 = 1,
    DAXA_H264_LEVEL_IDC_1_2 = 2,
    DAXA_H264_LEVEL_IDC_1_3 = 3,
    DAXA_H264_LEVEL_IDC_2_0 = 4,
    DAXA_H264_LEVEL_IDC_2_1 = 5,
    DAXA_H264_LEVEL_IDC_2_2 = 6,
    DAXA_H264_LEVEL_IDC_3_0 = 7,
    DAXA_H264_LEVEL_IDC_3_1 = 8,
    DAXA_H264_LEVEL_IDC_3_2 = 9,
    DAXA_H264_LEVEL_IDC_4_0 = 10,
    DAXA_H264_LEVEL_IDC_4_1 = 11,
    DAXA_H264_LEVEL_IDC_4_2 = 12,
    DAXA_H264_LEVEL_IDC_5_0 = 13,
    DAXA_H264_LEVEL_IDC_5_1 = 14,
    DAXA_H264_LEVEL_IDC_5_2 = 15,
    DAXA_H264_LEVEL_IDC_6_0 = 16,
    DAXA_H264_LEVEL_IDC_6_1 = 17,
    DAXA_H264_LEVEL_IDC_6_2 = 18,
    DAXA_H264_LEVEL_IDC_INVALID = 0x7FFFFFFF,
} daxa_H264LevelIdc;
typedef struct
{
    daxa_H264ProfileIdc profile_idc;
    daxa_H264PictureLayout picture_layout;
} daxa_H264VideoProfile;

// One member per codec. Index 0: H.264 decode.
typedef union
{
    daxa_H264VideoProfile h264;
} daxa_VideoCodecProfileUnion;

typedef struct
{
    daxa_VideoChromaSubsampling chroma_subsampling;
    // Bit depth of the luma and chroma components (8, 10 or 12).
    uint32_t luma_bit_depth;
    uint32_t chroma_bit_depth;
    daxa_Variant(daxa_VideoCodecProfileUnion) codec;
} daxa_VideoProfile;

typedef struct
{
    daxa_H264LevelIdc max_level_idc;
    VkOffset2D field_offset_granularity;
} daxa_H264DecodeCapabilities;

typedef union
{
    daxa_H264DecodeCapabilities h264;
} daxa_VideoCodecDecodeCapabilitiesUnion;

typedef struct
{
    VkExtent2D min_coded_extent;
    VkExtent2D max_coded_extent;
    VkExtent2D picture_access_granularity;
    uint64_t min_bitstream_buffer_offset_alignment;
    uint64_t min_bitstream_buffer_size_alignment;
    uint32_t max_dpb_slots;
    uint32_t max_active_reference_pictures;
    // The decode output may be written into the DPB image itself (one image with DPB and DST usage).
    daxa_Bool8 dpb_and_output_coincide;
    // The decode output may be written into a separate image (DST usage) from the DPB.
    daxa_Bool8 dpb_and_output_distinct;
    daxa_Variant(daxa_VideoCodecDecodeCapabilitiesUnion) codec;
} daxa_VideoDecodeCapabilities;

typedef struct
{
    VkFormat format;
    daxa_ImageUsageFlags supported_usage;
    daxa_ImageFlags supported_flags;
} daxa_VideoFormatProperties;

typedef struct
{
    daxa_VideoProfile profile;
    VkFormat picture_format;
    VkFormat reference_picture_format;
    VkExtent2D max_coded_extent;
    uint32_t max_dpb_slots;
    uint32_t max_active_reference_pictures;
    daxa_SmallString name;
} daxa_VideoSessionInfo;

// --- H.264 codec structs ---
// Daxa's description of the H.264 parameter sets and picture info (field names follow the H.264 spec / Vulkan std headers).
// They are converted into the Vulkan video std structs when a decode is recorded.

#define DAXA_H264_CPB_CNT_LIST_SIZE 32u
#define DAXA_H264_SCALING_LIST_4X4_NUM_LISTS 6u
#define DAXA_H264_SCALING_LIST_4X4_NUM_ELEMENTS 16u
#define DAXA_H264_SCALING_LIST_8X8_NUM_LISTS 6u
#define DAXA_H264_SCALING_LIST_8X8_NUM_ELEMENTS 64u
#define DAXA_H264_FIELD_ORDER_COUNT_LIST_SIZE 2u

// Matches StdVideoH264ChromaFormatIdc.
typedef enum
{
    DAXA_H264_CHROMA_FORMAT_IDC_MONOCHROME = 0,
    DAXA_H264_CHROMA_FORMAT_IDC_420 = 1,
    DAXA_H264_CHROMA_FORMAT_IDC_422 = 2,
    DAXA_H264_CHROMA_FORMAT_IDC_444 = 3,
    DAXA_H264_CHROMA_FORMAT_IDC_INVALID = 0x7FFFFFFF,
} daxa_H264ChromaFormatIdc;

// Matches StdVideoH264PocType.
typedef enum
{
    DAXA_H264_POC_TYPE_0 = 0,
    DAXA_H264_POC_TYPE_1 = 1,
    DAXA_H264_POC_TYPE_2 = 2,
    DAXA_H264_POC_TYPE_INVALID = 0x7FFFFFFF,
} daxa_H264PocType;

// Matches StdVideoH264AspectRatioIdc.
typedef enum
{
    DAXA_H264_ASPECT_RATIO_IDC_UNSPECIFIED = 0,
    DAXA_H264_ASPECT_RATIO_IDC_SQUARE = 1,
    DAXA_H264_ASPECT_RATIO_IDC_12_11 = 2,
    DAXA_H264_ASPECT_RATIO_IDC_10_11 = 3,
    DAXA_H264_ASPECT_RATIO_IDC_16_11 = 4,
    DAXA_H264_ASPECT_RATIO_IDC_40_33 = 5,
    DAXA_H264_ASPECT_RATIO_IDC_24_11 = 6,
    DAXA_H264_ASPECT_RATIO_IDC_20_11 = 7,
    DAXA_H264_ASPECT_RATIO_IDC_32_11 = 8,
    DAXA_H264_ASPECT_RATIO_IDC_80_33 = 9,
    DAXA_H264_ASPECT_RATIO_IDC_18_11 = 10,
    DAXA_H264_ASPECT_RATIO_IDC_15_11 = 11,
    DAXA_H264_ASPECT_RATIO_IDC_64_33 = 12,
    DAXA_H264_ASPECT_RATIO_IDC_160_99 = 13,
    DAXA_H264_ASPECT_RATIO_IDC_4_3 = 14,
    DAXA_H264_ASPECT_RATIO_IDC_3_2 = 15,
    DAXA_H264_ASPECT_RATIO_IDC_2_1 = 16,
    DAXA_H264_ASPECT_RATIO_IDC_EXTENDED_SAR = 255,
    DAXA_H264_ASPECT_RATIO_IDC_INVALID = 0x7FFFFFFF,
} daxa_H264AspectRatioIdc;

// Matches StdVideoH264WeightedBipredIdc.
typedef enum
{
    DAXA_H264_WEIGHTED_BIPRED_IDC_DEFAULT = 0,
    DAXA_H264_WEIGHTED_BIPRED_IDC_EXPLICIT = 1,
    DAXA_H264_WEIGHTED_BIPRED_IDC_IMPLICIT = 2,
    DAXA_H264_WEIGHTED_BIPRED_IDC_INVALID = 0x7FFFFFFF,
} daxa_H264WeightedBipredIdc;

typedef struct
{
    uint32_t aspect_ratio_info_present_flag : 1;
    uint32_t overscan_info_present_flag : 1;
    uint32_t overscan_appropriate_flag : 1;
    uint32_t video_signal_type_present_flag : 1;
    uint32_t video_full_range_flag : 1;
    uint32_t color_description_present_flag : 1;
    uint32_t chroma_loc_info_present_flag : 1;
    uint32_t timing_info_present_flag : 1;
    uint32_t fixed_frame_rate_flag : 1;
    uint32_t bitstream_restriction_flag : 1;
    uint32_t nal_hrd_parameters_present_flag : 1;
    uint32_t vcl_hrd_parameters_present_flag : 1;
} daxa_H264SpsVuiFlags;

typedef struct
{
    uint32_t constraint_set0_flag : 1;
    uint32_t constraint_set1_flag : 1;
    uint32_t constraint_set2_flag : 1;
    uint32_t constraint_set3_flag : 1;
    uint32_t constraint_set4_flag : 1;
    uint32_t constraint_set5_flag : 1;
    uint32_t direct_8x8_inference_flag : 1;
    uint32_t mb_adaptive_frame_field_flag : 1;
    uint32_t frame_mbs_only_flag : 1;
    uint32_t delta_pic_order_always_zero_flag : 1;
    uint32_t separate_colour_plane_flag : 1;
    uint32_t gaps_in_frame_num_value_allowed_flag : 1;
    uint32_t qpprime_y_zero_transform_bypass_flag : 1;
    uint32_t frame_cropping_flag : 1;
    uint32_t seq_scaling_matrix_present_flag : 1;
    uint32_t vui_parameters_present_flag : 1;
} daxa_H264SpsFlags;

typedef struct
{
    uint32_t transform_8x8_mode_flag : 1;
    uint32_t redundant_pic_cnt_present_flag : 1;
    uint32_t constrained_intra_pred_flag : 1;
    uint32_t deblocking_filter_control_present_flag : 1;
    uint32_t weighted_pred_flag : 1;
    uint32_t bottom_field_pic_order_in_frame_present_flag : 1;
    uint32_t entropy_coding_mode_flag : 1;
    uint32_t pic_scaling_matrix_present_flag : 1;
} daxa_H264PpsFlags;

typedef struct
{
    uint32_t field_pic_flag : 1;
    uint32_t is_intra : 1;
    uint32_t idr_pic_flag : 1;
    uint32_t bottom_field_flag : 1;
    uint32_t is_reference : 1;
    uint32_t complementary_field_pair : 1;
} daxa_H264DecodePictureFlags;

typedef struct
{
    uint32_t top_field_flag : 1;
    uint32_t bottom_field_flag : 1;
    uint32_t used_for_long_term_reference : 1;
    uint32_t is_non_existing : 1;
} daxa_H264DecodeReferenceFlags;

typedef struct
{
    uint8_t cpb_cnt_minus1;
    uint8_t bit_rate_scale;
    uint8_t cpb_size_scale;
    uint32_t bit_rate_value_minus1[DAXA_H264_CPB_CNT_LIST_SIZE];
    uint32_t cpb_size_value_minus1[DAXA_H264_CPB_CNT_LIST_SIZE];
    uint8_t cbr_flag[DAXA_H264_CPB_CNT_LIST_SIZE];
    uint32_t initial_cpb_removal_delay_length_minus1;
    uint32_t cpb_removal_delay_length_minus1;
    uint32_t dpb_output_delay_length_minus1;
    uint32_t time_offset_length;
} daxa_H264HrdParameters;

typedef struct
{
    daxa_H264SpsVuiFlags flags;
    daxa_H264AspectRatioIdc aspect_ratio_idc;
    uint16_t sar_width;
    uint16_t sar_height;
    uint8_t video_format;
    uint8_t colour_primaries;
    uint8_t transfer_characteristics;
    uint8_t matrix_coefficients;
    uint32_t num_units_in_tick;
    uint32_t time_scale;
    uint8_t max_num_reorder_frames;
    uint8_t max_dec_frame_buffering;
    uint8_t chroma_sample_loc_type_top_field;
    uint8_t chroma_sample_loc_type_bottom_field;
    daxa_Optional(daxa_H264HrdParameters) hrd_parameters;
} daxa_H264SequenceParameterSetVui;

typedef struct
{
    uint16_t scaling_list_present_mask;
    uint16_t use_default_scaling_matrix_mask;
    uint8_t scaling_list_4x4[DAXA_H264_SCALING_LIST_4X4_NUM_LISTS][DAXA_H264_SCALING_LIST_4X4_NUM_ELEMENTS];
    uint8_t scaling_list_8x8[DAXA_H264_SCALING_LIST_8X8_NUM_LISTS][DAXA_H264_SCALING_LIST_8X8_NUM_ELEMENTS];
} daxa_H264ScalingLists;

typedef struct
{
    daxa_H264SpsFlags flags;
    daxa_H264ProfileIdc profile_idc;
    daxa_H264LevelIdc level_idc;
    daxa_H264ChromaFormatIdc chroma_format_idc;
    uint8_t seq_parameter_set_id;
    uint8_t bit_depth_luma_minus8;
    uint8_t bit_depth_chroma_minus8;
    uint8_t log2_max_frame_num_minus4;
    daxa_H264PocType pic_order_cnt_type;
    int32_t offset_for_non_ref_pic;
    int32_t offset_for_top_to_bottom_field;
    uint8_t log2_max_pic_order_cnt_lsb_minus4;
    uint8_t max_num_ref_frames;
    uint32_t pic_width_in_mbs_minus1;
    uint32_t pic_height_in_map_units_minus1;
    uint32_t frame_crop_left_offset;
    uint32_t frame_crop_right_offset;
    uint32_t frame_crop_top_offset;
    uint32_t frame_crop_bottom_offset;
    // num_ref_frames_in_pic_order_cnt_cycle entries (at most 255).
    int32_t const * offset_for_ref_frame;
    size_t offset_for_ref_frame_count;
    daxa_Optional(daxa_H264ScalingLists) scaling_lists;
    daxa_Optional(daxa_H264SequenceParameterSetVui) vui;
} daxa_H264SequenceParameterSet;

typedef struct
{
    daxa_H264PpsFlags flags;
    uint8_t seq_parameter_set_id;
    uint8_t pic_parameter_set_id;
    uint8_t num_ref_idx_l0_default_active_minus1;
    uint8_t num_ref_idx_l1_default_active_minus1;
    daxa_H264WeightedBipredIdc weighted_bipred_idc;
    int8_t pic_init_qp_minus26;
    int8_t pic_init_qs_minus26;
    int8_t chroma_qp_index_offset;
    int8_t second_chroma_qp_index_offset;
    daxa_Optional(daxa_H264ScalingLists) scaling_lists;
} daxa_H264PictureParameterSet;

typedef struct
{
    daxa_H264DecodePictureFlags flags;
    uint8_t seq_parameter_set_id;
    uint8_t pic_parameter_set_id;
    uint16_t frame_num;
    uint16_t idr_pic_id;
    int32_t pic_order_cnt[DAXA_H264_FIELD_ORDER_COUNT_LIST_SIZE];
} daxa_H264DecodeStdPictureInfo;

typedef struct
{
    daxa_H264DecodeReferenceFlags flags;
    uint16_t frame_num;
    int32_t pic_order_cnt[DAXA_H264_FIELD_ORDER_COUNT_LIST_SIZE];
} daxa_H264DecodeStdReferenceInfo;

// --- End H.264 codec structs ---

// Picture inside an image used by a decode: one array layer of an image with video usage.
typedef struct
{
    daxa_ImageId image;
    uint32_t array_layer;
    VkOffset2D coded_offset;
    VkExtent2D coded_extent;
} daxa_VideoPictureResource;

typedef union
{
    daxa_H264DecodeStdReferenceInfo h264;
} daxa_VideoReferenceCodecInfoUnion;

typedef struct
{
    // DPB slot index of the picture.
    int32_t slot_index;
    daxa_VideoPictureResource picture;
    daxa_Variant(daxa_VideoReferenceCodecInfoUnion) codec_info;
} daxa_VideoReferenceSlot;

typedef struct
{
    daxa_H264DecodeStdPictureInfo picture_info;
    // Offsets of each slice in the bitstream range, relative to src_buffer_offset.
    uint32_t const * slice_offsets;
    size_t slice_offset_count;
    // Active parameter sets of the picture, passed inline.
    daxa_H264SequenceParameterSet sps;
    daxa_H264PictureParameterSet pps;
} daxa_H264DecodePictureInfo;

typedef union
{
    daxa_H264DecodePictureInfo h264;
} daxa_VideoDecodeCodecInfoUnion;

typedef struct
{
    daxa_VideoSession const * session;
    // Resets the session state before decoding. Must be set for the first decode of a session and after seeking.
    daxa_Bool8 reset_session;
    daxa_BufferId src_buffer;
    uint64_t src_buffer_offset;
    uint64_t src_buffer_range;
    daxa_VideoPictureResource dst_picture;
    // The DPB slot the decoded picture is reconstructed into (when it is used as a reference later).
    daxa_Optional(daxa_VideoReferenceSlot) setup_reference_slot;
    // Active reference pictures.
    daxa_VideoReferenceSlot const * reference_slots;
    size_t reference_slot_count;
    daxa_Variant(daxa_VideoDecodeCodecInfoUnion) codec_info;
} daxa_VideoDecodeInfo;

DAXA_EXPORT DAXA_NO_DISCARD daxa_Result
daxa_dvc_video_decode_capabilities(daxa_Device device, daxa_VideoProfile const * profile, daxa_VideoDecodeCapabilities * out_capabilities);
// Lists the picture formats decode images may use for the profile and usage. Call with out_formats = NULL to query the count.
DAXA_EXPORT DAXA_NO_DISCARD daxa_Result
daxa_dvc_video_decode_formats(daxa_Device device, daxa_VideoProfile const * profile, daxa_ImageUsageFlags usage, uint32_t * out_format_count, daxa_VideoFormatProperties * out_formats);

DAXA_EXPORT DAXA_NO_DISCARD daxa_Result
daxa_dvc_create_video_session(daxa_Device device, daxa_VideoSessionInfo const * info, daxa_VideoSession * out_session);
DAXA_EXPORT daxa_VideoSessionInfo const *
daxa_video_session_info(daxa_VideoSession session);
DAXA_EXPORT daxa_VideoDecodeCapabilities const *
daxa_video_session_capabilities(daxa_VideoSession session);
DAXA_EXPORT VkVideoSessionKHR
daxa_video_session_get_vk_video_session(daxa_VideoSession session);
DAXA_EXPORT uint64_t
daxa_video_session_inc_refcnt(daxa_VideoSession session);
DAXA_EXPORT uint64_t
daxa_video_session_dec_refcnt(daxa_VideoSession session);

// Records begin coding, an optional session reset, the decode and end coding.
// Only valid on DAXA_QUEUE_TYPE_VIDEO_DECODE command recorders.
DAXA_EXPORT DAXA_NO_DISCARD daxa_Result
daxa_cmd_decode_video(daxa_CommandRecorder cmd_enc, daxa_VideoDecodeInfo const * info);

#endif // #ifndef __DAXA_VIDEO_H__
