#include "graphics.hpp"

#include <cstring>

#include <fstream>
#include <iostream>
#include <vector>

#include "graphics_internal.hpp"

namespace graphics {

bool createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, Buffer& buffer, const void* data) {
	auto& context = internal::context;

	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = size,
		.usage = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	// Sequential write from CPU + persistent mapping, VMA picks the right memory type
	const VmaAllocationCreateInfo allocation_info = {
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
		         VMA_ALLOCATION_CREATE_MAPPED_BIT,
		.usage = VMA_MEMORY_USAGE_AUTO,
	};

	VmaAllocationInfo allocation_result{};

	if (vmaCreateBuffer(context.allocator, &buffer_info, &allocation_info,
	                    &buffer.buffer, &buffer.allocation, &allocation_result) != VK_SUCCESS) {
		std::cerr << "Failed to allocate and create Vulkan buffer of " << size << " bytes\n";
		return false;
	}

	buffer.mapped = allocation_result.pMappedData;
	buffer.size = size;

	if (data != nullptr) {
		writeBuffer(buffer, data, size);
	}

	return true;
}

void destroyBuffer(Buffer& buffer) {
	if (buffer.buffer != VK_NULL_HANDLE) {
		vmaDestroyBuffer(internal::context.allocator, buffer.buffer, buffer.allocation);
	}

	buffer = {};
}

void writeBuffer(Buffer& buffer, const void* data, VkDeviceSize size, VkDeviceSize offset) {
	std::memcpy(static_cast<char*>(buffer.mapped) + offset, data, size_t(size));

	// No-op for HOST_COHERENT memory, required otherwise
	vmaFlushAllocation(internal::context.allocator, buffer.allocation, offset, size);
}

VkShaderModule loadShaderModule(const std::filesystem::path& path) {
	std::ifstream file(path, std::ios::binary | std::ios::ate);
	if (!file) {
		std::cerr << "Failed to open shader file " << path << '\n';
		return VK_NULL_HANDLE;
	}

	const size_t size = size_t(file.tellg());
	if (size == 0 || size % sizeof(uint32_t) != 0) {
		std::cerr << "Shader file " << path << " is not a valid SPIR-V binary\n";
		return VK_NULL_HANDLE;
	}

	// SPIR-V consists of 32-bit words, so keep the storage aligned for them
	std::vector<uint32_t> code(size / sizeof(uint32_t));
	file.seekg(0);
	file.read(reinterpret_cast<char*>(code.data()), std::streamsize(size));

	const VkShaderModuleCreateInfo module_info = {
		.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
		.codeSize = size,
		.pCode = code.data(),
	};

	VkShaderModule module;

	if (vkCreateShaderModule(internal::context.device, &module_info, nullptr,
	                         &module) != VK_SUCCESS) {
		std::cerr << "Failed to create Vulkan shader module from " << path << '\n';
		return VK_NULL_HANDLE;
	}

	return module;
}

} // namespace graphics
