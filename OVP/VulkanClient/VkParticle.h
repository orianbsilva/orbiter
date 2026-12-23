// ==============================================================
// VkParticle.h
// Particle streams: engine exhaust smoke, contrails, reentry trails
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#ifndef __VKCLIENT_VKPARTICLE_H
#define __VKCLIENT_VKPARTICLE_H

#include "VkAPI.h"
#include "OrbiterAPI.h"
#include "GraphicsAPI.h"
#include <deque>
#include <vector>

namespace oapi { class VulkanClient; }
class VkScene;
class VkSurfNative;
struct VkFxVertex;

/**
 * \brief A stream of camera-facing textured particles. The simulation of the particles
 * (emission, drag, wind, bouncing off the ground) follows the D3D9 client so that
 * vessel-defined streams look the way their authors tuned them.
 */
class VkParticleStream : public oapi::ParticleStream {
public:
	VkParticleStream(oapi::VulkanClient *client, PARTICLESTREAMSPEC *pss = nullptr);
	virtual ~VkParticleStream();

	static void GlobalInit(oapi::VulkanClient *client);
	static void GlobalExit(oapi::VulkanClient *client);

	/// The source is gone and the last particle has faded: the stream can be deleted.
	bool Expired() const { return !level && particles.empty(); }
	bool IsActive() const { return !particles.empty(); }

	virtual void Update();
	/// Texture layout transitions; outside a render pass.
	void PrepareRender(VkCommandBuffer cmd);
	void Render(VkCommandBuffer cmd, uint32_t frameIdx, const VkScene &scene);

protected:
	struct Particle {
		VECTOR3 pos, vel;
		double size;
		double alpha0;
		double t0;
		int texidx;
	};

	Particle &CreateParticle(const VECTOR3 &pos, const VECTOR3 &vel, double size, double alpha);
	void SetSpecs(PARTICLESTREAMSPEC *pss);
	double Level2Alpha(double lvl) const;
	double Atm2Alpha(double prm) const;
	virtual oapi::FVECTOR4 EmissiveColour() const { return oapi::FVECTOR4(1.0f, 1.0f, 1.0f, 1.0f); }

	static constexpr size_t kMaxParticles = 3000;

	oapi::VulkanClient *vkc = nullptr;
	std::deque<Particle> particles; ///< oldest first
	std::vector<VkFxVertex> vtxScratch;

	double interval = 0.1;
	double expRate = 0.0;
	double pdensity = 0.0;
	double speed = 0.0;
	double vrand = 0.0;
	double growth = 0.0;
	double slowdown = 0.0;
	double size0 = 0.0;
	double t0 = 0.0;
	double ipht2 = 0.0;
	bool diffuse = true;
	PARTICLESTREAMSPEC::LEVELMAP lmap = PARTICLESTREAMSPEC::LVL_LIN;
	double lmin = 0.0, lmax = 1.0;
	PARTICLESTREAMSPEC::ATMSMAP amap = PARTICLESTREAMSPEC::ATM_FLAT;
	double amin = 0.0, afac = 1.0;
	VkSurfNative *tex = nullptr;

	static VkSurfNative *defTex;
};

class VkExhaustStream : public VkParticleStream {
public:
	VkExhaustStream(oapi::VulkanClient *client, OBJHANDLE hVessel, const double *srclevel,
		const VECTOR3 *thref, const VECTOR3 *thdir, PARTICLESTREAMSPEC *pss = nullptr);
	VkExhaustStream(oapi::VulkanClient *client, OBJHANDLE hVessel, const double *srclevel,
		const VECTOR3 &ref, const VECTOR3 &dir, PARTICLESTREAMSPEC *pss = nullptr);
	void Update() override;

private:
	OBJHANDLE hPlanet = nullptr;
};

class VkReentryStream : public VkParticleStream {
public:
	VkReentryStream(oapi::VulkanClient *client, OBJHANDLE hVessel, PARTICLESTREAMSPEC *pss = nullptr);
	void Update() override;

protected:
	oapi::FVECTOR4 EmissiveColour() const override { return oapi::FVECTOR4(1.0f, 0.7f, 0.5f, 1.0f); }

private:
	OBJHANDLE hPlanet = nullptr;
	double llevel = 1.0;
};

#endif // !__VKCLIENT_VKPARTICLE_H
