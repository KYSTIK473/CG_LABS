#version 450

layout(location = 0) in vec3 in_color;   // цвет из вершинного шейдера
layout(location = 0) out vec4 out_color;

void main() {
	out_color = vec4(in_color, 1.0);
}
