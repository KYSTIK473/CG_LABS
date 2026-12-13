#version 450
layout(std140, set=0, binding=0) uniform Params {
    mat4 viewProjection;
    mat4 model;
    mat4 lightVP;
    vec4 eye;
    vec4 ambient;
    vec4 sunDirection;
    vec4 sunColor;
    vec4 albedo;
    vec4 specular;
} u;
layout(location=0) in vec3 position;
void main() { gl_Position = u.lightVP * u.model * vec4(position, 1); }
