#version 450

// ==============================================================
// SceneLine.frag
// 3D celestial line / grid / constellation fragment shader
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

layout(push_constant) uniform SceneLinePushConstants {
	mat4 mWVP;
	vec4 vColor;
	vec4 vParams;
} pc;

layout(location = 0) out vec4 outColor;

// Display-referred colour to linear light (the scene target is linear)
vec3 ToLinear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }

void main()
{
	outColor = vec4(ToLinear(pc.vColor.rgb), pc.vColor.a);
}
