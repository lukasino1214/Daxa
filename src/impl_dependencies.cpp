#include <cstddef>
void * daxa_impl_alloc(size_t size, size_t alignment);
void daxa_impl_free(void * ptr);
// Only used by VMA when VmaAllocatorCreateInfo::pAllocationCallbacks is null.
#define VMA_SYSTEM_ALIGNED_MALLOC(size, alignment) daxa_impl_alloc((size), (alignment))
#define VMA_SYSTEM_ALIGNED_FREE(ptr) daxa_impl_free(ptr)
#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>
