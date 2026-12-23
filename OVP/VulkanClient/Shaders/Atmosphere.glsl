// ==============================================================
// Atmosphere.glsl
// Single scattering of sunlight in a planet's atmosphere (Rayleigh, Mie, ozone absorption)
// Shared by the sky pass and the aerial perspective on terrain
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

const float ATMO_PI = 3.14159265358979;

struct Atmo {
	float R;      // planet radius [m]
	float H;      // height of the atmosphere's top above R [m]
	vec3  betaR;  // Rayleigh scattering at the surface [1/m]
	float hR;     // Rayleigh scale height [m]
	float betaM;  // Mie scattering at the surface [1/m]
	float hM;     // Mie scale height [m]
	float g;      // Mie asymmetry
	float ozone;  // strength of the ozone layer (1 = Earth)
};

// x = Rayleigh, y = Mie, z = ozone density relative to the surface value
vec3 AtmoDensity(Atmo a, float h)
{
	h = max(h, 0.0);
	return vec3(exp(-h / a.hR), exp(-h / a.hM), a.ozone * max(0.0, 1.0 - abs(h - 25000.0) / 15000.0));
}

vec3 AtmoExtinction(Atmo a, vec3 od)
{
	return a.betaR * od.x + vec3(a.betaM * 1.11 * od.y) + vec3(0.650e-6, 1.881e-6, 0.085e-6) * od.z;
}

// Optical depth from p (relative to the planet centre) to the sun. False if the planet is in the way.
bool AtmoSunDepth(Atmo a, vec3 p, vec3 sun, out vec3 od)
{
	od = vec3(0.0);
	float r2 = dot(p, p);
	float b = dot(p, sun);
	if (b < 0.0 && r2 - b * b < a.R * a.R)
		return false;
	float rs = a.R + a.H;
	float disc = b * b - r2 + rs * rs;
	if (disc <= 0.0)
		return true;
	float s = sqrt(disc);
	float t0 = max(0.0, -b - s);
	float t1 = -b + s;
	const int N = 4;
	float dt = (t1 - t0) / float(N);
	for (int i = 0; i < N; ++i) {
		vec3 q = p + sun * (t0 + (float(i) + 0.5) * dt);
		od += AtmoDensity(a, length(q) - a.R) * dt;
	}
	return true;
}

// Light scattered towards the eye along a ray, per unit of solar irradiance, and what is left
// of the light coming from behind. The eye is at up * (R + alt); the ray runs along d up to tMax.
void AtmoScatter(Atmo a, vec3 up, float alt, vec3 d, float tMax, vec3 sun, int n, out vec3 L, out vec3 T)
{
	L = vec3(0.0);
	T = vec3(1.0);

	float r = a.R + alt;
	float b = r * dot(up, d);
	float rs = a.R + a.H;
	// r^2 - rs^2 and r^2 - R^2, written so that a few metres of altitude are not lost in the squares
	float cA = (alt - a.H) * (r + rs);
	float discA = b * b - cA;
	if (discA <= 0.0)
		return;
	float sA = sqrt(discA);
	float t0 = max(0.0, -b - sA);
	float t1 = min(tMax, -b + sA);
	float cG = alt * (r + a.R);
	float discG = b * b - cG;
	if (b < 0.0 && cG > 0.0 && discG > 0.0)
		t1 = min(t1, -b - sqrt(discG));
	if (t1 <= t0)
		return;

	vec3 o = up * r;
	float mu = dot(d, sun);
	float pR = 3.0 / (16.0 * ATMO_PI) * (1.0 + mu * mu);
	float g2 = a.g * a.g;
	float pM = 3.0 / (8.0 * ATMO_PI) * ((1.0 - g2) * (1.0 + mu * mu)) /
		((2.0 + g2) * pow(max(1.0 + g2 - 2.0 * a.g * mu, 1e-4), 1.5));

	vec3 od = vec3(0.0);
	vec3 sumR = vec3(0.0);
	vec3 sumM = vec3(0.0);
	float len = t1 - t0;
	float prev = 0.0;
	for (int i = 0; i < n; ++i) {
		// Samples crowd towards the eye, where a step covers the most change on screen
		float f = float(i + 1) / float(n);
		float end = len * f * f;
		float dt = end - prev;
		vec3 p = o + d * (t0 + prev + 0.5 * dt);
		prev = end;

		vec3 dens = AtmoDensity(a, length(p) - a.R) * dt;
		vec3 odSun;
		if (AtmoSunDepth(a, p, sun, odSun)) {
			vec3 tr = exp(-AtmoExtinction(a, od + 0.5 * dens + odSun));
			sumR += tr * dens.x;
			sumM += tr * dens.y;
		}
		od += dens;
	}

	// Only light scattered once is followed. Light scattered again on its way adds to it in
	// proportion to how optically thick the air is, which is estimated here and not traced.
	vec3 multi = 1.0 + min(a.betaR * a.hR * 4.0, vec3(0.6));
	L = sumR * a.betaR * pR * multi + sumM * a.betaM * pM;
	T = exp(-AtmoExtinction(a, od));
}
