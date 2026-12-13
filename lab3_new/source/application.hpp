#pragma once
#include "graphics_internal.hpp"
#include <filesystem>

namespace application {
const char* title();
void initialize(const std::filesystem::path& resourceDir, int preset);
void update(float deltaTime);
void render(const graphics::internal::FrameData& frame);
void shutdown();
} // namespace application
