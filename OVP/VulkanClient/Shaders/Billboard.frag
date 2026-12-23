#version 450

// ==============================================================
// Billboard.frag
// Billboard quad fragment shader (used by VkVStar solar disc)
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

layout(set = 0, binding = 0) uniform sampler2D uTex;

layout(push_constant) uniform BillboardPushConstants {
	mat4 mWVP;
	vec4 vColor;
} pc;

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

// Display-referred colour to linear light (the scene target is linear)
vec3 ToLinear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }

void main()
{
	vec4 c = texture(uTex, vUV);
	outColor = vec4(ToLinear(c.rgb * pc.vColor.rgb), c.a * pc.vColor.a);
}
