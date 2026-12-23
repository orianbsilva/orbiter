#version 450

// ==============================================================
// Tonemap.frag
// Maps the linear HDR scene to display values: exposure, filmic curve, sRGB encoding
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

layout(set = 0, binding = 0) uniform sampler2D uScene;
layout(set = 0, binding = 1) uniform sampler2D uBloom;

layout(push_constant) uniform TonemapPC {
	vec4 params; // x = exposure, y = share of the light that the lens spreads as glare, z = number of glare levels summed
} pc;

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

// Fit of the ACES reference rendering transform (K. Narkowicz)
vec3 Filmic(vec3 x)
{
	return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

vec3 LinearToSrgb(vec3 c)
{
	return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

void main()
{
	vec3 c = max(texture(uScene, vUV).rgb, vec3(0.0));
	// Glare: a lens scatters a small part of all light across the picture
	c = mix(c, max(texture(uBloom, vUV).rgb, vec3(0.0)) / pc.params.z, pc.params.y) * pc.params.x;
	// A little noise below one display step hides banding in smooth gradients such as the sky
	float n = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
	outColor = vec4(LinearToSrgb(Filmic(c)) + n / 255.0, 1.0);
}
