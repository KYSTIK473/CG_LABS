#include "application.hpp"

#include <fstream>
#include <iostream>
#include <vector>

#include <imgui.h>
#include <cstddef>
#include <cstring>

#include "linalg.hpp"

namespace application {

namespace {

VkShaderModule loadShader(const char* path) {
	// открываем бинарно, сразу в конце файла
	std::ifstream file(path, std::ios::binary | std::ios::ate);
	if (!file) {
		std::cerr << "Failed to open shader " << path << '\n';
		return VK_NULL_HANDLE;
	}

	// позиция в конце = размер файла
	size_t size = size_t(file.tellg());

	// spir-v из 32-битных слов, читаем в uint32_t
	std::vector<uint32_t> code(size / sizeof(uint32_t));
	file.seekg(0);
	file.read(reinterpret_cast<char*>(code.data()), size);

	// создаём модуль шейдера
	VkShaderModuleCreateInfo info{
		.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
		.codeSize = size,
		.pCode = code.data(),
	};

	VkShaderModule module = VK_NULL_HANDLE;
	if (vkCreateShaderModule(graphics::internal::context.device, &info, nullptr, &module) != VK_SUCCESS) {
		std::cerr << "Failed to create shader module from " << path << '\n';
		return VK_NULL_HANDLE;
	}

	return module;
}

struct Vertex {
	float position[3];
	float color[3];
};

// вершины куба
const Vertex vertices[8] = {
	{{-0.5f, -0.5f, -0.5f}, {0.0f, 0.0f, 0.0f}}, // 0
	{{ 0.5f, -0.5f, -0.5f}, {1.0f, 0.0f, 0.0f}}, // 1
	{{-0.5f,  0.5f, -0.5f}, {0.0f, 1.0f, 0.0f}}, // 2
	{{ 0.5f,  0.5f, -0.5f}, {1.0f, 1.0f, 0.0f}}, // 3
	{{-0.5f, -0.5f,  0.5f}, {0.0f, 0.0f, 1.0f}}, // 4
	{{ 0.5f, -0.5f,  0.5f}, {1.0f, 0.0f, 1.0f}}, // 5
	{{-0.5f,  0.5f,  0.5f}, {0.0f, 1.0f, 1.0f}}, // 6
	{{ 0.5f,  0.5f,  0.5f}, {1.0f, 1.0f, 1.0f}}, // 7
};

// файл индексов
const uint32_t indices[36] = {
	4, 5, 7,  4, 7, 6, // +z перед
	1, 0, 2,  1, 2, 3, // -z зад
	5, 1, 3,  5, 3, 7, // +x право
	0, 4, 6,  0, 6, 2, // -x лево
	6, 7, 3,  6, 3, 2, // +y верх
	0, 1, 5,  0, 5, 4, // -y низ
};

struct Buffer {
	VkBuffer buffer = VK_NULL_HANDLE;
	VmaAllocation allocation = VK_NULL_HANDLE;
	void* mapped = nullptr; // указатель для записи с cpu
};

Buffer vertex_buffer;
Buffer index_buffer;

// буфер в памяти, видимой cpu и gpu
bool createBuffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage, Buffer& out) {
	auto& context = graphics::internal::context;

	VkBufferCreateInfo buffer_info{
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
		.size = size,
		.usage = usage,
		.sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};

	VmaAllocationCreateInfo alloc_info{
		.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT |
		         VMA_ALLOCATION_CREATE_MAPPED_BIT,
		.usage = VMA_MEMORY_USAGE_AUTO,
	};

	VmaAllocationInfo result{};
	if (vmaCreateBuffer(context.allocator, &buffer_info, &alloc_info,
	                    &out.buffer, &out.allocation, &result) != VK_SUCCESS) {
		std::cerr << "Failed to create buffer\n";
		return false;
	}

	out.mapped = result.pMappedData;

	// data может быть nullptr, тогда буфер пустой
	if (data != nullptr) {
		std::memcpy(out.mapped, data, size);
		vmaFlushAllocation(context.allocator, out.allocation, 0, size);
	}
	return true;
}

bool createGeometry() {
	return createBuffer(vertices, sizeof(vertices), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vertex_buffer) &&
	       createBuffer(indices, sizeof(indices), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, index_buffer);
}

// как uniform-блок в вершинном шейдере
struct Uniforms {
	linalg::Mat4 model;
	linalg::Mat4 view;
	linalg::Mat4 projection;
};

Buffer uniform_buffer;
VkDescriptorSetLayout descriptor_set_layout = VK_NULL_HANDLE;
VkDescriptorPool descriptor_pool = VK_NULL_HANDLE;
VkDescriptorSet descriptor_set = VK_NULL_HANDLE;

// параметры сцены из интерфейса
bool use_perspective = true;
float fov = 60.0f;            // угол обзора, градусы
float ortho_height = 3.0f;    // высота видимой области

linalg::Vec3 position = { 0.0f, 0.0f, 0.0f };
linalg::Vec3 rotation = { 0.0f, 0.0f, 0.0f }; // градусы вокруг x, y, z
linalg::Vec3 scale = { 1.0f, 1.0f, 1.0f };

bool auto_rotate = true;
double last_time = -1.0;

bool createDescriptors() {
	auto& context = graphics::internal::context;

	// сам буфер, заполняется в render()
	if (!createBuffer(nullptr, sizeof(Uniforms), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, uniform_buffer)) {
		return false;
	}

	// форма: binding 0 = uniform-буфер для вершинного шейдера
	VkDescriptorSetLayoutBinding binding{
		.binding = 0,
		.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
		.descriptorCount = 1,
		.stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
	};
	VkDescriptorSetLayoutCreateInfo layout_info{
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
		.bindingCount = 1,
		.pBindings = &binding,
	};
	if (vkCreateDescriptorSetLayout(context.device, &layout_info, nullptr, &descriptor_set_layout) != VK_SUCCESS) {
		std::cerr << "Failed to create descriptor set layout\n";
		return false;
	}

	// пул на 1 набор
	VkDescriptorPoolSize pool_size{
		.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
		.descriptorCount = 1,
	};
	VkDescriptorPoolCreateInfo pool_info{
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
		.maxSets = 1,
		.poolSizeCount = 1,
		.pPoolSizes = &pool_size,
	};
	if (vkCreateDescriptorPool(context.device, &pool_info, nullptr, &descriptor_pool) != VK_SUCCESS) {
		std::cerr << "Failed to create descriptor pool\n";
		return false;
	}

	// выделяем набор по форме
	VkDescriptorSetAllocateInfo alloc_info{
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
		.descriptorPool = descriptor_pool,
		.descriptorSetCount = 1,
		.pSetLayouts = &descriptor_set_layout,
	};
	if (vkAllocateDescriptorSets(context.device, &alloc_info, &descriptor_set) != VK_SUCCESS) {
		std::cerr << "Failed to allocate descriptor set\n";
		return false;
	}

	// связываем набор с буфером
	VkDescriptorBufferInfo buffer_info{
		.buffer = uniform_buffer.buffer,
		.offset = 0,
		.range = sizeof(Uniforms),
	};
	VkWriteDescriptorSet write{
		.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
		.dstSet = descriptor_set,
		.dstBinding = 0,
		.descriptorCount = 1,
		.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
		.pBufferInfo = &buffer_info,
	};
	vkUpdateDescriptorSets(context.device, 1, &write, 0, nullptr);

	return true;
}

VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
VkPipeline pipeline = VK_NULL_HANDLE;

bool createPipeline() {
	auto& context = graphics::internal::context;

	// какие ресурсы видят шейдеры (set 0)
	VkPipelineLayoutCreateInfo layout_info{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
		.setLayoutCount = 1,
		.pSetLayouts = &descriptor_set_layout,
	};
	if (vkCreatePipelineLayout(context.device, &layout_info, nullptr, &pipeline_layout) != VK_SUCCESS) {
		std::cerr << "Failed to create pipeline layout\n";
		return false;
	}

	// шейдеры
	VkShaderModule vs = loadShader("shaders/hexahedron.vert.spv");
	VkShaderModule fs = loadShader("shaders/hexahedron.frag.spv");
	if (vs == VK_NULL_HANDLE || fs == VK_NULL_HANDLE) {
		return false;
	}

	VkPipelineShaderStageCreateInfo stages[2] = {
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.stage = VK_SHADER_STAGE_VERTEX_BIT,
			.module = vs,
			.pName = "main",
		},
		{
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.stage = VK_SHADER_STAGE_FRAGMENT_BIT,
			.module = fs,
			.pName = "main",
		},
	};

	// формат вершин
	// один буфер, шаг sizeof(Vertex)
	VkVertexInputBindingDescription binding{
		.binding = 0,
		.stride = sizeof(Vertex),
		.inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
	};

	// location 0 = позиция, 1 = цвет
	VkVertexInputAttributeDescription attributes[2] = {
		{ .location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT,
		  .offset = offsetof(Vertex, position) },
		{ .location = 1, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT,
		  .offset = offsetof(Vertex, color) },
	};

	VkPipelineVertexInputStateCreateInfo input_state{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
		.vertexBindingDescriptionCount = 1,
		.pVertexBindingDescriptions = &binding,
		.vertexAttributeDescriptionCount = 2,
		.pVertexAttributeDescriptions = attributes,
	};

	// каждые 3 вершины = треугольник
	VkPipelineInputAssemblyStateCreateInfo assembly_state{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
		.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
	};

	// по одной области, размеры в render()
	VkPipelineViewportStateCreateInfo viewport_state{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
		.viewportCount = 1,
		.scissorCount = 1,
	};

	// растеризатор
	VkPipelineRasterizationStateCreateInfo raster_state{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
		.polygonMode = VK_POLYGON_MODE_FILL,
		.cullMode = VK_CULL_MODE_BACK_BIT, // задние грани не рисуем
		.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
		.lineWidth = 1.0f,
	};

	// без сглаживания
	VkPipelineMultisampleStateCreateInfo sample_state{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
		.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
	};

	// тест глубины
	VkPipelineDepthStencilStateCreateInfo depth_state{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
		.depthTestEnable = VK_TRUE,
		.depthWriteEnable = VK_TRUE,
		.depthCompareOp = VK_COMPARE_OP_LESS,
	};

	// без прозрачности
	VkPipelineColorBlendAttachmentState blend_attachment{
		.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
		                  VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
	};
	VkPipelineColorBlendStateCreateInfo blend_state{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
		.attachmentCount = 1,
		.pAttachments = &blend_attachment,
	};

	// viewport и scissor задаём в render()
	VkDynamicState dynamic_states[] = {
		VK_DYNAMIC_STATE_VIEWPORT,
		VK_DYNAMIC_STATE_SCISSOR,
	};
	VkPipelineDynamicStateCreateInfo dynamic_state{
		.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
		.dynamicStateCount = 2,
		.pDynamicStates = dynamic_states,
	};

	// собираем конвейер
	VkGraphicsPipelineCreateInfo pipeline_info{
		.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
		.stageCount = 2,
		.pStages = stages,
		.pVertexInputState = &input_state,
		.pInputAssemblyState = &assembly_state,
		.pViewportState = &viewport_state,
		.pRasterizationState = &raster_state,
		.pMultisampleState = &sample_state,
		.pDepthStencilState = &depth_state,
		.pColorBlendState = &blend_state,
		.pDynamicState = &dynamic_state,
		.layout = pipeline_layout,
		.renderPass = context.render_pass,
	};

	VkResult result = vkCreateGraphicsPipelines(context.device, VK_NULL_HANDLE, 1,
	                                            &pipeline_info, nullptr, &pipeline);

	// модули уже вшиты в конвейер
	vkDestroyShaderModule(context.device, vs, nullptr);
	vkDestroyShaderModule(context.device, fs, nullptr);

	if (result != VK_SUCCESS) {
		std::cerr << "Failed to create graphics pipeline\n";
		return false;
	}
	return true;
}

} // namespace

bool initialize() {
	return createGeometry() && createDescriptors() && createPipeline();
}

void shutdown() {
	auto& context = graphics::internal::context;
	vkQueueWaitIdle(context.graphics_queue);

	vkDestroyPipeline(context.device, pipeline, nullptr);
	vkDestroyPipelineLayout(context.device, pipeline_layout, nullptr);

	vmaDestroyBuffer(context.allocator, index_buffer.buffer, index_buffer.allocation);
	vmaDestroyBuffer(context.allocator, vertex_buffer.buffer, vertex_buffer.allocation);

	vkDestroyDescriptorPool(context.device, descriptor_pool, nullptr);
	vkDestroyDescriptorSetLayout(context.device, descriptor_set_layout, nullptr);
	vmaDestroyBuffer(context.allocator, uniform_buffer.buffer, uniform_buffer.allocation);
}

void update(double time) {
	// время с прошлого кадра
	float dt = last_time < 0.0 ? 0.0f : float(time - last_time);
	last_time = time;

	if (auto_rotate) {
		rotation.y += 45.0f * dt;            // 45 градусов в секунду
		if (rotation.y > 180.0f) rotation.y -= 360.0f;
	}

	ImGui::Begin("Hexahedron");

	ImGui::TextUnformatted("Projection:");
	ImGui::SameLine();
	if (ImGui::RadioButton("Perspective", use_perspective)) use_perspective = true;
	ImGui::SameLine();
	if (ImGui::RadioButton("Orthographic", !use_perspective)) use_perspective = false;

	if (use_perspective) {
		ImGui::SliderFloat("Field of view", &fov, 20.0f, 120.0f, "%.0f deg");
	} else {
		ImGui::SliderFloat("Visible height", &ortho_height, 1.0f, 10.0f, "%.1f");
	}

	ImGui::SeparatorText("Transform");
	ImGui::DragFloat3("Position", &position.x, 0.01f, -5.0f, 5.0f, "%.2f");
	ImGui::SliderFloat3("Rotation", &rotation.x, -180.0f, 180.0f, "%.0f deg");
	ImGui::DragFloat3("Scale", &scale.x, 0.01f, 0.1f, 5.0f, "%.2f");

	ImGui::Checkbox("Auto rotate", &auto_rotate);
	ImGui::SameLine();
	if (ImGui::Button("Reset")) {
		position = { 0.0f, 0.0f, 0.0f };
		rotation = { 0.0f, 0.0f, 0.0f };
		scale = { 1.0f, 1.0f, 1.0f };
	}

	ImGui::End();
}

void render(const graphics::internal::FrameData& fd) {
	auto& context = graphics::internal::context;
	VkCommandBuffer cmd = fd.command_buffer;

	// матрицы на кадр
	float aspect = float(context.swapchain_extent.width) / float(context.swapchain_extent.height);

	// модель: масштаб, поворот, сдвиг
	linalg::Mat4 model =
		linalg::translation(position) *
		linalg::rotationZ(linalg::radians(rotation.z)) *
		linalg::rotationY(linalg::radians(rotation.y)) *
		linalg::rotationX(linalg::radians(rotation.x)) *
		linalg::scaling(scale);

	// проекция из интерфейса
	linalg::Mat4 projection;
	if (use_perspective) {
		projection = linalg::perspective(linalg::radians(fov), aspect, 0.1f, 100.0f);
	} else {
		float h = ortho_height / 2.0f;
		float w = h * aspect;
		projection = linalg::orthographic(-w, w, -h, h, 0.1f, 100.0f);
	}

	Uniforms uniforms{
		.model = model,
		.view = linalg::lookAt({ 2.0f, 1.5f, 3.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }),
		.projection = projection,
	};

	std::memcpy(uniform_buffer.mapped, &uniforms, sizeof(uniforms));
	vmaFlushAllocation(context.allocator, uniform_buffer.allocation, 0, sizeof(uniforms));

	vkResetCommandBuffer(cmd, 0);

	VkCommandBufferBeginInfo begin_info{
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
	};
	vkBeginCommandBuffer(cmd, &begin_info);

	// очистка: [0] цвет, [1] глубина
	VkClearValue clear_values[2]{};
	clear_values[0].color = {{0.1f, 0.1f, 0.15f, 1.0f}}; // rgba
	clear_values[1].depthStencil = {1.0f, 0};

	VkRenderPassBeginInfo pass_info{
		.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
		.renderPass = context.render_pass,
		.framebuffer = fd.framebuffer,
		.renderArea = {.extent = context.swapchain_extent},
		.clearValueCount = 2,
		.pClearValues = clear_values,
	};
	vkCmdBeginRenderPass(cmd, &pass_info, VK_SUBPASS_CONTENTS_INLINE);

	// рисуем во всё окно
	VkViewport viewport{
		.x = 0.0f,
		.y = 0.0f,
		.width = float(context.swapchain_extent.width),
		.height = float(context.swapchain_extent.height),
		.minDepth = 0.0f,
		.maxDepth = 1.0f,
	};
	VkRect2D scissor{ .extent = context.swapchain_extent };

	vkCmdSetViewport(cmd, 0, 1, &viewport);
	vkCmdSetScissor(cmd, 0, 1, &scissor);

	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout,
	                        0, 1, &descriptor_set, 0, nullptr);
	VkDeviceSize offset = 0;
	vkCmdBindVertexBuffers(cmd, 0, 1, &vertex_buffer.buffer, &offset);
	vkCmdBindIndexBuffer(cmd, index_buffer.buffer, 0, VK_INDEX_TYPE_UINT32);
	vkCmdDrawIndexed(cmd, 36, 1, 0, 0, 0); // 36 индексов = 12 треугольников

	vkCmdEndRenderPass(cmd);
	vkEndCommandBuffer(cmd);
}

} // namespace application