// Copyright (c) Martin Schweiger
// Licensed under the MIT License

// ==============================================================
// VkSky.h
// Sky pass: sunlight scattered by the atmosphere of the body the camera is at
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// ==============================================================

#ifndef __VKSKY_H
#define __VKSKY_H

#include "VkAPI.h"
#include "VkMath.h"
#include <vulkan/vulkan.h>

class VkContext;
class VkSwapchain;

/// Push constants of Sky.frag
struct VkSkyPC {
	oapi::FVECTOR4 vRight; ///< xyz = camera right * tan(half fov x), w = planet radius [m]
	oapi::FVECTOR4 vUp;    ///< xyz = camera up * tan(half fov y), w = atmosphere height [m]
	oapi::FVECTOR4 vFwd;   ///< xyz = camera forward, w = Rayleigh scale height [m]
	oapi::FVECTOR4 camUp;  ///< xyz = unit vector planet centre -> camera, w = camera altitude [m]
	oapi::FVECTOR4 sunDir; ///< xyz = unit vector towards the sun, w = solar irradiance
	oapi::FVECTOR4 betaR;  ///< xyz = Rayleigh scattering [1/m], w = Mie scattering [1/m]
	oapi::FVECTOR4 misc;   ///< x = Mie scale height [m], y = Mie asymmetry, z = ozone strength
};
static_assert(sizeof(VkSkyPC) == 112, "VkSkyPC must match Sky.frag");

class VkSky {
public:
	~VkSky() { Destroy(); }
	bool Init(VkContext &ctx, VkSwapchain &swap);
	void Destroy();
	/// Draw over the whole view. Call inside the scene pass, after the stars and before any body.
	void Render(VkCommandBuffer cmd, const VkSkyPC &pc);

private:
	VkContext *ctx = nullptr;
	VkPipelineLayout layout = VK_NULL_HANDLE;
	VkPipeline pipe = VK_NULL_HANDLE;
};

#endif // !__VKSKY_H
