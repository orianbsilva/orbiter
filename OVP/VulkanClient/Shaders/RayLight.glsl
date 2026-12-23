// ==============================================================
// RayLight.glsl
// Visibility of the sun and of the sky from a point, traced against the scene's geometry
// Include after declaring the acceleration structure as uRayScene. Without RAY_SHADOWS
// both functions report nothing in the way.
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#ifdef RAY_SHADOWS

float RayNoise(vec2 p)
{
	return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}

bool RayBlocked(vec3 org, vec3 dir, float tMax)
{
	rayQueryEXT rq;
	rayQueryInitializeEXT(rq, uRayScene,
		gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT, 0xFF, org, 0.0, dir, tMax);
	while (rayQueryProceedEXT(rq)) {}
	return rayQueryGetIntersectionTypeEXT(rq, true) != gl_RayQueryCommittedIntersectionNoneEXT;
}

void RayBasis(vec3 n, out vec3 t, out vec3 b)
{
	t = normalize(cross(n, abs(n.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
	b = cross(n, t);
}

// Fraction of the sun's disc seen from the point: 1 in full light, 0 in full shadow.
// posW is relative to the camera, which is also the frame the scene's instances are in.
float SunVisibility(vec3 posW, vec3 nrmW, vec3 toSun)
{
	const int N = 4;
	const float sunRadius = 0.00465; // angular radius of the sun seen from 1 au [rad]
	float eps = max(0.02, length(posW) * 3e-4);
	vec3 org = posW + nrmW * eps + toSun * eps;
	vec3 t, b;
	RayBasis(toSun, t, b);
	float rot = RayNoise(gl_FragCoord.xy) * 6.2831853;
	float vis = 0.0;
	for (int i = 0; i < N; ++i) {
		float r = sunRadius * sqrt((float(i) + 0.5) / float(N));
		float phi = rot + float(i) * 2.3999632;
		vec3 dir = normalize(toSun + (t * cos(phi) + b * sin(phi)) * r);
		vis += RayBlocked(org, dir, 2.0e5) ? 0.0 : 1.0;
	}
	return vis / float(N);
}

// Fraction of the hemisphere above the surface that nearby geometry leaves open,
// weighted by how much light each direction would deliver
float SkyVisibility(vec3 posW, vec3 nrmW)
{
	const int N = 6;
	float d = length(posW);
	if (d > 400.0)
		return 1.0;
	float eps = max(0.02, d * 3e-4);
	vec3 org = posW + nrmW * eps;
	vec3 t, b;
	RayBasis(nrmW, t, b);
	float rot = RayNoise(gl_FragCoord.yx + 17.0) * 6.2831853;
	float vis = 0.0;
	for (int i = 0; i < N; ++i) {
		float u = (float(i) + 0.5) / float(N);
		float sinT = sqrt(u), cosT = sqrt(1.0 - u);
		float phi = rot + float(i) * 2.3999632;
		vec3 dir = nrmW * cosT + (t * cos(phi) + b * sin(phi)) * sinT;
		vis += RayBlocked(org, dir, 30.0) ? 0.0 : 1.0;
	}
	return mix(vis / float(N), 1.0, smoothstep(250.0, 400.0, d));
}

#else

float SunVisibility(vec3 posW, vec3 nrmW, vec3 toSun) { return 1.0; }
float SkyVisibility(vec3 posW, vec3 nrmW) { return 1.0; }

#endif
