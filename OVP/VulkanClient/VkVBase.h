// ==============================================================
// VkVBase.h
// Visual representation of a surface base (buildings, pads, runways)
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#ifndef __VKCLIENT_VKVBASE_H
#define __VKCLIENT_VKVBASE_H

#include "VkVObject.h"
#include "VkScene.h"
#include <memory>
#include <vector>

class VkVPlanet;

/**
 * \brief Renders the structure meshes Orbiter generates for a surface base.
 *
 * The visual is owned by the planet the base sits on, which creates it when the
 * base comes into visual range and draws it right after its own surface.
 */
class VkVBase : public VkVObject {
public:
	VkVBase(OBJHANDLE hBase, const VkScene *scene, VkVPlanet *planet);
	~VkVBase() override;

	bool Update(bool bMainScene) override;
	void PrepareRender(VkCommandBuffer cmd, uint32_t frameIdx, bool internalPass) override;
	bool Render(VkCommandBuffer cmd) override;

	DWORD GetMeshCount() override { return (DWORD)meshes.size(); }

private:
	struct Structure {
		std::unique_ptr<VkMesh> mesh;
		bool aboveShadows = false; ///< Orbiter's "after shadows" list (tall structures)
	};

	void DrawStructures(VkCommandBuffer cmd, bool translucentStage);

	VkVPlanet *vP = nullptr;
	std::vector<Structure> meshes;
	VkSun sunLight{};
	VkEnvLight envLight{};
};

#endif // !__VKCLIENT_VKVBASE_H
