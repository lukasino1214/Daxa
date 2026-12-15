#pragma once

#include "impl_core.hpp"
#include <daxa/daxa.hpp>
#include <daxa/device.hpp>


#include <daxa/c/device.h>
#include <vulkan/vulkan_core.h>

// Adding a new vulkan feature bool to daxa:
//
// 1. first classify the feature
//   - a feature is either required, implicit or explicit
//   - required features are features that will always be enabled, daxa needs them to work
//   - implicit are optional features with no perf overhead, they get enabled when supported
//   - explicit are optional features with perf impact, they are explicitly enabled in device creation
//
// 2. Check if the feature needs new extension
//   - if so, add it to PhysicalDeviceExtensionsStruct
//
// 3. Check if feature needs new physical device feature
//   - DISCLAIMER: some features dont have feature structs, like VK_EXT_conservative_rasterization.
//                 in such cases, add your own feature boolean to PhysicalDeviceFeaturesStruct!
//   - if so, add the struct to PhysicalDeviceFeaturesStruct
//   - also make sure to add initialization code for it in PhysicalDeviceFeaturesStruct::initialize
//   - PLEASE make sure to guard the init behind the extension beeing present in initialize
//
// 4. Now in impl_features.cpp, add the feature to either REQUIRED_FEATURES, IMPLICIT_FEATURES or EXPLICIT_FEATURES
//   - daxa uses these arrays to process features in create_feature_flags, create_problem_flags and fill_create_features
//   - orient yourself on other features.
//   - please encompass as many feature booleans into one daxa feature!
//   - now you will also have to to daxa_MissingRequiredVkFeature, daxa_DeviceImplicitFeatureFlagBits or daxa_DeviceExplicitFeatureFlagBits.
//   - please add it to the c and c++ code.
//
// 5. When adding new functions using a new daxa feature make sure to check if the feature flag is set.
//   - also consider adding a new daxa_Result code
//   - if you add a new daxa_Result code, update the print function in cpp_wrapper

namespace daxa
{
    struct PhysicalDeviceExtensionsStruct
    {
        enum Extension
        {
            physical_device_swapchain_khr,
            physical_device_conservative_rasterization_ext,
            physical_device_pipeline_library_khr,
            physical_device_pipeline_library_group_handles_khr,
            physical_device_ray_tracing_maintenance_1_khr,
            physical_device_deferred_host_operation_khr,
            physical_device_acceleration_structure_khr,
            physical_device_ray_tracing_pipeline_khr,
            physical_device_ray_query_khr,
            physical_device_ray_tracing_position_fetch_khr,
            physical_device_extended_dynamic_state_3_ext,
            physical_device_robustness2_khr,
            physical_device_shader_image_atomic_int64_ext,
            physical_device_mesh_shader_ext,
            physical_device_ray_tracing_invocation_reorder_ext,
            physical_device_shader_atomic_float_ext,
            physical_device_shader_clock_khr,
            physical_device_host_image_copy_ext,
            physical_device_line_rasterization_khr,
            // Used for frame pacing/latency profiling
            physical_device_present_id_khr,
            physical_device_present_wait_khr,
            physical_device_calibrated_timestamps_khr,
            physical_device_cooperative_vector_nv,
            physical_device_shader_viewport_index_layer_ext,
            // Vulkan Video decoding. Enabled when present; the decode queue is created in daxa_create_device_2.
            physical_device_video_queue_khr,
            physical_device_video_decode_queue_khr,
            physical_device_video_decode_h264_khr,
            physical_device_video_decode_h265_khr,
            physical_device_video_maintenance1_khr,
            physical_device_video_maintenance2_khr,
            physical_device_unified_image_layouts_khr,
            COUNT
        };
        constexpr static std::array<char const *, COUNT> extension_names = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME,
            VK_EXT_CONSERVATIVE_RASTERIZATION_EXTENSION_NAME,
            VK_KHR_PIPELINE_LIBRARY_EXTENSION_NAME,
            VK_KHR_PIPELINE_LIBRARY_GROUP_HANDLES_EXTENSION_NAME,
            VK_KHR_RAY_TRACING_MAINTENANCE_1_EXTENSION_NAME,
            VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME,
            VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME,
            VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME,
            VK_KHR_RAY_QUERY_EXTENSION_NAME,
            VK_KHR_RAY_TRACING_POSITION_FETCH_EXTENSION_NAME,
            VK_EXT_EXTENDED_DYNAMIC_STATE_3_EXTENSION_NAME,
            VK_KHR_ROBUSTNESS_2_EXTENSION_NAME,
            VK_EXT_SHADER_IMAGE_ATOMIC_INT64_EXTENSION_NAME,
            VK_EXT_MESH_SHADER_EXTENSION_NAME,
            VK_EXT_RAY_TRACING_INVOCATION_REORDER_EXTENSION_NAME,
            VK_EXT_SHADER_ATOMIC_FLOAT_EXTENSION_NAME,
            VK_KHR_SHADER_CLOCK_EXTENSION_NAME,
            VK_EXT_HOST_IMAGE_COPY_EXTENSION_NAME,
            VK_KHR_LINE_RASTERIZATION_EXTENSION_NAME,
            // Used for frame pacing/latency profiling
            VK_KHR_PRESENT_ID_EXTENSION_NAME,
            VK_KHR_PRESENT_WAIT_EXTENSION_NAME,
            VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME,
            VK_NV_COOPERATIVE_VECTOR_EXTENSION_NAME,
            VK_EXT_SHADER_VIEWPORT_INDEX_LAYER_EXTENSION_NAME,
            VK_KHR_VIDEO_QUEUE_EXTENSION_NAME,
            VK_KHR_VIDEO_DECODE_QUEUE_EXTENSION_NAME,
            VK_KHR_VIDEO_DECODE_H264_EXTENSION_NAME,
            VK_KHR_VIDEO_DECODE_H265_EXTENSION_NAME,
            VK_KHR_VIDEO_MAINTENANCE_1_EXTENSION_NAME,
            VK_KHR_VIDEO_MAINTENANCE_2_EXTENSION_NAME,
            VK_KHR_UNIFIED_IMAGE_LAYOUTS_EXTENSION_NAME,
        };
        char const * extension_name_list[COUNT] = {};
        u32 extension_name_list_size = {};
        std::array<bool, COUNT> extensions_present = {};

        auto initialize(VkPhysicalDevice physical_device) -> daxa_Result;
    };

    /// WARNING: DO NOT MOVE THIS STRUCT IN MEMORY, MUST NOT CHANGE ADDRESS!
    struct PhysicalDeviceFeaturesStruct
    {
        VkPhysicalDeviceBufferDeviceAddressFeatures physical_device_buffer_device_address_features = {};
        VkPhysicalDeviceDescriptorIndexingFeatures physical_device_descriptor_indexing_features = {};
        VkPhysicalDeviceHostQueryResetFeatures physical_device_host_query_reset_features = {};
        VkPhysicalDeviceDynamicRenderingFeatures physical_device_dynamic_rendering_features = {};
        VkPhysicalDeviceSynchronization2Features physical_device_synchronization2_features = {};
        VkPhysicalDeviceShaderDrawParametersFeatures physical_device_shader_draw_parameters_features = {};
        VkPhysicalDeviceTimelineSemaphoreFeatures physical_device_timeline_semaphore_features = {};
        VkPhysicalDeviceSubgroupSizeControlFeatures physical_device_subgroup_size_control_features = {};
        VkPhysicalDeviceScalarBlockLayoutFeatures physical_device_scalar_block_layout_features = {};
        VkPhysicalDeviceVariablePointerFeatures physical_device_variable_pointer_features = {};
        VkPhysicalDeviceExtendedDynamicState3FeaturesEXT physical_device_extended_dynamic_state3_features_ext = {};
        VkPhysicalDeviceShaderFloat16Int8Features physical_device_shader_float16_int8_features = {};
        VkPhysicalDevice8BitStorageFeatures physical_device_8bit_storage_features = {};
        VkPhysicalDevice16BitStorageFeatures physical_device_16bit_storage_features = {};
        VkPhysicalDeviceRobustness2FeaturesKHR physical_device_robustness2_features_khr = {};
        VkPhysicalDeviceVulkanMemoryModelFeatures physical_device_vulkan_memory_model_features = {};
        VkPhysicalDeviceShaderAtomicInt64Features physical_device_shader_atomic_int64_features = {};
        VkPhysicalDeviceShaderImageAtomicInt64FeaturesEXT physical_device_shader_image_atomic_int64_features_ext = {};
        VkPhysicalDeviceMeshShaderFeaturesEXT physical_device_mesh_shader_features_ext = {};
        VkPhysicalDeviceAccelerationStructureFeaturesKHR physical_device_acceleration_structure_features_khr = {};
        VkPhysicalDeviceRayTracingPipelineFeaturesKHR physical_device_ray_tracing_pipeline_features_khr = {};
        VkPhysicalDeviceRayQueryFeaturesKHR physical_device_ray_query_features_khr = {};
        VkPhysicalDeviceRayTracingPositionFetchFeaturesKHR physical_device_ray_tracing_position_fetch_features_khr = {};
        VkPhysicalDeviceRayTracingInvocationReorderFeaturesEXT physical_device_ray_tracing_invocation_reorder_features_ext = {};
        VkPhysicalDeviceShaderAtomicFloatFeaturesEXT physical_device_shader_atomic_float_features_ext = {};
        VkPhysicalDeviceShaderClockFeaturesKHR physical_device_shader_clock_features_khr = {};
        VkPhysicalDeviceHostImageCopyFeaturesEXT physical_device_host_image_copy_features_ext = {};
        VkPhysicalDeviceLineRasterizationFeaturesKHR physical_device_line_rasterization_features_khr = {};
        VkPhysicalDevicePipelineLibraryGroupHandlesFeaturesKHR physical_device_pipeline_library_group_handles_khr = {};
        VkPhysicalDeviceShaderDemoteToHelperInvocationFeatures physical_device_shader_demote_to_helper_invocation_features = {};
        VkPhysicalDevicePresentIdFeaturesKHR physical_device_present_id_features_khr = {};
        VkPhysicalDevicePresentWaitFeaturesKHR physical_device_present_wait_features_khr = {};
        VkPhysicalDeviceCooperativeVectorFeaturesNV physical_device_cooperative_vector_features_nv = {};
        VkPhysicalDeviceVideoMaintenance1FeaturesKHR physical_device_video_maintenance1_features_khr = {};
        VkPhysicalDeviceVideoMaintenance2FeaturesKHR physical_device_video_maintenance2_features_khr = {};
        VkPhysicalDeviceUnifiedImageLayoutsFeaturesKHR physical_device_unified_image_layouts_features_khr = {};
        VkPhysicalDeviceFeatures2 physical_device_features_2 = {};
        // NOTE: Must be VkBool32, the feature tables read every entry as a VkBool32.
        VkBool32 conservative_rasterization = {};
        VkBool32 swapchain = {};
        VkBool32 calibrated_timestamps = {};
        VkBool32 shader_output_layer = {};
        // Video decode needs the decode queue extensions (feature structs alone do not cover them).
        VkBool32 video_decode_queue = {};

        void initialize(PhysicalDeviceExtensionsStruct const & extensions);
    };

    auto create_feature_flags(PhysicalDeviceFeaturesStruct const & physical_device_features) -> std::pair<daxa_ImplicitFeatureFlags, daxa_ExplicitFeatureFlags>;

    auto create_problem_flags(PhysicalDeviceFeaturesStruct const & physical_device_features) -> daxa_MissingRequiredVkFeature;

    void fill_create_features(PhysicalDeviceFeaturesStruct & device_create_features, daxa_ImplicitFeatureFlags feature, daxa_ExplicitFeatureFlags explicit_features);

    struct DevicePropertiesStruct
    {
        VkPhysicalDeviceRayTracingPipelinePropertiesKHR physical_device_ray_tracing_pipeline_properties_khr = {};
        VkPhysicalDeviceAccelerationStructurePropertiesKHR physical_device_acceleration_structure_properties_khr = {};
        VkPhysicalDeviceRayTracingInvocationReorderPropertiesEXT physical_device_ray_tracing_invocation_reorder_properties_ext = {};
        VkPhysicalDeviceMeshShaderPropertiesEXT physical_device_mesh_shader_properties_ext = {};
        VkPhysicalDeviceHostImageCopyPropertiesEXT physical_device_host_image_copy_properties_ext = {};
        VkPhysicalDeviceSubgroupSizeControlProperties physical_device_subgroup_size_control_properties = {};
        VkPhysicalDeviceProperties2 physical_device_properties_2 = {};

        void initialize(daxa_DeviceImplicitFeatureFlagBits implicit_features);
    };

    void fill_daxa_device_properties(PhysicalDeviceExtensionsStruct const & extensions, PhysicalDeviceFeaturesStruct const & features, VkPhysicalDevice physical_device, daxa_DeviceProperties * out);

    /// @return the queue family the video decode queue is created from, ~0u when there is none decoding H.264.
    auto find_video_decode_queue_family(VkPhysicalDevice physical_device, daxa_VideoCodecFlags * out_codecs) -> u32;
} // namespace daxa
