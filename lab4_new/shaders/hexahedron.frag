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
layout(location=0) in vec3 worldPosition;
layout(location=1) in vec3 worldNormal;
layout(location=0) out vec4 outColor;
layout(location=2) in vec2 texCoord;
layout(set=0, binding=1) uniform sampler2D logoMap;
layout(set=0, binding=2) uniform sampler2DShadow sunDepth;

float sunVisibility() {
    vec4 clip = u.lightVP * vec4(worldPosition, 1);
    vec3 coord = clip.xyz / clip.w;
    coord.xy = coord.xy * 0.5 + 0.5;
    if (any(lessThan(coord, vec3(0))) || any(greaterThan(coord, vec3(1)))) return 1.0;
    return texture(sunDepth, coord);
}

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
    vec3 base = u.albedo.rgb;
    if (u.albedo.w > 0.0) base *= texture(logoMap, texCoord).rgb;
    float visibility = u.sunDirection.w > 0.0 ? sunVisibility() : 1.0;
    vec3 direct = u.sunColor.rgb * (base * diffuse + u.specular.rgb * highlight);
    outColor = vec4(base * u.ambient.rgb + visibility * direct, 1);
}
