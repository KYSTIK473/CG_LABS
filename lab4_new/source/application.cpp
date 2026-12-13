// ЛР №4. Карта тени солнца. Вариант 12.
#include "application.hpp"
#include "linalg.hpp"
#include "resources.hpp"
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace lab {
using namespace linalg;

struct Vec4 { float x, y, z, w; };
Vec4 pack(Vec3 v, float w = 0) { return {v.x, v.y, v.z, w}; }
Vec3 direction(Vec3 v) { return dot(v, v) > 1e-8f ? normalize(v) : Vec3{0, -1, 0}; }
struct Vertex { Vec3 position, normal; float uv[2]; };
struct Geometry {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
};

Geometry makeGeometry() {
    Geometry mesh{};
    // The same eight corners as in lab 1. Each face now owns its UV seam and normal.
    const int faces[][4] = {{4, 5, 7, 6}, {1, 0, 2, 3}, {5, 1, 3, 7},
                            {0, 4, 6, 2}, {6, 7, 3, 2}, {0, 1, 5, 4}};
    const float uv[][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    for (const auto &face : faces) {
        const auto base = uint32_t(mesh.vertices.size());
        Vec3 p[4];
        for (int i = 0; i < 4; ++i) {
            int k = face[i];
            p[i] = {float(k & 1) - .5f, float((k >> 1) & 1) - .5f, float((k >> 2) & 1) - .5f};
        }
        Vec3 n = normalize(cross(p[1] - p[0], p[2] - p[0]));
        for (int i = 0; i < 4; ++i)
            mesh.vertices.push_back({p[i], n, {uv[i][0], uv[i][1]}});
        for (int j : {0, 1, 2, 0, 2, 3})
            mesh.indices.push_back(base + j);
    }
    return mesh;
}

struct Scene {
    Vec3 eye{5.6f, 4.4f, 7.2f};
    float yaw = -128, pitch = -21, fov = 45;
    Vec3 sunAxis{.85f, -1, -.55f}, sunColor{1, .95f, .87f}, ambient{.14f, .15f, .18f};
    float sunPower = 1;
    Vec3 cubePosition{0, 1.05f, 0}, cubeAngles{0, 12, 0};
    Vec3 albedo{1, 1, 1}, specular{.55f, .55f, .55f};
    float exponent = 46;
    bool shadows = true;
    float area = 6.0f, bias = 1.5f, slope = 1.8f;
    int presetIndex = 0;
    void preset(int index);
    void update(float dt);
    void panel();
};
const char *title() { return "Lab 4 | Variant 12 | Sun shadow"; }

Mat4 lightView(Vec3 origin, Vec3 axis) {
    Vec3 f = direction(axis);
    Vec3 up = std::abs(f.y) > .98f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
    return lookAt(origin, origin + f, up);
}
Vec3 cameraForward(const Scene &s) {
    float p = radians(s.pitch), y = radians(s.yaw);
    return {std::cos(p) * std::cos(y), std::sin(p), std::cos(p) * std::sin(y)};
}
float panelWidth() { return std::min(315.0f, ImGui::GetIO().DisplaySize.x * .38f); }
void Scene::update(float dt) {
    ImGuiIO &io = ImGui::GetIO();
    if (!io.WantCaptureMouse && ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
        yaw += io.MouseDelta.x * .22f;
        pitch = std::clamp(pitch - io.MouseDelta.y * .22f, -89.f, 89.f);
    }
    if (!io.WantCaptureMouse)
        fov = std::clamp(fov - io.MouseWheel * 2, 22.f, 88.f);
    if (io.WantCaptureKeyboard)
        return;
    Vec3 forward = cameraForward(*this), right = normalize(cross(forward, {0, 1, 0}));
    Vec3 step{};
    if (ImGui::IsKeyDown(ImGuiKey_W))
        step = step + forward;
    if (ImGui::IsKeyDown(ImGuiKey_S))
        step = step - forward;
    if (ImGui::IsKeyDown(ImGuiKey_D))
        step = step + right;
    if (ImGui::IsKeyDown(ImGuiKey_A))
        step = step - right;
    if (ImGui::IsKeyDown(ImGuiKey_E))
        step.y += 1;
    if (ImGui::IsKeyDown(ImGuiKey_Q))
        step.y -= 1;
    if (dot(step, step) > 0)
        eye = eye + normalize(step) * (dt * 4);
}

void Scene::preset(int index) {
    *this = Scene();
    presetIndex = index;
    if (index == 1) shadows = false;
    if (index == 2) sunAxis = {-.9f, -.75f, -.35f};
}
void Scene::panel() {
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({panelWidth(), ImGui::GetIO().DisplaySize.y});
    ImGui::Begin(title(), nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
    const char *presets[] = {"Sun shadow", "Shadow off", "Sun turned"};
    int choice = presetIndex;
    if (ImGui::Combo("Preset", &choice, presets, 3)) preset(choice);
    if (ImGui::CollapsingHeader("Shadow map", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Sun shadows", &shadows);
        ImGui::SliderFloat("Sun half-width", &area, 2, 18);
        ImGui::SliderFloat("Constant bias", &bias, 0, 12);
        ImGui::SliderFloat("Slope bias", &slope, 0, 8);
    }
    if (ImGui::CollapsingHeader("Camera")) {
        ImGui::DragFloat3("Eye", &eye.x, .04f);
        ImGui::DragFloat("Yaw", &yaw, .4f);
        ImGui::SliderFloat("Pitch", &pitch, -89, 89);
        ImGui::SliderFloat("Field of view", &fov, 22, 88);
        ImGui::TextWrapped("WASD to move, Q/E for height. Right-drag to look. Scroll to zoom.");
    }
    if (ImGui::CollapsingHeader("Sun and ambient", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragFloat3("Sun direction", &sunAxis.x, .02f, -1, 1);
        ImGui::ColorEdit3("Sun color", &sunColor.x);
        ImGui::SliderFloat("Sun power", &sunPower, 0, 4);
        ImGui::ColorEdit3("Ambient", &ambient.x);
    }
    if (ImGui::CollapsingHeader("Cube", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::DragFloat3("Translation", &cubePosition.x, .03f);
        ImGui::DragFloat3("Rotation", &cubeAngles.x, .5f);
        ImGui::ColorEdit3("Albedo", &albedo.x);
        ImGui::ColorEdit3("Specular", &specular.x);
        ImGui::SliderFloat("Exponent", &exponent, 1, 200);
    }
    ImGui::End();
}

struct Uniforms {
    Mat4 viewProjection, model, lightVP;
    Vec4 eye, ambient, sunDirection, sunColor, albedo, specular;
};
static_assert(sizeof(Uniforms) == 288);
constexpr auto vertex = VK_SHADER_STAGE_VERTEX_BIT, fragment = VK_SHADER_STAGE_FRAGMENT_BIT;
class Renderer {
    std::filesystem::path root;
    Buffer vertices, indices, uniforms;
    VkDescriptorSetLayout setLayout{};
    VkDescriptorPool pool{};
    VkDescriptorSet set{};
    VkPipelineLayout layout{};
    VkPipeline surface{};
    static constexpr uint32_t shadowSize = 1024;
    uint32_t stride{};
    Image logo, depth;
    VkSampler surfaceSampler{}, depthSampler{};
    VkFormat depthFormat{};
    VkPipeline shadow{};
    bool depthReady = false;
    void drawObjects(VkCommandBuffer cmd);
    void drawDepth(VkCommandBuffer cmd, const Scene &s);
    void descriptors();
    void upload(const Scene &s, float aspect);
    VkPipeline pipeline(const char *vert, const char *frag);
  public:
    explicit Renderer(std::filesystem::path files) : root(std::move(files)) {}
    void initialize();
    void render(const graphics::internal::FrameData &frame, const Scene &s);
    ~Renderer();
};

void viewport(VkCommandBuffer cmd, uint32_t x, uint32_t w, uint32_t h) {
    VkViewport vp{float(x), 0, float(w), float(h), 0, 1};
    VkRect2D scissor{{int32_t(x), 0}, {w, h}};
    vkCmdSetViewport(cmd, 0, 1, &vp);
    vkCmdSetScissor(cmd, 0, 1, &scissor);
}

void Renderer::initialize() {
    Uploader loader;
    auto mesh = makeGeometry();
    loader.geometry(vertices, mesh.vertices.data(), mesh.vertices.size() * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    loader.geometry(indices, mesh.indices.data(), mesh.indices.size() * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(context.physical_device, &props);
    auto alignment = props.limits.minUniformBufferOffsetAlignment;
    stride = uint32_t((sizeof(Uniforms) + alignment - 1) / alignment * alignment);
    uniforms.host(2 * stride, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
    loader.texture(logo, root / "assets" / "mai.png", VK_FORMAT_R8G8B8A8_SRGB);
    surfaceSampler = makeSampler(false);

    for (auto f : {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D16_UNORM}) {
        VkFormatProperties p{};
        vkGetPhysicalDeviceFormatProperties(context.physical_device, f, &p);
        auto flags = VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
        if ((p.optimalTilingFeatures & flags) == flags) {
            depthFormat = f;
            break;
        }
    }
    if (depthFormat == VK_FORMAT_UNDEFINED)
        throw std::runtime_error("No sampleable depth attachment format");
    depth.create(shadowSize, shadowSize, depthFormat,
                     VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                     VK_IMAGE_ASPECT_DEPTH_BIT);
    depthSampler = makeSampler(true);
    descriptors();
    surface = pipeline("hexahedron.vert", "hexahedron.frag");
    shadow = pipeline("shadow.vert", nullptr);
}

void Renderer::descriptors() {
    constexpr auto bufferType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
    VkDescriptorSetLayoutBinding bindings[] = {{0, bufferType, 1, vertex | fragment, nullptr},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, fragment, nullptr},
        {2, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, fragment, nullptr}};
    VkDescriptorSetLayoutCreateInfo si{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    si.bindingCount = 3;
    si.pBindings = bindings;
    check(vkCreateDescriptorSetLayout(context.device, &si, nullptr, &setLayout), "set layout");
    VkDescriptorPoolSize sizes[] = {{bufferType, 1}, {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2}};
    VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pi.maxSets = 1;
    pi.poolSizeCount = 2;
    pi.pPoolSizes = sizes;
    check(vkCreateDescriptorPool(context.device, &pi, nullptr, &pool), "descriptor pool");
    VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    ai.descriptorPool = pool;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &setLayout;
    check(vkAllocateDescriptorSets(context.device, &ai, &set), "descriptor set");

    VkDescriptorBufferInfo bufferInfo{uniforms.buffer, 0, sizeof(Uniforms)};
    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = set;
    write.descriptorCount = 1;
    write.descriptorType = bufferType;
    write.pBufferInfo = &bufferInfo;
    vkUpdateDescriptorSets(context.device, 1, &write, 0, nullptr);
    auto bindImage = [&](uint32_t binding, VkImageView view, VkSampler sampler, VkImageLayout imageLayout) {
        VkDescriptorImageInfo image{sampler, view, imageLayout};
        VkWriteDescriptorSet imageWrite{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        imageWrite.dstSet = set;
        imageWrite.dstBinding = binding;
        imageWrite.descriptorCount = 1;
        imageWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        imageWrite.pImageInfo = &image;
        vkUpdateDescriptorSets(context.device, 1, &imageWrite, 0, nullptr);
    };
    bindImage(1, logo.view, surfaceSampler, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    bindImage(2, depth.view, depthSampler, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);

    VkPipelineLayoutCreateInfo li{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.setLayoutCount = 1;
    li.pSetLayouts = &setLayout;
    check(vkCreatePipelineLayout(context.device, &li, nullptr, &layout), "pipeline layout");
}
VkPipeline Renderer::pipeline(const char *vert, const char *frag) {
    struct Module {
        VkShaderModule value{};
        ~Module() { vkDestroyShaderModule(context.device, value, nullptr); }
    } vs, fs;
    auto load = [&](const char *name) {
        auto path = root / "shaders" / (std::string(name) + ".spv");
        auto module = graphics::loadShaderModule(path);
        if (!module)
            throw std::runtime_error("Shader load failed: " + std::string(name));
        return module;
    };
    vs.value = load(vert);
    if (frag)
        fs.value = load(frag);
    VkPipelineShaderStageCreateInfo stages[] = {
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, vertex, vs.value, "main", nullptr},
        {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, fragment, fs.value, "main",
         nullptr}};
    VkVertexInputBindingDescription binding{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription attrs[] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)},
        {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)}};
    VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    input.vertexBindingDescriptionCount = 1;
    input.pVertexBindingDescriptions = &binding;
    input.vertexAttributeDescriptionCount = frag ? 3 : 1;
    input.pVertexAttributeDescriptions = attrs;
    VkPipelineInputAssemblyStateCreateInfo assembly{
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.scissorCount = vp.viewportCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_BACK_BIT;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1;
    rs.depthBiasEnable = !frag;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = ds.depthWriteEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState color{};
    color.colorWriteMask = 15;
    VkPipelineColorBlendStateCreateInfo blend{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    blend.attachmentCount = frag ? 1 : 0;
    blend.pAttachments = &color;
    VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR,
                               VK_DYNAMIC_STATE_DEPTH_BIAS};
    VkPipelineDynamicStateCreateInfo dynamic{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamic.dynamicStateCount = frag ? 2 : 3;
    dynamic.pDynamicStates = states;
    VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
    rendering.depthAttachmentFormat = depthFormat;
    VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    ci.pNext = frag ? nullptr : &rendering;
    ci.stageCount = frag ? 2 : 1;
    ci.pStages = stages;
    ci.pVertexInputState = &input;
    ci.pInputAssemblyState = &assembly;
    ci.pViewportState = &vp;
    ci.pRasterizationState = &rs;
    ci.pMultisampleState = &ms;
    ci.pDepthStencilState = &ds;
    ci.pColorBlendState = &blend;
    ci.pDynamicState = &dynamic;
    ci.layout = layout;
    ci.renderPass = frag ? context.render_pass : VK_NULL_HANDLE;
    VkPipeline result{};
    check(vkCreateGraphicsPipelines(context.device, VK_NULL_HANDLE, 1, &ci, nullptr, &result),
          "graphics pipeline");
    return result;
}

void Renderer::upload(const Scene &s, float aspect) {
    Uniforms data{};
    data.viewProjection = perspective(radians(s.fov), aspect, .1f, 80) * lightView(s.eye, cameraForward(s));
    Vec3 axis = direction(s.sunAxis);
    data.model = translation(s.cubePosition) * rotation(s.cubeAngles * (pi / 180)) * scaling({2.1f, 2.1f, 2.1f});
    Vec3 target{0, 0, 0};
    data.lightVP = orthographic(-s.area, s.area, -s.area, s.area, .1f, 42) * lightView(target - axis * 18, axis);
    data.eye = pack(s.eye);
    data.ambient = pack(s.ambient);
    data.sunDirection = pack(axis, s.shadows ? 1.0f : 0.0f);
    data.sunColor = pack(s.sunColor * s.sunPower);
    data.albedo = pack(s.albedo, 1);
    data.specular = pack(s.specular, s.exponent);
    graphics::writeBuffer(uniforms, &data, sizeof(data));
    data.model = translation({0, -.10f, 0}) * scaling({10, .20f, 9});
    data.albedo = {.46f, .48f, .50f, 0}; // Solid floor, no logo.
    data.specular = {.10f, .10f, .10f, 30};
    graphics::writeBuffer(uniforms, &data, sizeof(data), stride);
}

void Renderer::drawObjects(VkCommandBuffer cmd) {
    for (uint32_t i = 0; i < 2; ++i) {
        uint32_t offset = i * stride;
        vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, layout, 0, 1, &set, 1, &offset);
        vkCmdDrawIndexed(cmd, 36, 1, 0, 0, 0);
    }
}

void Renderer::drawDepth(VkCommandBuffer cmd, const Scene &s) {
    constexpr auto sampled = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
    constexpr auto attachment = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    constexpr auto depthStages = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    transition(cmd, depth, VK_IMAGE_ASPECT_DEPTH_BIT, depthReady ? sampled : VK_IMAGE_LAYOUT_UNDEFINED,
               attachment,
               depthReady ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT : VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
               depthStages, depthReady ? VK_ACCESS_SHADER_READ_BIT : 0,
               VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT);
    VkRenderingAttachmentInfo at{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
    at.imageView = depth.view;
    at.imageLayout = attachment;
    at.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    at.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    at.clearValue.depthStencil = {1, 0};
    VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
    ri.renderArea.extent = {shadowSize, shadowSize};
    ri.layerCount = 1;
    ri.pDepthAttachment = &at;
    vkCmdBeginRendering(cmd, &ri);
    viewport(cmd, 0, shadowSize, shadowSize);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow);
    vkCmdSetDepthBias(cmd, s.bias, 0, s.slope);
    drawObjects(cmd);
    vkCmdEndRendering(cmd);
    transition(cmd, depth, VK_IMAGE_ASPECT_DEPTH_BIT, attachment, sampled, depthStages,
               VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
               VK_ACCESS_SHADER_READ_BIT);
}

void Renderer::render(const graphics::internal::FrameData &frame, const Scene &s) {
    auto cmd = frame.command_buffer;
    auto extent = context.swapchain_extent;
    uint32_t left =
        std::min(extent.width - 1, uint32_t(panelWidth() * ImGui::GetIO().DisplayFramebufferScale.x));
    upload(s, float(extent.width - left) / extent.height);
    check(vkResetCommandBuffer(cmd, 0), "reset frame");
    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    check(vkBeginCommandBuffer(cmd, &begin), "begin frame");
    VkDeviceSize zero = 0;
    vkCmdBindVertexBuffers(cmd, 0, 1, &vertices.buffer, &zero);
    vkCmdBindIndexBuffer(cmd, indices.buffer, 0, VK_INDEX_TYPE_UINT32);
    drawDepth(cmd, s);
    depthReady = true;

    VkClearValue clear[2]{};
    clear[0].color = {{.024f, .034f, .052f, 1}};
    clear[1].depthStencil = {1, 0};
    VkRenderPassBeginInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rp.renderPass = context.render_pass;
    rp.framebuffer = frame.framebuffer;
    rp.renderArea.extent = extent;
    rp.clearValueCount = 2;
    rp.pClearValues = clear;
    vkCmdBeginRenderPass(cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);
    viewport(cmd, left, extent.width - left, extent.height);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, surface);
    drawObjects(cmd);
    vkCmdEndRenderPass(cmd);
    check(vkEndCommandBuffer(cmd), "end frame");
}

Renderer::~Renderer() {
    vkDeviceWaitIdle(context.device);
    vkDestroyPipeline(context.device, shadow, nullptr);
    vkDestroySampler(context.device, depthSampler, nullptr);
    vkDestroySampler(context.device, surfaceSampler, nullptr);
    vkDestroyPipeline(context.device, surface, nullptr);
    vkDestroyPipelineLayout(context.device, layout, nullptr);
    vkDestroyDescriptorPool(context.device, pool, nullptr);
    vkDestroyDescriptorSetLayout(context.device, setLayout, nullptr);
}
} // namespace lab

namespace application {
namespace {
lab::Scene scene;
std::unique_ptr<lab::Renderer> renderer;
}
const char* title() { return lab::title(); }
void initialize(const std::filesystem::path& resourceDir, int preset) {
    scene.preset(preset);
    auto instance = std::make_unique<lab::Renderer>(resourceDir);
    instance->initialize();
    renderer = std::move(instance);
}
void update(float deltaTime) {
    scene.update(deltaTime);
    scene.panel();
}
void render(const graphics::internal::FrameData& frame) { renderer->render(frame, scene); }
void shutdown() { renderer.reset(); }
} // namespace application
