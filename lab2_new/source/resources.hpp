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
class Uploader {
    VkCommandPool pool{};
    void submit(const std::function<void(VkCommandBuffer)> &record);

  public:
    Uploader();
    ~Uploader();
    void geometry(Buffer &dest, const void *data, VkDeviceSize bytes, VkBufferUsageFlags usage);
};

} // namespace lab
