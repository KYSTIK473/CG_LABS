#define GLFW_INCLUDE_NONE
#include "application.hpp"
#include "resources.hpp"
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
void saveFrame(lab::Buffer &buffer, const std::filesystem::path &path, VkExtent2D extent) {
    auto format = lab::context.swapchain_format;
    bool bgra = format == VK_FORMAT_B8G8R8A8_SRGB || format == VK_FORMAT_B8G8R8A8_UNORM;
    if (!bgra && format != VK_FORMAT_R8G8B8A8_SRGB && format != VK_FORMAT_R8G8B8A8_UNORM)
        throw std::runtime_error("Capture requires an 8-bit RGBA or BGRA swapchain");
    lab::check(vkQueueWaitIdle(lab::context.graphics_queue), "wait for capture");
    lab::check(vmaInvalidateAllocation(lab::context.allocator, buffer.allocation, 0, VK_WHOLE_SIZE),
               "read capture");
    auto *pixels = static_cast<unsigned char *>(buffer.mapped);
    std::ofstream file(path, std::ios::binary);
    file << "P6\n" << extent.width << " " << extent.height << "\n255\n";
    for (size_t i = 0; i < size_t(extent.width) * extent.height; ++i) {
        auto p = pixels + 4 * i;
        char rgb[] = {char(p[bgra ? 2 : 0]), char(p[1]), char(p[bgra ? 0 : 2])};
        file.write(rgb, 3);
    }
    if (!file)
        throw std::runtime_error("Cannot write capture");
}
int run(int argc, char **argv) {
    int preset = 0;
    std::filesystem::path capture;
    for (int i = 1; i < argc; ++i) {
        std::string_view opt = argv[i];
        if (opt == "--preset" && i + 1 < argc)
            preset = std::stoi(argv[++i]);
        else if (opt == "--capture" && i + 1 < argc)
            capture = argv[++i];
        else
            throw std::runtime_error("Usage: lab2 [--preset 0|1|2] [--capture frame.ppm]");
    }
    if (preset < 0 || preset > 2)
        throw std::runtime_error("Preset must be 0, 1 or 2");
    if (!glfwInit())
        throw std::runtime_error("GLFW initialization failed");
    struct GLFWGuard {
        ~GLFWGuard() { glfwTerminate(); }
    } glfw;
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    if (!capture.empty())
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow *window = glfwCreateWindow(1280, 720, application::title(), nullptr, nullptr);
    if (!window)
        throw std::runtime_error("GLFW window creation failed");
    glfwSetFramebufferSizeCallback(window,
                                   [](GLFWwindow *, int w, int h) { graphics::internal::resize(w, h); });
    ImGui::CreateContext();
    struct ImGuiGuard {
        ~ImGuiGuard() { ImGui::DestroyContext(); }
    } imgui;
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    auto &style = ImGui::GetStyle();
    style.WindowRounding = 0;
    style.FrameRounding = 3;
    style.WindowPadding = {13, 12};
    style.ItemSpacing = {7, 7};
    if (!ImGui_ImplGlfw_InitForVulkan(window, true))
        throw std::runtime_error("ImGui GLFW backend failed");
    struct BackendGuard {
        ~BackendGuard() { ImGui_ImplGlfw_Shutdown(); }
    } backend;
    if (!graphics::internal::initialize(window, false, !capture.empty()))
        throw std::runtime_error("Vulkan initialization failed");
    struct GraphicsGuard {
        ~GraphicsGuard() { graphics::internal::shutdown(); }
    } graphics;
    application::initialize(std::filesystem::absolute(argv[0]).parent_path(), preset);
    struct ApplicationGuard {
        ~ApplicationGuard() { application::shutdown(); }
    } applicationGuard;
    double previous = glfwGetTime();
    for (int frameIndex = 0; !glfwWindowShouldClose(window); ++frameIndex) {
        glfwPollEvents();
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        if (w == 0 || h == 0) {
            glfwWaitEventsTimeout(.1);
            continue;
        }
        auto frame = graphics::internal::prepare();
        if (!frame.command_buffer)
            throw std::runtime_error("Swapchain acquire failed");
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        auto now = glfwGetTime();
        application::update(float(std::min(.1, now - previous)));
        previous = now;
        ImGui::Render();
        application::render(frame);
        if (!capture.empty() && frameIndex >= 2) {
            lab::Buffer readback;
            auto size = lab::context.swapchain_extent;
            readback.host(VkDeviceSize(size.width) * size.height * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT);
            graphics::internal::submitAndPresent(readback.buffer);
            saveFrame(readback, capture, size);
            break;
        }
        graphics::internal::submitAndPresent();
    }
    return EXIT_SUCCESS;
}
} // namespace
int main(int argc, char **argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return EXIT_FAILURE;
    }
}
