#include "impl_core.hpp"
#include "impl_allocator.hpp"

#include <atomic>
#include <cstdlib>

namespace
{
    auto default_allocate(void *, size_t size, size_t alignment) -> void *
    {
        if (alignment < alignof(std::max_align_t))
        {
            alignment = alignof(std::max_align_t);
        }
#if defined(_WIN32)
        return _aligned_malloc(size, alignment);
#else
        size = (size + alignment - 1) & ~(alignment - 1);
        return std::aligned_alloc(alignment, size);
#endif
    }
    void default_free(void *, void * ptr)
    {
#if defined(_WIN32)
        _aligned_free(ptr);
#else
        std::free(ptr);
#endif
    }

    daxa_AllocatorCallbacks g_callbacks = {
        .user_data = nullptr,
        .allocate = default_allocate,
        .reallocate = nullptr,
        .free = default_free,
    };
    std::atomic_bool g_has_user_allocator = false;
    // Set once daxa allocated anything (heap or Vulkan). After that the allocator can no longer change,
    // as memory/objects would be freed with a different allocator than the one they came from.
    std::atomic_bool g_locked = false;

    auto VKAPI_PTR vk_allocation(void *, size_t size, size_t alignment, VkSystemAllocationScope) -> void *
    {
        return g_callbacks.allocate(g_callbacks.user_data, size, alignment);
    }
    auto VKAPI_PTR vk_reallocation(void *, void * original, size_t size, size_t alignment, VkSystemAllocationScope) -> void *
    {
        return g_callbacks.reallocate(g_callbacks.user_data, original, size, alignment);
    }
    void VKAPI_PTR vk_free(void *, void * memory)
    {
        if (memory != nullptr)
        {
            g_callbacks.free(g_callbacks.user_data, memory);
        }
    }

    VkAllocationCallbacks const g_vk_callbacks = {
        .pUserData = nullptr,
        .pfnAllocation = vk_allocation,
        .pfnReallocation = vk_reallocation,
        .pfnFree = vk_free,
        .pfnInternalAllocation = nullptr,
        .pfnInternalFree = nullptr,
    };
} // namespace

void daxa_impl_set_allocator(daxa_AllocatorCallbacks const * callbacks)
{
    if (callbacks == nullptr)
    {
        return;
    }
    DAXA_DBG_ASSERT_TRUE_M(callbacks->allocate != nullptr && callbacks->reallocate != nullptr && callbacks->free != nullptr,
                           "daxa_AllocatorCallbacks: allocate, reallocate and free must all be set");
    if (callbacks->allocate == nullptr || callbacks->reallocate == nullptr || callbacks->free == nullptr)
    {
        return;
    }
    bool const same = g_has_user_allocator.load() &&
                      g_callbacks.allocate == callbacks->allocate &&
                      g_callbacks.reallocate == callbacks->reallocate &&
                      g_callbacks.free == callbacks->free &&
                      g_callbacks.user_data == callbacks->user_data;
    if (same)
    {
        return;
    }
    DAXA_DBG_ASSERT_TRUE_M(!g_locked.load(),
                           "daxa: the allocator must be installed by the first instance, before daxa allocated anything; ignoring new allocator");
    if (g_locked.load())
    {
        return;
    }
    g_callbacks = *callbacks;
    g_has_user_allocator.store(true);
}

auto daxa_impl_has_user_allocator() -> bool
{
    return g_has_user_allocator.load(std::memory_order_relaxed);
}

auto daxa_impl_alloc(size_t size, size_t alignment) -> void *
{
    g_locked.store(true, std::memory_order_relaxed);
    return g_callbacks.allocate(g_callbacks.user_data, size, alignment);
}

void daxa_impl_free(void * ptr)
{
    if (ptr != nullptr)
    {
        g_callbacks.free(g_callbacks.user_data, ptr);
    }
}

auto daxa_vk_alloc() -> VkAllocationCallbacks const *
{
    g_locked.store(true, std::memory_order_relaxed);
    return daxa_impl_has_user_allocator() ? &g_vk_callbacks : nullptr;
}
