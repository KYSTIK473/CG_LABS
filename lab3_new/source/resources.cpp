#include "resources.hpp"
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#define STBI_ONLY_PNG
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
namespace lab {
void check(VkResult r, const char *op) {
    if (r != VK_SUCCESS)
        throw std::runtime_error(std::string(op) + " (VkResult " + std::to_string(r) + ")");
}
void Buffer::host(VkDeviceSize bytes, VkBufferUsageFlags usage, const void *data) {
    if (!graphics::createBuffer(bytes, usage, *this, data))
        throw std::runtime_error("VMA buffer allocation failed");
}
Image::~Image() {
    if (view)
        vkDestroyImageView(context.device, view, nullptr);
    if (handle)
        vmaDestroyImage(context.allocator, handle, memory);
}
void Image::create(uint32_t w, uint32_t h, VkFormat format, VkImageUsageFlags usage,
                   VkImageAspectFlags aspect) {
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = format;
    ci.extent = {w, h, 1};
    ci.mipLevels = ci.arrayLayers = 1;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.usage = usage;
    VmaAllocationCreateInfo ai{};
    ai.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    check(vmaCreateImage(context.allocator, &ci, &ai, &handle, &memory, nullptr), "vmaCreateImage");
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = handle;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = format;
    vi.subresourceRange = {aspect, 0, 1, 0, 1};
    check(vkCreateImageView(context.device, &vi, nullptr, &view), "vkCreateImageView");
}
void transition(VkCommandBuffer cmd, const Image &image, VkImageAspectFlags aspect, VkImageLayout from,
                VkImageLayout to, VkPipelineStageFlags src, VkPipelineStageFlags dst, VkAccessFlags srcAccess,
                VkAccessFlags dstAccess) {
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcAccessMask = srcAccess;
    b.dstAccessMask = dstAccess;
    b.oldLayout = from;
    b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = image.handle;
    b.subresourceRange = {aspect, 0, 1, 0, 1};
    vkCmdPipelineBarrier(cmd, src, dst, 0, 0, nullptr, 0, nullptr, 1, &b);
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
void Uploader::texture(Image &dest, const std::filesystem::path &path, VkFormat format) {
    // Read via filesystem::path so a Unicode installation path works on Windows.
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
        throw std::runtime_error("Missing texture: " + path.filename().string());
    std::vector<stbi_uc> bytes(static_cast<size_t>(file.tellg()));
    file.seekg(0);
    file.read(reinterpret_cast<char *>(bytes.data()), bytes.size());
    int w, h, n;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(bytes.data(), int(bytes.size()), &w, &h, &n, 4), stbi_image_free);
    if (!pixels)
        throw std::runtime_error("Invalid PNG: " + path.filename().string());
    Buffer staging;
    staging.host(VkDeviceSize(w) * h * 4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, pixels.get());
    dest.create(w, h, format, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                VK_IMAGE_ASPECT_COLOR_BIT);
    submit([&](VkCommandBuffer cmd) {
        transition(cmd, dest, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_UNDEFINED,
                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                   VK_PIPELINE_STAGE_TRANSFER_BIT, 0, VK_ACCESS_TRANSFER_WRITE_BIT);
        VkBufferImageCopy region{};
        region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.imageExtent = {uint32_t(w), uint32_t(h), 1};
        vkCmdCopyBufferToImage(cmd, staging.buffer, dest.handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                               &region);
        transition(cmd, dest, VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_TRANSFER_BIT,
                   VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
                   VK_ACCESS_SHADER_READ_BIT);
    });
}
VkSampler makeSampler(bool depth) {
    VkSamplerCreateInfo ci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    ci.magFilter = ci.minFilter = depth ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
    ci.addressModeU = ci.addressModeV = ci.addressModeW =
        depth ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER : VK_SAMPLER_ADDRESS_MODE_REPEAT;
    ci.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
    ci.compareEnable = depth;
    ci.compareOp = VK_COMPARE_OP_LESS;
    VkSampler result{};
    check(vkCreateSampler(context.device, &ci, nullptr, &result), "vkCreateSampler");
    return result;
}
} // namespace lab
