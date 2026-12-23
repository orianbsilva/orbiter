#version 460
#extension GL_GOOGLE_include_directive : require

// ==============================================================
// MeshBasic.frag
// Basic Blinn-Phong lit/textured mesh fragment shader for Phase 2
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

layout(set = 0, binding = 0) uniform MeshDrawUBO {
	mat4 mViewProj;
	mat4 mWorld;
	vec4 sunDir;      // xyz = sun->scene normalized direction, w = sun.Ambient
	vec4 sunColor;    // rgb = scaled sun color, w = sun.Transmission
	vec4 matDiffuse;  // rgba
	vec4 matAmbient;  // rgba
	vec4 matSpecular; // rgb, a = specular power
	vec4 matEmissive; // rgba
	vec4 flags;       // x = mtrlAlpha, y = textured (1/0), z = fullyLit (1/0), w = noColor (1/0)
	vec4 skyLight;    // rgb = light arriving from the sky hemisphere
	vec4 groundLight; // rgb = sun light bounced off the ground below
	vec4 upDir;       // xyz = local vertical (away from the nearest body), w = 1 if valid
} ubo;

layout(set = 1, binding = 0) uniform sampler2D uTex;

layout(location = 0) in vec3 vToCamW;
layout(location = 1) in vec3 vNormalW;
layout(location = 2) in vec2 vUV;

layout(location = 0) out vec4 outColor;

// Display-referred colour to linear light (the scene target is linear)
vec3 ToLinear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }

#ifdef RAY_SHADOWS
#extension GL_EXT_ray_query : require
layout(set = 2, binding = 0) uniform accelerationStructureEXT uRayScene;

#endif

#include "RayLight.glsl"

layout(set = 3, binding = 0) uniform sampler2D uNorm;

// Tilt the surface normal by a tangent-space normal map. The tangent frame comes from how
// position and texture coordinate change across the pixel, so the mesh needs no tangents.
vec3 ApplyNormalMap(vec3 N, vec3 posW, vec2 uv)
{
	vec3 tn = texture(uNorm, uv).xyz * 2.0 - 1.0;
	vec3 dp1 = dFdx(posW), dp2 = dFdy(posW);
	vec2 duv1 = dFdx(uv), duv2 = dFdy(uv);
	vec3 dp2perp = cross(dp2, N), dp1perp = cross(N, dp1);
	vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
	vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
	float m = max(dot(T, T), dot(B, B));
	if (m < 1e-20)
		return N;
	float inv = inversesqrt(m);
	return normalize(T * (inv * tn.x) + B * (inv * tn.y) + N * tn.z);
}

vec3 SafeNormalize(vec3 v, vec3 fallback)
{
	float len2 = dot(v, v);
	return (len2 > 1e-12) ? (v * inversesqrt(len2)) : fallback;
}

void main()
{
	vec4 cDiff = (ubo.flags.y > 0.5) ? texture(uTex, vUV) : vec4(1.0);
	cDiff.rgb = ToLinear(cDiff.rgb);
	vec3 mDiffuse = ToLinear(ubo.matDiffuse.rgb);
	vec3 mEmissive = ToLinear(ubo.matEmissive.rgb);

	if (ubo.flags.z > 0.5) {
		if (ubo.flags.w > 0.5)
			cDiff.rgb = vec3(1.0);
		cDiff.rgb *= ToLinear(clamp(ubo.matDiffuse.rgb + ubo.matEmissive.rgb, 0.0, 1.0));
	} else {
		vec3 nrmG = SafeNormalize(vNormalW, vec3(0.0, 1.0, 0.0)); // the mesh's own normal: rays start along it
		vec3 nrmW = nrmG;
		if (ubo.groundLight.w > 0.5 && ubo.flags.y > 0.5)
			nrmW = ApplyNormalMap(nrmG, -vToCamW, vUV);
		vec3 sDir = SafeNormalize(ubo.sunDir.xyz, vec3(0.0, 0.0, 1.0));
		vec3 cSun = ToLinear(ubo.sunColor.rgb);
		float dLN = clamp(-dot(sDir, nrmW), 0.0, 1.0);
		float dLNgeo = dLN; // the angle alone; dLN below also carries the shadow
		float sunVis = (dLN > 0.0) ? SunVisibility(-vToCamW, nrmG, -sDir) : 0.0;
		dLN *= sunVis;

		if (ubo.flags.w > 0.5)
			cDiff.rgb = vec3(1.0);

		vec3 camD = SafeNormalize(vToCamW, vec3(0.0, 0.0, -1.0));
		float dNV = clamp(dot(nrmW, camD), 1e-3, 1.0);

		// Environment light: sky above, sunlit ground below, blended by the normal's elevation.
		// It is sunlight that took a detour, and nearby geometry can stand in its way too.
		vec3 env = vec3(0.0);
		vec3 envRefl = vec3(0.0);
		if (ubo.upDir.w > 0.5) {
			float open = SkyVisibility(-vToCamW, nrmG);
			float hemi = 0.5 + 0.5 * dot(nrmW, ubo.upDir.xyz);
			env = mix(ubo.groundLight.rgb, ubo.skyLight.rgb, hemi) * open;
			float hemiR = smoothstep(-0.15, 0.25, dot(reflect(-camD, nrmW), ubo.upDir.xyz));
			envRefl = mix(ubo.groundLight.rgb, ubo.skyLight.rgb, hemiR) * open;
		}

		// No clamp: the scene target holds light, the tone curve deals with the range
		cDiff.rgb *= mDiffuse * (dLN * cSun + env) + mEmissive;

		// Surface reflection. The legacy material gives a specular colour and exponent:
		// the exponent sets the roughness of a microfacet surface, the colour how much it
		// reflects head-on beyond what any paint or plastic does (4%).
		if (ubo.matSpecular.a >= 0.1) {
			float alpha = clamp(sqrt(2.0 / (ubo.matSpecular.a + 2.0)), 0.03, 1.0);
			vec3 f0 = vec3(0.04) + 0.3 * ToLinear(ubo.matSpecular.rgb);
			vec3 fresnelV = f0 + (1.0 - f0) * pow(1.0 - dNV, 5.0);
			float gloss = (1.0 - alpha) * (1.0 - alpha);
			vec3 spec = envRefl * fresnelV * gloss;

			if (dLN > 0.0) {
				vec3 hlfW = SafeNormalize(camD - sDir, nrmW);
				float dNH = clamp(dot(nrmW, hlfW), 0.0, 1.0);
				float dVH = clamp(dot(camD, hlfW), 0.0, 1.0);
				float a2 = alpha * alpha;
				float den = dNH * dNH * (a2 - 1.0) + 1.0;
				float D = a2 / (3.14159265 * den * den);
				float k = alpha * 0.5;
				float G = (dLNgeo / (dLNgeo * (1.0 - k) + k)) * (dNV / (dNV * (1.0 - k) + k));
				vec3 F = f0 + (1.0 - f0) * pow(1.0 - dVH, 5.0);
				// Sun irradiance is pi in units where a white matte surface reflects 1
				spec += cSun * (D * G / (4.0 * dNV)) * F * (3.14159265 * sunVis);
			}
			cDiff.rgb += spec;
		}
	}

	cDiff.rgb *= ubo.sunColor.w;
	cDiff.a *= ubo.flags.x;
	outColor = cDiff;
}
