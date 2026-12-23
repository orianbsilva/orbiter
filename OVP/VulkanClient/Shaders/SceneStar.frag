#version 450

// ==============================================================
// SceneStar.frag
// Celestial sphere Hipparcos/Tycho star-dot fragment shader
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

layout(location = 0) in vec3 vColor;
layout(location = 0) out vec4 outColor;

// Display-referred colour to linear light (the scene target is linear)
vec3 ToLinear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }

void main()
{
	outColor = vec4(ToLinear(vColor), 1.0);
}
