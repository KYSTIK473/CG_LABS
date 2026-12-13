#version 450
layout(std140, set=0, binding=0) uniform Params {
    mat4 viewProjection;
    mat4 model;
    vec4 eye;
    vec4 ambient;
    vec4 sunDirection;
    vec4 sunColor;
    vec4 albedo;
    vec4 specular;
} u;
layout(location=0) in vec3 worldPosition;
layout(location=1) in vec3 worldNormal;
layout(location=0) out vec4 outColor;

layout(location=2) in vec2 texCoord;
layout(set=0, binding=1) uniform sampler2D logoMap;

void main() {
    vec3 n = normalize(worldNormal);
    vec3 l = -u.sunDirection.xyz;
    vec3 v = normalize(u.eye.xyz - worldPosition);
    float diffuse = max(dot(n, l), 0.0);
    float highlight = 0.0;
    if (diffuse > 0.0) {
        vec3 halfVector = normalize(l + v);
        highlight = pow(max(dot(n, halfVector), 0.0), u.specular.w);
    }
    vec3 base = texture(logoMap, texCoord).rgb * u.albedo.rgb;
    vec3 direct = u.sunColor.rgb * (base * diffuse + u.specular.rgb * highlight);
    outColor = vec4(base * u.ambient.rgb + direct, 1);
}
