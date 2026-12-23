#version 450

// ==============================================================
// Bloom.frag
// One step of the glare chain: average four bilinear taps around the pixel.
// Used both to shrink the scene level by level and to spread the levels back out.
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

layout(set = 0, binding = 0) uniform sampler2D uSrc;

layout(push_constant) uniform BloomPC {
	vec4 params; // xy = tap offset in uv, z = 1: weigh taps against single very bright pixels, w = gain
} pc;

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

void main()
{
	vec3 a = texture(uSrc, vUV + pc.params.xy * vec2(-1.0, -1.0)).rgb;
	vec3 b = texture(uSrc, vUV + pc.params.xy * vec2( 1.0, -1.0)).rgb;
	vec3 c = texture(uSrc, vUV + pc.params.xy * vec2(-1.0,  1.0)).rgb;
	vec3 d = texture(uSrc, vUV + pc.params.xy * vec2( 1.0,  1.0)).rgb;
	vec3 sum;
	if (pc.params.z > 0.5) {
		// A lone glint must not turn into a flickering blob
		const vec3 lum = vec3(0.2126, 0.7152, 0.0722);
		float wa = 1.0 / (1.0 + dot(a, lum)), wb = 1.0 / (1.0 + dot(b, lum));
		float wc = 1.0 / (1.0 + dot(c, lum)), wd = 1.0 / (1.0 + dot(d, lum));
		sum = (a * wa + b * wb + c * wc + d * wd) / (wa + wb + wc + wd);
	} else {
		sum = (a + b + c + d) * 0.25;
	}
	outColor = vec4(min(sum, vec3(6.0e4)) * pc.params.w, 1.0);
}
