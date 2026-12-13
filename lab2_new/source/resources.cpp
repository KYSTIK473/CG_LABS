#include "resources.hpp"
#include <stdexcept>
#include <string>

namespace lab {
void check(VkResult r, const char *op) {
    if (r != VK_SUCCESS)
        throw std::runtime_error(std::string(op) + " (VkResult " + std::to_string(r) + ")");
}
void Buffer::host(VkDeviceSize bytes, VkBufferUsageFlags usage, const void *data) {
    if (!graphics::createBuffer(bytes, usage, *this, data))
        throw std::runtime_error("VMA buffer allocation failed");
}
Uploader::Uploader() {
    VkCommandPoolCreateInfo ci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    ci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    ci.queueFamilyIndex = context.graphics_queue_index;
    check(vkCreateCommandPool(context.device, &ci, nullptr, &pool), "upload command pool");
}
Uploader::~Uploader() { vkDestroyCommandPool(context.device, pool, nullptr); }
void Uploader::submit(const std::function<void(VkCommandBuffer)> &record) {
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = pool;
    ai.commandBufferCount = 1;
    VkCommandBuffer cmd{};
    check(vkAllocateCommandBuffers(context.device, &ai, &cmd), "upload command buffer");
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check(vkBeginCommandBuffer(cmd, &begin), "begin upload");
    record(cmd);
    check(vkEndCommandBuffer(cmd), "end upload");
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    check(vkQueueSubmit(context.graphics_queue, 1, &si, VK_NULL_HANDLE), "submit upload");
    check(vkQueueWaitIdle(context.graphics_queue), "finish upload");
    vkFreeCommandBuffers(context.device, pool, 1, &cmd);
}
void Uploader::geometry(Buffer &dest, const void *data, VkDeviceSize bytes, VkBufferUsageFlags usage) {
    Buffer staging;
    staging.host(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, data);
    VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    ci.size = bytes;
    ci.usage = usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VmaAllocationCreateInfo ai{};
    ai.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    ai.requiredFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    check(vmaCreateBuffer(context.allocator, &ci, &ai, &dest.buffer, &dest.allocation, nullptr),
          "device geometry");
    dest.size = bytes;
    submit([&](VkCommandBuffer cmd) {
        VkBufferCopy copy{0, 0, bytes};
        vkCmdCopyBuffer(cmd, staging.buffer, dest.buffer, 1, &copy);
        VkMemoryBarrier b{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
        b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        b.dstAccessMask = VK_ACCESS_INDEX_READ_BIT | VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;
        vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 1,
                             &b, 0, nullptr, 0, nullptr);
    });
}

} // namespace lab
