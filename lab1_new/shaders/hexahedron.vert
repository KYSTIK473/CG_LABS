#version 450

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_color;

layout(location = 0) out vec3 out_color;

layout(set = 0, binding = 0) uniform Uniforms {
	mat4 model;
	mat4 view;
	mat4 projection;
} u;

void main() {
	gl_Position = u.projection * u.view * u.model * vec4(in_position, 1.0);
	out_color = in_color;
}
