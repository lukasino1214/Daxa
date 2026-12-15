#pragma once

#include "impl_core.hpp"

#include <daxa/c/video.h>
#include <daxa/video.hpp>

#include <vector>

namespace daxa
{
    struct VideoFunctions
    {
        PFN_vkGetPhysicalDeviceVideoCapabilitiesKHR vkGetPhysicalDeviceVideoCapabilitiesKHR = {};
        PFN_vkGetPhysicalDeviceVideoFormatPropertiesKHR vkGetPhysicalDeviceVideoFormatPropertiesKHR = {};
        PFN_vkCreateVideoSessionKHR vkCreateVideoSessionKHR = {};
        PFN_vkDestroyVideoSessionKHR vkDestroyVideoSessionKHR = {};
        PFN_vkGetVideoSessionMemoryRequirementsKHR vkGetVideoSessionMemoryRequirementsKHR = {};
        PFN_vkBindVideoSessionMemoryKHR vkBindVideoSessionMemoryKHR = {};
        PFN_vkCmdBeginVideoCodingKHR vkCmdBeginVideoCodingKHR = {};
        PFN_vkCmdEndVideoCodingKHR vkCmdEndVideoCodingKHR = {};
        PFN_vkCmdControlVideoCodingKHR vkCmdControlVideoCodingKHR = {};
        PFN_vkCmdDecodeVideoKHR vkCmdDecodeVideoKHR = {};

        /// @return true when every entry point was found.
        auto load(VkInstance vk_instance, VkDevice vk_device) -> bool;
    };

    struct VideoSessionZombie
    {
        VkVideoSessionKHR vk_video_session = {};
        std::vector<VmaAllocation> allocations = {};
    };
} // namespace daxa

struct daxa_ImplVideoSession final : ImplHandle
{
    daxa_Device device = {};
    daxa_VideoSessionInfo info = {};
    daxa_VideoDecodeCapabilities capabilities = {};
    VkVideoSessionKHR vk_video_session = {};
    std::vector<VmaAllocation> allocations = {};

    static void zero_ref_callback(ImplHandle const * handle);
};

/// Destroys a video session zombie (session and memory).
void destroy_video_session_zombie(daxa_Device device, daxa::VideoSessionZombie & zombie);
