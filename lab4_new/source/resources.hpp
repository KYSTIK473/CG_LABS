#pragma once
#include "graphics.hpp"
#include "graphics_internal.hpp"
#include <functional>

namespace lab {
using graphics::internal::context;
void check(VkResult result, const char *operation);
struct Buffer : graphics::Buffer {
    Buffer() = default;
    Buffer(const Buffer &) = delete;
    ~Buffer() { graphics::destroyBuffer(*this); }
    void host(VkDeviceSize bytes, VkBufferUsageFlags usage, const void *data = nullptr);
};
struct Image {
    VkImage handle{};
    VmaAllocation memory{};
    VkImageView view{};
    Image() = default;
    Image(const Image &) = delete;
    ~Image();
    void create(uint32_t width, uint32_t height, VkFormat format, VkImageUsageFlags usage,
                VkImageAspectFlags aspect);
};
void transition(VkCommandBuffer cmd, const Image &image, VkImageAspectFlags aspect, VkImageLayout from,
                VkImageLayout to, VkPipelineStageFlags src, VkPipelineStageFlags dst, VkAccessFlags srcAccess,
                VkAccessFlags dstAccess);
class Uploader {
    VkCommandPool pool{};
    void submit(const std::function<void(VkCommandBuffer)> &record);

  public:
    Uploader();
    ~Uploader();
    void geometry(Buffer &dest, const void *data, VkDeviceSize bytes, VkBufferUsageFlags usage);
    void texture(Image &dest, const std::filesystem::path &path, VkFormat format);
};
VkSampler makeSampler(bool depth);
} // namespace lab
