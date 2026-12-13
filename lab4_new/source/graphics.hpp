#pragma once

#include <cstddef>
#include <filesystem>

#include <vulkan/vulkan_core.h>

#include <vk_mem_alloc.h>

namespace graphics {

// Buffer in memory visible to both CPU and GPU, persistently mapped
struct Buffer {
	VkBuffer buffer = VK_NULL_HANDLE;
	VmaAllocation allocation = VK_NULL_HANDLE;
	void* mapped = nullptr;
	VkDeviceSize size = 0;
};

// Creates a host-visible buffer and optionally fills it with initial data
bool createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, Buffer& buffer,
                  const void* data = nullptr);
void destroyBuffer(Buffer& buffer);

// Copies data into a mapped buffer and makes it visible to the GPU
void writeBuffer(Buffer& buffer, const void* data, VkDeviceSize size, VkDeviceSize offset = 0);

// Loads a SPIR-V binary compiled by glslc (path is relative to the working directory)
VkShaderModule loadShaderModule(const std::filesystem::path& path);

} // namespace graphics
