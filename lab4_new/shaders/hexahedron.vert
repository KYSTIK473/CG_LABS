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
layout(location=1) in vec3 normal;
layout(location=0) out vec3 worldPosition;
layout(location=1) out vec3 worldNormal;
layout(location=2) in vec2 uv;
layout(location=2) out vec2 texCoord;
void main() {
    vec4 p = u.model * vec4(position, 1);
    worldPosition = p.xyz;
    worldNormal = transpose(inverse(mat3(u.model))) * normal;
    texCoord = uv;
    gl_Position = u.viewProjection * p;
}
