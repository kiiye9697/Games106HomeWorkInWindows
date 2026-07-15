#version 450

// [HM1] Post-process ACES tone mapping (advanced requirement: separate pass).
// Samples the HDR offscreen color attachment and writes LDR to swapchain.

layout (binding = 0) uniform sampler2D samplerHDR;

layout (location = 0) in  vec2 inUV;
layout (location = 0) out vec4 outFragColor;

// Narkowicz 2015 ACES filmic approximation (matches the in-shader version so
// the two modes produce identical results, isolating the pass structure).
vec3 tonemapACES(vec3 c)
{
	vec3 a = c * (c + 0.0245786) - 0.000090537;
	vec3 b = c * (0.983729 * c + 0.4329510) + 0.238081;
	return a / b;
}

void main()
{
	vec3 hdr = texture(samplerHDR, inUV).rgb;
	vec3 mapped = tonemapACES(hdr);
	mapped = clamp(mapped, 0.0, 1.0);
	// gamma
	mapped = pow(mapped, vec3(1.0 / 2.2));
	outFragColor = vec4(mapped, 1.0);
}
