#pragma once

#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

#include <daxa/c/instance.h>

// Process-global allocator used by daxa for Vulkan host allocations, VMA and daxa's own heap objects.
// Installed by daxa_create_instance when daxa_InstanceInfo::allocator is set.
// The installed callbacks stay active for the rest of the process (objects may outlive the instance).

void daxa_impl_set_allocator(daxa_AllocatorCallbacks const * callbacks);
auto daxa_impl_has_user_allocator() -> bool;
auto daxa_impl_alloc(size_t size, size_t alignment) -> void *;
void daxa_impl_free(void * ptr);

// Returns nullptr when no user allocator was installed (driver default allocation).
auto daxa_vk_alloc() -> VkAllocationCallbacks const *;

template <typename T, typename... Args>
auto daxa_new(Args &&... args) -> T *
{
    void * mem = daxa_impl_alloc(sizeof(T), alignof(T));
    if (mem == nullptr)
    {
        throw std::bad_alloc{};
    }
    try
    {
        return ::new (mem) T(std::forward<Args>(args)...);
    }
    catch (...)
    {
        daxa_impl_free(mem);
        throw;
    }
}

template <typename T>
void daxa_delete(T * ptr)
{
    if (ptr != nullptr)
    {
        ptr->~T();
        daxa_impl_free(const_cast<std::remove_const_t<T> *>(ptr));
    }
}

template <typename T>
struct DaxaDeleter
{
    void operator()(T * ptr) const { daxa_delete(ptr); }
};

template <typename T>
struct DaxaAllocator
{
    using value_type = T;
    using propagate_on_container_move_assignment = std::true_type;
    using is_always_equal = std::true_type;
    DaxaAllocator() noexcept = default;
    template <typename U>
    DaxaAllocator(DaxaAllocator<U> const &) noexcept {}
    auto allocate(size_t n) -> T *
    {
        void * mem = daxa_impl_alloc(n * sizeof(T), alignof(T));
        if (mem == nullptr)
        {
            throw std::bad_alloc{};
        }
        return static_cast<T *>(mem);
    }
    void deallocate(T * ptr, size_t) noexcept { daxa_impl_free(ptr); }
    template <typename U>
    auto operator==(DaxaAllocator<U> const &) const noexcept -> bool { return true; }
};
