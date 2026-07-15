#version 450

layout (set = 0, binding = 0) uniform UBOScene
{
	mat4 projection;
	mat4 view;
	vec4 lightPos;
	vec4 viewPos;
	ivec4 applyTonemap;  // [HM1] x=1 => in-shader ACES (base); x=0 => HDR for separate pass
} uboScene;

//UPDATE: Per-material glTF PBR texture set.
layout (set = 2, binding = 0) uniform sampler2D baseColorMap;
layout (set = 2, binding = 1) uniform sampler2D metallicRoughnessMap;
layout (set = 2, binding = 2) uniform sampler2D normalMap;
layout (set = 2, binding = 3) uniform sampler2D occlusionMap;
layout (set = 2, binding = 4) uniform sampler2D emissiveMap;

//UPDATE: Material factors and texture-presence flags are pushed per primitive.
layout(push_constant) uniform PushConsts {
	mat4 model;
	vec4 baseColorFactor;
	vec4 materialFactors;
	vec4 emissiveFactor;
	vec4 textureFlags;
} primitive;

layout (location = 0) in vec3 inWorldPos;
layout (location = 1) in vec3 inNormal;
layout (location = 2) in vec2 inUV;
layout (location = 3) in vec3 inColor;
layout (location = 4) in vec4 inTangent;

layout (location = 0) out vec4 outFragColor;

const float PI = 3.14159265359;

float D_GGX(float NoH, float roughness)
{
	float alpha = roughness * roughness;
	float alpha2 = alpha * alpha;
	float denom = NoH * NoH * (alpha2 - 1.0) + 1.0;
	return alpha2 / max(PI * denom * denom, 0.0001);
}

float G_SchlickGGX(float NoV, float roughness)
{
	float r = roughness + 1.0;
	float k = (r * r) / 8.0;
	return NoV / max(NoV * (1.0 - k) + k, 0.0001);
}

float G_Smith(float NoV, float NoL, float roughness)
{
	return G_SchlickGGX(NoV, roughness) * G_SchlickGGX(NoL, roughness);
}

vec3 F_Schlick(float cosTheta, vec3 F0)
{
	return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 getNormal()
{
	vec3 N = normalize(inNormal);
	//UPDATE: Fall back to interpolated vertex normal if the material has no normal texture.
	if (primitive.textureFlags.y < 0.5) {
		return N;
	}
	vec3 T = normalize(inTangent.xyz);
	vec3 B = normalize(cross(N, T) * inTangent.w);
	mat3 TBN = mat3(T, B, N);
	vec3 tangentNormal = texture(normalMap, inUV).xyz * 2.0 - 1.0;
	return normalize(TBN * tangentNormal);
}

vec3 tonemapACES(vec3 color)
{
	//UPDATE: ACES curve keeps the simple direct-lighting PBR result displayable.
	vec3 a = color * (color + 0.0245786) - 0.000090537;
	vec3 b = color * (0.983729 * color + 0.4329510) + 0.238081;
	return clamp(a / b, 0.0, 1.0);
}

void main()
{
	//UPDATE: Evaluate glTF metallic-roughness PBR with safe defaults for missing textures.
	vec4 baseColor = texture(baseColorMap, inUV) * primitive.baseColorFactor * vec4(inColor, 1.0);
	baseColor.rgb = pow(baseColor.rgb, vec3(2.2));

	vec4 mr = primitive.textureFlags.x > 0.5 ? texture(metallicRoughnessMap, inUV) : vec4(1.0);
	float metallic = clamp(mr.b * primitive.materialFactors.x, 0.0, 1.0);
	float roughness = clamp(mr.g * primitive.materialFactors.y, 0.04, 1.0);
	float ao = primitive.textureFlags.z > 0.5 ? texture(occlusionMap, inUV).r : 1.0;
	vec3 emissiveTex = primitive.textureFlags.w > 0.5 ? pow(texture(emissiveMap, inUV).rgb, vec3(2.2)) : vec3(1.0);
	vec3 emissive = emissiveTex * primitive.emissiveFactor.rgb;

	vec3 N = getNormal();
	vec3 V = normalize(uboScene.viewPos.xyz - inWorldPos);
	vec3 L = normalize(uboScene.lightPos.xyz - inWorldPos);
	vec3 H = normalize(V + L);
	float distance = length(uboScene.lightPos.xyz - inWorldPos);
	float attenuation = 1.0 / max(distance * distance, 0.01);
	vec3 radiance = vec3(120.0) * attenuation;

	float NoV = clamp(dot(N, V), 0.0, 1.0);
	float NoL = clamp(dot(N, L), 0.0, 1.0);
	float NoH = clamp(dot(N, H), 0.0, 1.0);
	float HoV = clamp(dot(H, V), 0.0, 1.0);

	vec3 F0 = mix(vec3(0.04), baseColor.rgb, metallic);
	vec3 F = F_Schlick(HoV, F0);
	float D = D_GGX(NoH, roughness);
	float G = G_Smith(NoV, NoL, roughness);
	vec3 specular = (D * G * F) / max(4.0 * NoV * NoL, 0.0001);
	vec3 diffuse = (1.0 - F) * (1.0 - metallic) * baseColor.rgb / PI;

	vec3 color = (diffuse + specular) * radiance * NoL;
	color += baseColor.rgb * 0.04 * ao + emissive;
	// [HM1] In-shader tonemap only when base mode is active. When a separate
	// post-process pass is used, this shader outputs HDR (linear) for the pass.
	if (uboScene.applyTonemap.x == 1) {
		color = tonemapACES(color);
		color = pow(color, vec3(1.0 / 2.2));
	}

	outFragColor = vec4(color, baseColor.a);
}
