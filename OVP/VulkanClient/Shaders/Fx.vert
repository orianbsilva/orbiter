#version 450

// ==============================================================
// Fx.vert
// Coloured, textured quads for effects (engine flames, particles)
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

layout(push_constant) uniform BillboardPushConstants {
	mat4 mWVP;
	vec4 vColor;
} pc;

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec2 inUV;
layout(location = 2) in vec4 inColor;

layout(location = 0) out vec2 vUV;
layout(location = 1) out vec4 vColor;

void main()
{
	gl_Position = pc.mWVP * vec4(inPos, 1.0);
	vUV = inUV;
	vColor = inColor * pc.vColor;
}
