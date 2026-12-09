#pragma once

#include "impl_core.hpp"
#include "impl_features.hpp"

#include <daxa/c/instance.h>

struct ImplPhysicalDevice
{
    PhysicalDeviceExtensionsStruct extensions = {};
    PhysicalDeviceFeaturesStruct features = {};
    VkPhysicalDevice vk_handle = {};
};

struct daxa_ImplInstance final : ImplHandle
{
    InstanceInfo info = {};
    std::string engine_name = {};
    std::string app_name = {};
    // Copy of the user allocator, info.allocator points here (or is null).
    daxa_AllocatorCallbacks allocator = {};
    VkInstance vk_instance = {};

    // VK_KHR_get_surface_capabilities2 (required instance extension).
    PFN_vkGetPhysicalDeviceSurfaceFormats2KHR vkGetPhysicalDeviceSurfaceFormats2KHR = {};
    PFN_vkGetPhysicalDeviceSurfaceCapabilities2KHR vkGetPhysicalDeviceSurfaceCapabilities2KHR = {};

    std::vector<ImplPhysicalDevice> device_internals = {};
    std::vector<daxa_DeviceProperties> device_properties = {};

    static void zero_ref_callback(ImplHandle const * handle);

    auto initialize_physical_devices() -> daxa_Result;
};