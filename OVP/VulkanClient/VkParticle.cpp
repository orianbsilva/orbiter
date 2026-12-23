// ==============================================================
// VkParticle.cpp
// Particle streams: engine exhaust smoke, contrails, reentry trails
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#define STRICT 1

#include "VkParticle.h"
#include "VkMeshRenderer.h"
#include "VkScene.h"
#include "VkSurface.h"
#include "VkSwapchain.h"
#include "VulkanClient.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {
PARTICLESTREAMSPEC DefaultParticleStreamSpec = {
	0,                            // flags
	8.0,                          // creation size
	0.5,                          // creation rate
	100,                          // emission velocity
	0.3,                          // velocity randomisation
	8.0,                          // lifetime
	0.5,                          // growth rate
	3.0,                          // atmospheric slowdown
	PARTICLESTREAMSPEC::DIFFUSE,  // render lighting method
	PARTICLESTREAMSPEC::LVL_SQRT, // mapping from level to alpha
	0, 1,                         // lmin and lmax levels for mapping
	PARTICLESTREAMSPEC::ATM_PLOG, // mapping from atmosphere to alpha
	1e-4, 1                       // amin and amax densities for mapping
};

// Eight ways of cutting one of the four sub-images out of the particle texture
const float kTu[8 * 4] = { 0.0f,0.5f,0.5f,0.0f, 0.5f,1.0f,1.0f,0.5f, 0.0f,0.5f,0.5f,0.0f, 0.5f,1.0f,1.0f,0.5f,
                           0.5f,0.5f,0.0f,0.0f, 1.0f,1.0f,0.5f,0.5f, 0.5f,0.5f,0.0f,0.0f, 1.0f,1.0f,0.5f,0.5f };
const float kTv[8 * 4] = { 0.0f,0.0f,0.5f,0.5f, 0.0f,0.0f,0.5f,0.5f, 0.5f,0.5f,1.0f,1.0f, 0.5f,0.5f,1.0f,1.0f,
                           0.0f,0.5f,0.5f,0.0f, 0.0f,0.5f,0.5f,0.0f, 0.5f,1.0f,1.0f,0.5f, 0.5f,1.0f,1.0f,0.5f };

inline double Rand01() { return double(std::rand()) / double(RAND_MAX); }
inline VECTOR3 RandVec(double scale)
{
	return _V((Rand01() - 0.5) * scale, (Rand01() - 0.5) * scale, (Rand01() - 0.5) * scale);
}
} // namespace

VkSurfNative *VkParticleStream::defTex = nullptr;

void VkParticleStream::GlobalInit(oapi::VulkanClient *client)
{
	if (!defTex && client)
		defTex = reinterpret_cast<VkSurfNative *>(client->clbkLoadTexture("Contrail1.dds", 0));
}

void VkParticleStream::GlobalExit(oapi::VulkanClient *client)
{
	if (defTex && client)
		client->clbkReleaseTexture(reinterpret_cast<SURFHANDLE>(defTex));
	defTex = nullptr;
}

VkParticleStream::VkParticleStream(oapi::VulkanClient *client, PARTICLESTREAMSPEC *pss)
	: oapi::ParticleStream(client, pss), vkc(client)
{
	SetSpecs(pss ? pss : &DefaultParticleStreamSpec);
	t0 = oapiGetSimTime();
}

VkParticleStream::~VkParticleStream() = default;

void VkParticleStream::SetSpecs(PARTICLESTREAMSPEC *pss)
{
	expRate  = RAND_MAX / pss->lifetime;
	ipht2    = 0.5 / pss->lifetime;
	size0    = pss->srcsize;
	speed    = pss->v0;
	vrand    = pss->srcspread;
	growth   = pss->growthrate;
	slowdown = pss->atmslowdown;
	pdensity = pss->srcrate;
	diffuse  = (pss->ltype == PARTICLESTREAMSPEC::DIFFUSE);
	lmap     = pss->levelmap;
	lmin     = pss->lmin, lmax = pss->lmax;
	amap     = pss->atmsmap;
	amin     = pss->amin;
	switch (amap) {
	case PARTICLESTREAMSPEC::ATM_PLIN: afac = 1.0 / (pss->amax - amin); break;
	case PARTICLESTREAMSPEC::ATM_PLOG: afac = 1.0 / std::log(pss->amax / amin); break;
	default: break;
	}
	tex = pss->tex ? reinterpret_cast<VkSurfNative *>(pss->tex) : nullptr;
}

double VkParticleStream::Level2Alpha(double lvl) const
{
	switch (lmap) {
	case PARTICLESTREAMSPEC::LVL_FLAT:  return lmin;
	case PARTICLESTREAMSPEC::LVL_LIN:   return lvl;
	case PARTICLESTREAMSPEC::LVL_SQRT:  return std::sqrt(lvl);
	case PARTICLESTREAMSPEC::LVL_PLIN:  return std::max(0.0, std::min(1.0, (lvl - lmin) / (lmax - lmin)));
	case PARTICLESTREAMSPEC::LVL_PSQRT: return (lvl <= lmin ? 0.0 : lvl >= lmax ? 1.0 : std::sqrt((lvl - lmin) / (lmax - lmin)));
	}
	return 0.0;
}

double VkParticleStream::Atm2Alpha(double prm) const
{
	switch (amap) {
	case PARTICLESTREAMSPEC::ATM_FLAT: return amin;
	case PARTICLESTREAMSPEC::ATM_PLIN: return std::max(0.0, std::min(1.0, (prm - amin) * afac));
	case PARTICLESTREAMSPEC::ATM_PLOG: return (prm > 0.0) ? std::max(0.0, std::min(1.0, std::log(prm / amin) * afac)) : 0.0;
	}
	return 0.0;
}

VkParticleStream::Particle &VkParticleStream::CreateParticle(const VECTOR3 &pos, const VECTOR3 &vel, double size, double alpha)
{
	if (particles.size() >= kMaxParticles)
		particles.pop_front();
	Particle p;
	p.pos = pos;
	p.vel = vel;
	p.size = size;
	p.alpha0 = alpha;
	p.t0 = oapiGetSimTime();
	p.texidx = (std::rand() & 7) * 4;
	particles.push_back(p);
	return particles.back();
}

void VkParticleStream::Update()
{
	const double dt = oapiGetSimStep();
	// A time jump (scenario editor, time acceleration glitch) leaves nothing meaningful behind
	if (dt < 0.0 || dt > 60.0) {
		particles.clear();
		t0 = oapiGetSimTime();
		return;
	}
	const double pKill = dt * expRate;
	size_t keep = 0;
	for (size_t i = 0; i < particles.size(); ++i) {
		if (pKill > std::rand())
			continue;
		Particle p = particles[i];
		p.pos += p.vel * dt;
		particles[keep++] = p;
	}
	particles.resize(keep);
}

void VkParticleStream::PrepareRender(VkCommandBuffer cmd)
{
	if (particles.empty() || cmd == VK_NULL_HANDLE || !vkc)
		return;
	VkSurfNative *t = tex ? tex : defTex;
	if (t && vkc->IsValidSurface(t) && t->GetImageView() != VK_NULL_HANDLE)
		t->TransitionToShaderRead(cmd);
}

void VkParticleStream::Render(VkCommandBuffer cmd, uint32_t frameIdx, const VkScene &scene)
{
	if (particles.empty() || !vkc)
		return;
	VkMeshRenderer *renderer = scene.GetMeshRenderer();
	VkSurfNative *t = tex ? tex : defTex;
	if (!renderer || !t || !vkc->IsValidSurface(t) || t->GetImageView() == VK_NULL_HANDLE)
		return;

	const VECTOR3 cam = scene.GetCameraGPos();
	const double simt = oapiGetSimTime();

	// Smoke only shows the light that falls on it: direct sun plus sky and ground light.
	// Flames and plasma emit their own.
	oapi::FVECTOR4 col = EmissiveColour();
	if (diffuse) {
		const VECTOR3 &ref = particles.back().pos;
		const VkSun *sun = scene.GetSunLight();
		const VkEnvLight env = scene.ComputeEnvLight(ref);
		float direct = 1.0f;
		if (env.up.w > 0.5f) {
			const float cosZ = -(env.up.x * sun->Dir.x + env.up.y * sun->Dir.y + env.up.z * sun->Dir.z);
			direct = std::clamp((cosZ + 0.05f) / 0.15f, 0.0f, 1.0f);
		}
		const float albedo = 0.85f;
		col.x = std::min(1.0f, albedo * (0.72f * direct * sun->Color.x + (env.sky.x + 0.5f * env.ground.x) * sun->Color.x));
		col.y = std::min(1.0f, albedo * (0.72f * direct * sun->Color.y + (env.sky.y + 0.5f * env.ground.y) * sun->Color.y));
		col.z = std::min(1.0f, albedo * (0.72f * direct * sun->Color.z + (env.sky.z + 0.5f * env.ground.z) * sun->Color.z));
	}

	vtxScratch.resize(particles.size() * 4);
	VkFxVertex *v = vtxScratch.data();
	for (const Particle &p : particles) {
		const VECTOR3 c = p.pos - cam;
		// Two axes perpendicular to the line of sight span the quad
		double ux, uy, uz, vx, vy, vz;
		if (c.y != 0.0 || c.z != 0.0) {
			ux = 0.0; uy = c.z; uz = -c.y;
			double len = p.size / std::sqrt(uy * uy + uz * uz);
			uy *= len; uz *= len;
			vx = c.y * c.y + c.z * c.z; vy = -c.x * c.y; vz = -c.x * c.z;
			len = p.size / std::sqrt(vx * vx + vy * vy + vz * vz);
			vx *= len; vy *= len; vz *= len;
		} else {
			ux = 0.0; uy = p.size; uz = 0.0;
			vx = 0.0; vy = 0.0; vz = p.size;
		}
		const float a = float(std::max(0.0, std::min(1.0, p.alpha0 * (1.0 - (simt - p.t0) * ipht2))));
		const double sx[4] = { -ux - vx, -ux + vx, ux + vx, ux - vx };
		const double sy[4] = { -uy - vy, -uy + vy, uy + vy, uy - vy };
		const double sz[4] = { -uz - vz, -uz + vz, uz + vz, uz - vz };
		for (int j = 0; j < 4; ++j, ++v) {
			v->x = float(c.x + sx[j]); v->y = float(c.y + sy[j]); v->z = float(c.z + sz[j]);
			v->u = kTu[p.texidx + j]; v->v = kTv[p.texidx + j];
			v->r = col.x; v->g = col.y; v->b = col.z; v->a = a;
		}
	}
	renderer->DrawQuads(cmd, frameIdx, !diffuse, t->GetImageView(), *scene.GetProjectionViewMatrix(),
		vtxScratch.data(), uint32_t(particles.size()));
}

// ==============================================================
// Engine exhaust
// ==============================================================
VkExhaustStream::VkExhaustStream(oapi::VulkanClient *client, OBJHANDLE hVessel, const double *srclevel,
	const VECTOR3 *thref, const VECTOR3 *thdir, PARTICLESTREAMSPEC *pss)
	: VkParticleStream(client, pss)
{
	Attach(hVessel, thref, thdir, srclevel);
}

VkExhaustStream::VkExhaustStream(oapi::VulkanClient *client, OBJHANDLE hVessel, const double *srclevel,
	const VECTOR3 &ref, const VECTOR3 &dir, PARTICLESTREAMSPEC *pss)
	: VkParticleStream(client, pss)
{
	Attach(hVessel, ref, dir, srclevel);
}

void VkExhaustStream::Update()
{
	VkParticleStream::Update();

	const double simt = oapiGetSimTime();
	const double dt = oapiGetSimStep();
	VESSEL *vessel = (hRef ? oapiGetVesselInterface(hRef) : nullptr);

	if (!particles.empty()) {
		if (vessel) hPlanet = vessel->GetSurfaceRef();
		if (hPlanet) {
			VECTOR3 pp;
			oapiGetGlobalPos(hPlanet, &pp);
			const double rad = oapiGetSize(hPlanet);
			VECTOR3 dv = pp - particles.back().pos; // gravity
			const double d = length(dv);
			dv *= GGRAV * oapiGetMass(hPlanet) / (d * d * d) * dt;

			ATMPARAM prm;
			oapiGetPlanetAtmParams(hPlanet, d, &prm);
			double slow = 1.0;
			if (prm.rho) {
				const double pref = std::sqrt(prm.rho) / 1.1371;
				slow = std::exp(-slowdown * pref * dt);
				dv *= std::exp(-prm.rho * 2.0); // buoyancy cancels gravity in dense air
			}

			double lng, lat, r1, r2;
			oapiGlobalToEqu(hPlanet, particles.front().pos, &lng, &lat, &r1);
			const VECTOR3 av1 = oapiGetWindVector(hPlanet, lng, lat, r1 - rad, 3);
			oapiGlobalToEqu(hPlanet, particles.back().pos, &lng, &lat, &r2);
			const VECTOR3 av2 = oapiGetWindVector(hPlanet, lng, lat, r2 - rad, 3);
			const VECTOR3 dav = (av2 - av1) / double(particles.size());

			double r = rad;
			if (vessel) r += vessel->GetSurfaceElevation();

			int i = 0;
			for (Particle &p : particles) {
				p.vel += dv;
				const VECTOR3 av = dav * double(i++) + av1; // air velocity
				const VECTOR3 vv = p.vel - av;
				p.vel = vv * slow + av;
				p.size += growth * dt;

				// Spread out along the ground instead of sinking into it
				VECTOR3 s = p.pos - pp;
				const double slen = length(s);
				if (slen < r) {
					p.pos += s * (r / slen - 1.0);
					const double vlen = length(vv);
					const double dvScale = vlen * 0.2;
					const VECTOR3 dvr = RandVec(dvScale) + vv;
					s /= slen;
					VECTOR3 vv2 = dvr - s * dotp(s, dvr);
					const double v2len = length(vv2);
					if (v2len > 0.0) vv2 *= 0.5 * vlen / v2len;
					vv2 += s * (Rand01() * dvScale);
					p.vel = vv2 + av;
					p.pos += (vv2 - vv) * dt * Rand01();
				}
			}
		}
	}

	double alpha0;
	if (level && *level > 0 && vessel &&
	    (alpha0 = Level2Alpha(*level) * Atm2Alpha(vessel->GetAtmDensity())) > 0.01)
	{
		if (simt > t0 + interval) {
			VECTOR3 vp, vv;
			MATRIX3 vR;
			vessel->GetRotationMatrix(vR);
			vessel->GetGlobalPos(vp);
			vessel->GetGlobalVel(vv);
			const VECTOR3 vr = mul(vR, *dir) * (-speed);
			int guard = 0;
			while (simt > t0 + interval && ++guard < 2000) {
				const double pdt = simt - t0 - interval;
				const VECTOR3 dvr = RandVec(speed * vrand);
				Particle &p = CreateParticle(mul(vR, *pos) + vp + (vr + dvr) * pdt, vv + vr + dvr, size0, alpha0);
				p.size += growth * pdt;
				t0 += interval;
				if (speed > 10.0)
					interval = std::max(0.015, size0 / (pdensity * (0.1 * vessel->GetAirspeed() + size0)));
				else
					interval = 1.0 / pdensity;
				interval *= Rand01() + 0.5;
			}
			if (simt > t0 + interval)
				t0 = simt;
		}
	} else {
		t0 = simt;
	}
}

// ==============================================================
// Reentry trail
// ==============================================================
VkReentryStream::VkReentryStream(oapi::VulkanClient *client, OBJHANDLE hVessel, PARTICLESTREAMSPEC *pss)
	: VkParticleStream(client, pss)
{
	Attach(hVessel, _V(0, 0, 0), _V(0, 0, 0), &llevel);
}

void VkReentryStream::Update()
{
	VkParticleStream::Update();

	VESSEL *vessel = (hRef ? oapiGetVesselInterface(hRef) : nullptr);
	const double simt = oapiGetSimTime();
	const double simdt = oapiGetSimStep();
	const double friction = vessel
		? 0.5 * std::pow(vessel->GetAtmDensity(), 0.6) * std::pow(vessel->GetAirspeed(), 3)
		: 0.0;

	if (!particles.empty()) {
		if (vessel) hPlanet = vessel->GetSurfaceRef();
		if (hPlanet) {
			const double rad = oapiGetSize(hPlanet);
			double lng, lat, r1, r2;
			oapiGlobalToEqu(hPlanet, particles.front().pos, &lng, &lat, &r1);
			const VECTOR3 av1 = oapiGetWindVector(hPlanet, lng, lat, r1 - rad, 3);
			oapiGlobalToEqu(hPlanet, particles.back().pos, &lng, &lat, &r2);
			const VECTOR3 av2 = oapiGetWindVector(hPlanet, lng, lat, r2 - rad, 3);
			const VECTOR3 dav = (av2 - av1) / double(particles.size());
			const double slow = std::exp(-slowdown * simdt);
			int i = 0;
			for (Particle &p : particles) {
				const VECTOR3 av = dav * double(i++) + av1;
				p.vel = (p.vel - av) * slow + av;
				p.size += growth * simdt;
			}
		}
	}

	double alpha0;
	if (vessel && friction > 0 && (alpha0 = Atm2Alpha(friction)) > 0.01) {
		if (simt > t0 + interval) {
			VECTOR3 vp, vv, av;
			vessel->GetGlobalPos(vp);
			vessel->GetGlobalVel(vv);
			if (hPlanet) {
				double lng, lat, r;
				oapiGlobalToEqu(hPlanet, vp, &lng, &lat, &r);
				av = oapiGetWindVector(hPlanet, lng, lat, r - oapiGetSize(hPlanet), 3);
			} else {
				av = vv;
			}
			int guard = 0;
			while (simt > t0 + interval && ++guard < 2000) {
				const double dt = simt - t0 - interval;
				const double ebt = std::exp(-slowdown * dt);
				const VECTOR3 dv = RandVec(vessel->GetAirspeed() * vrand);
				const VECTOR3 dx = (vv - av) * (1.0 - ebt) / slowdown + av * dt;
				CreateParticle(vp + dx - vv * dt, (vv + dv - av) * ebt + av, size0, alpha0);
				t0 += interval;
				interval = std::max(0.015, size0 / (pdensity * (0.1 * vessel->GetAirspeed() + size0)));
				interval *= Rand01() + 0.5;
			}
			if (simt > t0 + interval)
				t0 = simt;
		}
	} else {
		t0 = simt;
	}
}
