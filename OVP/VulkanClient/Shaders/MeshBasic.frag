#version 460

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

// 1 when nothing stands between the point and the sun, 0 otherwise.
// posW is relative to the camera, which is also the frame the scene's instances are in.
float SunVisibility(vec3 posW, vec3 nrmW, vec3 toSun)
{
	float eps = max(0.02, length(posW) * 3e-4);
	vec3 org = posW + nrmW * eps + toSun * eps;
	rayQueryEXT rq;
	rayQueryInitializeEXT(rq, uRayScene,
		gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 0xFF, org, 0.0, toSun, 2.0e5);
	while (rayQueryProceedEXT(rq)) {}
	return (rayQueryGetIntersectionTypeEXT(rq, true) == gl_RayQueryCommittedIntersectionNoneEXT) ? 1.0 : 0.0;
}
#else
float SunVisibility(vec3 posW, vec3 nrmW, vec3 toSun) { return 1.0; }
#endif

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
		vec3 nrmW = SafeNormalize(vNormalW, vec3(0.0, 1.0, 0.0));
		vec3 sDir = SafeNormalize(ubo.sunDir.xyz, vec3(0.0, 0.0, 1.0));
		vec3 cSun = ToLinear(ubo.sunColor.rgb);
		float dLN = clamp(-dot(sDir, nrmW), 0.0, 1.0);
		if (dLN > 0.0)
			dLN *= SunVisibility(-vToCamW, nrmW, -sDir);

		if (ubo.flags.w > 0.5)
			cDiff.rgb = vec3(1.0);

		// Environment light: sky above, sunlit ground below, blended by the normal's elevation
		vec3 env = vec3(0.0);
		if (ubo.upDir.w > 0.5) {
			float hemi = 0.5 + 0.5 * dot(nrmW, ubo.upDir.xyz);
			// Indirect light is sunlight too: it carries the colour of the sun and vanishes with it
			env = mix(ubo.groundLight.rgb, ubo.skyLight.rgb, hemi) * cSun;
		}

		// No clamp: the scene target holds light, the tone curve deals with the range
		cDiff.rgb *= mDiffuse * (dLN * cSun + env) + mEmissive;

		vec3 camD = SafeNormalize(vToCamW, vec3(0.0, 0.0, -1.0));
		vec3 hlfW = SafeNormalize(camD - sDir, nrmW);
		float fSun = 0.0;
		if (dLN > 0.0 && ubo.matSpecular.a >= 0.1)
			fSun = pow(clamp(dot(hlfW, nrmW), 0.0, 1.0), max(ubo.matSpecular.a, 1.0));

		cDiff.rgb += ToLinear(ubo.matSpecular.rgb) * (fSun * cSun);
	}

	cDiff.rgb *= ubo.sunColor.w;
	cDiff.a *= ubo.flags.x;
	outColor = cDiff;
}
