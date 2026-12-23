// ==============================================================
// VkVBase.cpp
// Visual representation of a surface base (buildings, pads, runways)
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#define STRICT 1

#include "VkVBase.h"
#include "VkVPlanet.h"
#include "VkMesh.h"
#include "VkMeshRenderer.h"
#include "VkRayScene.h"
#include "VkPad.h"
#include "VkSurface.h"
#include "VkSwapchain.h"
#include "VulkanClient.h"
#include "VkLog.h"
#include <cmath>
#include <cstdio>

VkVBase::VkVBase(OBJHANDLE hBase, const VkScene *scene, VkVPlanet *planet)
	: VkVObject(hBase, scene), vP(planet)
{
	hPlanet = oapiGetBasePlanet(hBase);
	oapi::VulkanClient *client = scene ? scene->GetClient() : nullptr;
	if (!client)
		return;

	MESHHANDLE *meshBelow = nullptr, *meshAbove = nullptr;
	DWORD nBelow = 0, nAbove = 0;
	client->GetBaseStructures(hBase, &meshBelow, &nBelow, &meshAbove, &nAbove);

	auto add = [&](MESHHANDLE *list, DWORD n, bool above) {
		for (DWORD i = 0; i < n; ++i) {
			if (!list[i])
				continue;
			Structure s;
			s.mesh = std::make_unique<VkMesh>(client, list[i], false);
			s.aboveShadows = above;
			char mname[48]{};
			std::snprintf(mname, sizeof(mname), "%.30s:%s%u", name, above ? "as" : "bs", (unsigned)i);
			s.mesh->SetName(mname);
			meshes.push_back(std::move(s));
		}
	};
	add(meshBelow, nBelow, false);
	add(meshAbove, nAbove, true);

	sunLight = *scene->GetSunLight();
	VkLogInfo("Base visual '%s': %u structure meshes", name, (unsigned)meshes.size());
}

VkVBase::~VkVBase() = default;

bool VkVBase::Update(bool bMainScene)
{
	if (!active)
		return false;
	if (!VkVObject::Update(bMainScene))
		return false;

	sunLight = *scn->GetSunLight();
	envLight = scn->ComputeEnvLight(gpos);
	sunLight.Color.x *= envLight.sunT.x;
	sunLight.Color.y *= envLight.sunT.y;
	sunLight.Color.z *= envLight.sunT.z;

	return true;
}

void VkVBase::PrepareRender(VkCommandBuffer cmd, uint32_t frameIdx, bool internalPass)
{
	if (!active || internalPass || cmd == VK_NULL_HANDLE || !scn || !scn->GetClient())
		return;
	oapi::VulkanClient *client = scn->GetClient();

	VkRayScene *ray = scn->GetRayScene();
	for (Structure &s : meshes) {
		s.mesh->SyncDynamicBuffers(frameIdx);
		const DWORD nGrp = s.mesh->GetGroupCount();
		for (DWORD g = 0; g < nGrp; ++g) {
			const VkMesh::GroupRec *grp = s.mesh->GetGroupRec(g);
			if (!grp)
				continue;
			// Only upright structures cast shadows; the flat ones (pads, markings) lie on the ground
			// (a flat group can also sit among the upright ones: anything thinner than half a metre is ground)
			const bool flat = !grp->geom || (grp->geom->bbox.max.y - grp->geom->bbox.min.y) < 0.5f;
			if (ray && s.aboveShadows && !flat && !(grp->UsrFlag & 0x3u) && !s.mesh->IsGroupAdditive(g) && !s.mesh->IsGroupTranslucent(g))
				ray->AddInstance(grp->geom, s.mesh->GetGroupWorldMatrix(g, mWorld));
			if (grp->TexIdx == 0)
				continue;
			VkSurfNative *tex = s.mesh->GetTexture(grp->TexIdx);
			if (tex && client->IsValidSurface(tex) && tex->GetImageView() != VK_NULL_HANDLE)
				tex->TransitionToShaderRead(cmd);
		}
	}
}

bool VkVBase::Render(VkCommandBuffer cmd)
{
	if (!active || cmd == VK_NULL_HANDLE || meshes.empty())
		return false;
	DrawStructures(cmd, false);
	DrawStructures(cmd, true);
	return true;
}

void VkVBase::DrawStructures(VkCommandBuffer cmd, bool translucentStage)
{
	oapi::VulkanClient *client = scn->GetClient();
	VkMeshRenderer *renderer = scn->GetMeshRenderer();
	VkPadPipeline *padPipe = client ? client->GetPadPipeline() : nullptr;
	if (!client || !renderer || !renderer->IsInitialized() || !padPipe)
		return;

	const uint32_t frameIdx = client->GetSwapchain() ? client->GetSwapchain()->CurrentFrameIndex() : 0u;
	const oapi::FVECTOR4 fov = VkLinearFieldOfView(scn->GetProjectionMatrix());
	const oapi::FMATRIX4 mWV = VkMatMul(mWorld, *scn->GetViewMatrix());

	for (Structure &s : meshes) {
		VkMesh &mesh = *s.mesh;
		if (!VkIsAABBVisible(&mesh.GetBoundingBox(), &mWV, &fov))
			continue;

		const DWORD nGrp = mesh.GetGroupCount();
		for (DWORD g = 0; g < nGrp; ++g) {
			const VkMesh::GroupRec *pGrp = mesh.GetGroupRec(g);
			if (!pGrp || (pGrp->UsrFlag & 0x2u))
				continue;
			const VkMesh::GroupRec &grp = *pGrp;

			VkSurfNative *tex = mesh.GetTexture(grp.TexIdx);
			const bool bTextured = (tex != nullptr && client->IsValidSurface(tex) && tex->GetImageView() != VK_NULL_HANDLE);
			const VkImageView texView = bTextured ? tex->GetImageView() : padPipe->WhiteView();

			const bool bTranslucent = mesh.IsGroupTranslucent(g, bTextured ? tex : nullptr);
			if (bTranslucent != translucentStage)
				continue;

			VkMeshPass pass = VkMeshPass::Opaque;
			if (mesh.IsGroupAdditive(g))
				pass = VkMeshPass::Additive;
			else if (bTranslucent)
				pass = VkMeshPass::Translucent;

			VkMatExt mat{};
			mesh.GetGroupMaterial(g, mat);
			const float mtrlAlpha = (mesh.IsMatAlphaEnabled() || !bTextured) ? mat.Diffuse.w : 1.0f;

			VkMeshDrawUBO ubo{};
			ubo.mViewProj   = *scn->GetProjectionViewMatrix();
			ubo.mWorld      = mesh.GetGroupWorldMatrix(g, mWorld);
			ubo.sunDir      = oapi::FVECTOR4(sunLight.Dir.x, sunLight.Dir.y, sunLight.Dir.z, sunLight.Ambient);
			ubo.sunColor    = oapi::FVECTOR4(sunLight.Color.x, sunLight.Color.y, sunLight.Color.z, sunLight.Transmission);
			ubo.matDiffuse  = mat.Diffuse;
			ubo.matAmbient  = oapi::FVECTOR4(mat.Ambient.x, mat.Ambient.y, mat.Ambient.z, 1.0f);
			ubo.matSpecular = mat.Specular;
			ubo.matEmissive = oapi::FVECTOR4(mat.Emissive.x, mat.Emissive.y, mat.Emissive.z, 1.0f);
			ubo.flags       = oapi::FVECTOR4(
				mtrlAlpha,
				bTextured ? 1.0f : 0.0f,
				(grp.UsrFlag & 0x04u) ? 1.0f : 0.0f,
				(grp.UsrFlag & 0x10u) ? 1.0f : 0.0f);
			ubo.skyLight    = envLight.sky;
			ubo.groundLight = envLight.ground;
			ubo.upDir       = envLight.up;

			VkImageView normView = VK_NULL_HANDLE;
			if (bTextured) {
				if (VkSurfNative *nm = tex->GetMap(MAP_NORMAL); nm && nm->GetImageView() != VK_NULL_HANDLE)
					normView = nm->GetImageView();
			}
			renderer->DrawMeshGroup(cmd, frameIdx, pass, ubo, texView, true, mesh, g, normView);
		}
	}
}
