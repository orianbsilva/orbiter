#version 450
#extension GL_GOOGLE_include_directive : require

// ==============================================================
// Sky.frag
// The sky as seen from inside or outside an atmosphere: sunlight scattered along each view ray
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#include "Atmosphere.glsl"

layout(push_constant) uniform SkyPC {
	vec4 vRight; // xyz = camera right * tan(half fov x), w = planet radius [m]
	vec4 vUp;    // xyz = camera up * tan(half fov y),    w = atmosphere height [m]
	vec4 vFwd;   // xyz = camera forward,                 w = Rayleigh scale height [m]
	vec4 camUp;  // xyz = unit vector planet centre -> camera, w = camera altitude [m]
	vec4 sunDir; // xyz = unit vector towards the sun,    w = solar irradiance
	vec4 betaR;  // xyz = Rayleigh scattering [1/m],      w = Mie scattering [1/m]
	vec4 misc;   // x = Mie scale height [m], y = Mie asymmetry, z = ozone strength
} pc;

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

void main()
{
	vec2 ndc = vUV * 2.0 - 1.0;
	vec3 d = normalize(pc.vFwd.xyz + ndc.x * pc.vRight.xyz + ndc.y * pc.vUp.xyz);

	Atmo a = Atmo(pc.vRight.w, pc.vUp.w, pc.betaR.xyz, pc.vFwd.w, pc.betaR.w, pc.misc.x, pc.misc.y, pc.misc.z);
	vec3 L, T;
	AtmoScatter(a, pc.camUp.xyz, pc.camUp.w, d, 1e12, pc.sunDir.xyz, 16, L, T);

	// Blended as L + background * alpha: what is behind (stars) is dimmed by the air in front of it
	outColor = vec4(L * pc.sunDir.w, dot(T, vec3(1.0 / 3.0)));
}
