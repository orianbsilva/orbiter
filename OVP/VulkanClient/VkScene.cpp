// ==============================================================
// VkScene.cpp
// 3D scene coordinator, camera stack and visual management
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#include "VkScene.h"
#include "VkCelSphere.h"
#include "VkMeshRenderer.h"
#include "VkRayScene.h"
#include "VkSky.h"
#include "VkParticle.h"
#include "VkContext.h"
#include "VkPlanetRenderer.h"
#include "VkVPlanet.h"
#include "VkVVessel.h"
#include "VulkanClient.h"
#include "VkSwapchain.h"
#include "VkLog.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

VkScene::VkScene(oapi::VulkanClient *client, DWORD w, DWORD h)
	: gc(client)
	, viewW(w)
	, viewH(h)
{
	Camera.mView.Ident();
	Camera.mProj.Ident();
	Camera.mProjView.Ident();
	Camera.mProjViewInf.Ident();
	Camera.viewportW = w;
	Camera.viewportH = h;
	SetCameraAperture(0.5f, (h > 0) ? float(w) / float(h) : 1.0f);
	SetCameraFrustumLimits(1.0, 1e6);
}

VkScene::~VkScene()
{
	planetList.clear();
	DeleteAllVisuals();
	planetRenderer.reset();
	meshRenderer.reset();
	rayScene.reset();
	sky.reset();
	celSphere.reset();
}

void VkScene::SetViewportSize(DWORD w, DWORD h)
{
	viewW = w;
	viewH = h;
	Camera.viewportW = w;
	Camera.viewportH = h;
	if (celSphere)
		celSphere->SetViewportSize(w, h);
}

void VkScene::Initialise()
{
	hSun = oapiGetGbodyByIndex(0);

	DWORD ambient = 0;
	if (gc) {
		if (const void *prm = gc->GetConfigParam(CFGPRM_AMBIENTLEVEL))
			ambient = *static_cast<const DWORD *>(prm);
	}

	sunLight.Color = oapi::FVECTOR4(1.0f, 1.0f, 1.0f, 1.0f);
	// No constant fill light: all illumination comes from a real source (the sun), directly
	// or after scattering in the sky and bouncing off the ground (ComputeEnvLight).
	// The "ambient level" setting of Orbiter is therefore not applied.
	(void)ambient;
	sunLight.Ambient = 0.0f;
	sunLight.Transmission = 1.0f;
	sunLight.Inscatter = 0.0f;

	if (hSun) {
		VECTOR3 rpos, cpos;
		oapiGetGlobalPos(hSun, &rpos);
		oapiCameraGlobalPos(&cpos);
		rpos -= cpos;
		if (length(rpos) > 1.0)
			sunLight.Dir = VkVec3(-unit(rpos));
	}

	if (gc) {
		celSphere = std::make_unique<VkCelSphere>(gc, this);
		if (!celSphere->Init())
			VkLogWarn("VkScene: VkCelSphere initialisation incomplete");

		if (VkSwapchain *swap = gc->GetSwapchain()) {
			if (VkContext *vkctx = gc->GetContext(); vkctx && vkctx->RayQueryEnabled()) {
				rayScene = std::make_unique<VkRayScene>();
				if (!rayScene->Init(*vkctx))
					rayScene.reset();
			}

			meshRenderer = std::make_unique<VkMeshRenderer>();
			sky = std::make_unique<VkSky>();
			if (VkContext *skyctx = gc->GetContext(); !skyctx || !sky->Init(*skyctx, *swap))
				sky.reset();
			if (!meshRenderer->Init(*gc, *swap, rayScene.get())) {
				VkLogWarn("VkScene: VkMeshRenderer initialisation failed");
				meshRenderer.reset();
			}

			planetRenderer = std::make_unique<VkPlanetRenderer>();
			if (!planetRenderer->Init(*gc, *swap, rayScene.get())) {
				VkLogWarn("VkScene: VkPlanetRenderer initialisation failed");
				planetRenderer.reset();
			}
		}

		const DWORD nGbody = oapiGetGbodyCount();
		for (DWORD i = 0; i < nGbody; ++i) {
			if (OBJHANDLE hBody = oapiGetGbodyByIndex(int(i)))
				CheckVisual(hBody);
		}
	}
}

void VkScene::OnOptionChanged(int cat, int item)
{
	if (celSphere)
		celSphere->OnOptionChanged(cat, item);
}

double VkScene::GetObjectAppRad(OBJHANDLE hObj) const
{
	VECTOR3 gpos;
	oapiGetGlobalPos(hObj, &gpos);
	const double dst = dist(gpos, Camera.pos);
	if (dst < 1e-3)
		return 1e6;
	const double rad = oapiGetSize(hObj);
	const double ap = std::max(0.01, double(Camera.aperture));
	return (rad * double(viewH)) / (dst * ap);
}

double VkScene::GetObjectAppRad2(OBJHANDLE hObj) const
{
	VECTOR3 gpos;
	oapiGetGlobalPos(hObj, &gpos);
	const double dst = dist(gpos, Camera.pos);
	if (dst < 1e-3)
		return 1e6;
	return oapiGetSize(hObj) / dst;
}

VkScene::VOBJREC *VkScene::FindVisual(OBJHANDLE hObj) const
{
	for (VOBJREC *pv = vobjFirst; pv; pv = pv->next) {
		if (pv->vobj && pv->vobj->Object() == hObj)
			return pv;
	}
	return nullptr;
}

VkVObject *VkScene::GetVisObject(OBJHANDLE hObj) const
{
	const VOBJREC *pv = FindVisual(hObj);
	return pv ? pv->vobj : nullptr;
}

VkScene::VOBJREC *VkScene::AddVisualRec(OBJHANDLE hObj)
{
	if (!hObj)
		return nullptr;

	if (VOBJREC *existing = FindVisual(hObj))
		return existing;

	auto *pv = new VOBJREC();
	pv->vobj = VkVObject::Create(hObj, this);
	pv->type = oapiGetObjectType(hObj);
	pv->apprad = float(GetObjectAppRad(hObj));
	pv->prev = vobjLast;
	pv->next = nullptr;

	if (vobjLast)
		vobjLast->next = pv;
	else
		vobjFirst = pv;
	vobjLast = pv;

	if (gc)
		gc->RegisterVisObject(hObj, reinterpret_cast<VISHANDLE>(pv->vobj));

	return pv;
}

void VkScene::DelVisualRec(VOBJREC *pv)
{
	if (!pv)
		return;

	if (pv->prev)
		pv->prev->next = pv->next;
	else
		vobjFirst = pv->next;

	if (pv->next)
		pv->next->prev = pv->prev;
	else
		vobjLast = pv->prev;

	if (pv->vobj) {
		if (Camera.vProxy == pv->vobj) Camera.vProxy = nullptr;
		if (Camera.vNear == pv->vobj)  Camera.vNear = nullptr;
		if (Camera.vGravRef == pv->vobj) Camera.vGravRef = nullptr;

		RenderList.remove(pv->vobj);
		if (gc)
			gc->UnregisterVisObject(pv->vobj->Object());
		delete pv->vobj;
	}

	delete pv;
}

void VkScene::DeleteAllVisuals()
{
	while (vobjFirst)
		DelVisualRec(vobjFirst);
	vobjFirst = nullptr;
	vobjLast = nullptr;
	RenderList.clear();
}

void VkScene::CheckVisual(OBJHANDLE hObj)
{
	if (!hObj)
		return;

	VECTOR3 pos;
	oapiGetGlobalPos(hObj, &pos);
	const double rad = oapiGetSize(hObj);
	const double dst = dist(pos, Camera.pos);
	double apprad = 1e6;
	if (dst >= 1e-3)
		apprad = (rad * double(viewH)) / (dst * std::max(0.01, double(Camera.aperture)));
	else if (hObj != oapiCameraTarget() && hObj != oapiGetFocusObject())
		return;

	const int objtp = oapiGetObjectType(hObj);

	VOBJREC *pv = FindVisual(hObj);

	// Keep celestial bodies / vessels active above ~0.5 px or always for nearby focus/star
	if (objtp == OBJTP_SURFBASE) {
		const OBJHANDLE hParent = oapiGetBasePlanet(hObj);
		if (hParent) {
			const double pdst = dist(pos, Camera.pos);
			apprad = (rad * double(viewH)) / (std::max(1.0, pdst) * std::max(0.01, double(Camera.aperture)));
		}
	}

	if (pv) {
		if (apprad < 0.25 && hObj != oapiCameraTarget() && hObj != oapiGetFocusObject() && hObj != Camera.hObj_proxy && hObj != Camera.hNear)
			DelVisualRec(pv);
		else
			pv->apprad = float(apprad);
	} else {
		if (apprad > 0.5 || hObj == oapiCameraTarget() || hObj == oapiGetFocusObject() || hObj == Camera.hObj_proxy || hObj == Camera.hNear || objtp == OBJTP_STAR) {
			pv = AddVisualRec(hObj);
			if (pv && pv->vobj)
				pv->vobj->Update(true);
		}
	}
}

void VkScene::NewVessel(OBJHANDLE hVessel)
{
	CheckVisual(hVessel);
}

void VkScene::DeleteVessel(OBJHANDLE hVessel)
{
	if (VOBJREC *pv = FindVisual(hVessel))
		DelVisualRec(pv);
}

VECTOR3 VkScene::ComputeSkyColour() const
{
	VECTOR3 col{ 0.0, 0.0, 0.0 };
	const OBJHANDLE hProxy = Camera.hObj_proxy;
	if (!hProxy || !oapiPlanetHasAtmosphere(hProxy))
		return col;

	const ATMCONST *atmc = oapiGetPlanetAtmConstants(hProxy);
	if (!atmc || atmc->rho0 <= 0.0)
		return col;

	VECTOR3 ppos;
	oapiGetGlobalPos(hProxy, &ppos);
	const VECTOR3 dp = Camera.pos - ppos;
	const double r = length(dp);
	if (r <= 1.0)
		return col;

	ATMPARAM prm{};
	oapiGetPlanetAtmParams(hProxy, r, &prm);
	if (prm.rho <= 0.0)
		return col;

	const double rhoRatio = std::clamp(prm.rho / atmc->rho0, 0.0, 1.0);
	double sunFactor = 1.0;
	if (hSun) {
		VECTOR3 spos;
		oapiGetGlobalPos(hSun, &spos);
		const VECTOR3 sdir = unit(spos - ppos);
		const VECTOR3 up = dp / r;
		const double cosSun = dotp(sdir, up);
		sunFactor = std::clamp((cosSun + 0.15) * 1.4, 0.0, 1.0);
	}

	const double scale = std::pow(rhoRatio, 0.7) * sunFactor;
	col.x = std::clamp(atmc->color0.x * scale, 0.0, 1.0);
	col.y = std::clamp(atmc->color0.y * scale, 0.0, 1.0);
	col.z = std::clamp(atmc->color0.z * scale, 0.0, 1.0);
	return col;
}

void VkScene::Update()
{
	UpdateCameraFromOrbiter(RENDERPASS_MAINSCENE);

	const DWORD nobj = oapiGetObjectCount();
	if (nobj > 0) {
		if (iVCheck >= nobj)
			iVCheck = 0;
		const OBJHANDLE hObj = oapiGetObjectByIndex(int(iVCheck));
		CheckVisual(hObj);
		++iVCheck;
	}
	if (hSun && !FindVisual(hSun))
		CheckVisual(hSun);
	if (OBJHANDLE hFocus = oapiGetFocusObject(); hFocus && !FindVisual(hFocus))
		CheckVisual(hFocus);
	if (Camera.hTarget && !FindVisual(Camera.hTarget))
		CheckVisual(Camera.hTarget);

	if (hSun) {
		VECTOR3 rpos;
		oapiGetGlobalPos(hSun, &rpos);
		rpos -= Camera.pos;
		if (length(rpos) > 1.0)
			sunLight.Dir = VkVec3(-unit(rpos));
	}

	for (VOBJREC *pv = vobjFirst; pv; pv = pv->next) {
		if (pv->vobj) {
			pv->vobj->Update(true);
			pv->vobj->CheckResolution();
		}
	}
}

float VkScene::ComputeNearClipPlane()
{
	float nearpt = 1e9f;
	float farpt = 0.0f;
	float neardist = 1e9f;

	for (VOBJREC *pv = vobjFirst; pv; pv = pv->next) {
		VkVObject *vo = pv->vobj;
		if (!vo || !vo->IsActive() || vo->bOmit)
			continue;
		if (vo->Type() == OBJTP_PLANET || vo->Type() == OBJTP_STAR)
			continue;

		float zmin = 1e9f, zmax = 0.0f, dmin = 1e9f;
		if (vo->GetMinMaxDistance(&zmin, &zmax, &dmin)) {
			nearpt = std::min(nearpt, zmin);
			farpt = std::max(farpt, zmax);
			neardist = std::min(neardist, dmin);
		}
	}

	float znear = (nearpt >= 1e8f)
		? 1.0f
		: VkNearPlane(nearpt, farpt, neardist, &Camera.mProj, false);

	double camAGL = Camera.elev;
	if (Camera.hObj_proxy && oapiGetObjectType(Camera.hObj_proxy) == OBJTP_PLANET)
		camAGL -= oapiSurfaceElevation(Camera.hObj_proxy, Camera.lng, Camera.lat);
	// The ground is the one thing the loop above does not measure, and it is in view at any
	// height: a near plane set by a vessel 30 m away cuts the ground out from under a camera
	// standing 12 m above it. Nothing on level ground is nearer than the camera's own height.
	znear = std::min(znear, std::max(0.25f, float(camAGL * 0.4)));

	return znear;
}

bool VkScene::UpdateCamVis()
{
	sky_color = ComputeSkyColour();
	bglvl = (sky_color.x + sky_color.y + sky_color.z) / 3.0;
	bg_rgba =
		(0xFFu << 24) |
		(DWORD(std::clamp(sky_color.x * 255.0, 0.0, 255.0)) << 16) |
		(DWORD(std::clamp(sky_color.y * 255.0, 0.0, 255.0)) << 8) |
		DWORD(std::clamp(sky_color.z * 255.0, 0.0, 255.0));

	RenderList.clear();
	planetList.clear();

	const bool bInternal = oapiCameraInternal();
	const OBJHANDLE hFocus = oapiGetFocusObject();

	for (VOBJREC *pv = vobjFirst; pv; pv = pv->next) {
		VkVObject *vo = pv->vobj;
		if (!vo)
			continue;
		// Visual lifetime/proximity is controlled by CheckVisual(); never
		// deactivate visuals based on frustum culling, because !active skips
		// VkVObject::Update() and freezes gpos/grot forever (breaking VC->Ext
		// camera transitions and any vessel that temporarily leaves the frustum).
		if (!vo->IsActive())
			vo->Activate(true);
		vo->ReOrigin(Camera.pos);
		const bool isCelestial = (vo->Type() == OBJTP_PLANET || vo->Type() == OBJTP_STAR);
		const bool nearSurface = (vo->Type() == OBJTP_PLANET && vo->CamDist() < vo->GetSize() + 1e5);
		const bool vis = vo->IsVisible() || (bInternal && vo->Object() == hFocus) || nearSurface;
		if (vis && vo->Type() == OBJTP_VESSEL)
			RenderList.push_back(vo);
		else if (vis && isCelestial)
			planetList.push_back(vo);
	}

	std::sort(planetList.begin(), planetList.end(), [](const VkVObject *a, const VkVObject *b) {
		return a->CamDist() > b->CamDist();
	});

	const float znear = ComputeNearClipPlane();
	SetCameraFrustumLimits(znear, std::max(1e6f, float(Camera.alt_proxy * 2.0 + 1e6)));
	return true;
}

void VkScene::RenderMainScene(VkSwapchain &swapchain)
{
	++dwFrameId;

	UpdateCameraFromOrbiter(RENDERPASS_MAINSCENE);

	for (VOBJREC *pv = vobjFirst; pv; pv = pv->next) {
		if (pv->vobj) {
			pv->vobj->Update(true);
			if (pv->type == OBJTP_VESSEL)
				pv->vobj->UpdateAnimations(true);
		}
	}

	UpdateCamVis();

	// Particle streams: drop the ones whose source is gone and that have faded out
	auto &streams = gc->ParticleStreams();
	for (size_t i = 0; i < streams.size();) {
		if (streams[i]->Expired()) {
			streams.erase(streams.begin() + i);
		} else {
			streams[i++]->Update();
		}
	}

	const VkCommandBuffer cmd = swapchain.CurrentCommandBuffer();
	const uint32_t frameIdx = swapchain.CurrentFrameIndex();
	const bool canRecord = swapchain.IsFrameRecording() && cmd != VK_NULL_HANDLE;

	VkVVessel *vFocus = nullptr;
	if (oapiCameraInternal())
		vFocus = dynamic_cast<VkVVessel *>(GetVisObject(oapiGetFocusObject()));

	if (canRecord) {
		if (meshRenderer)
			meshRenderer->BeginFrame(frameIdx);
		if (planetRenderer)
			planetRenderer->BeginFrame(frameIdx);
		if (rayScene)
			rayScene->BeginFrame(frameIdx);

		for (VkVObject *vo : planetList) {
			if (vo && vo->IsActive())
				vo->PrepareRender(cmd, frameIdx, false);
		}
		for (VkVObject *vo : RenderList) {
			if (vo)
				vo->PrepareRender(cmd, frameIdx, false);
		}

		for (auto &ps : streams)
			ps->PrepareRender(cmd);

		// Visuals registered their shadow casters above; shaders trace against them from here on
		if (rayScene)
			rayScene->Build(cmd, frameIdx);
	}

	// With a sky pass the background starts black and the atmosphere adds its light to it
	VkSkyPC skyPC{};
	bool bSky = false;
	if (sky && Camera.hObj_proxy && hSun) {
		const VkAtmoParams ap = ComputeAtmoParams(Camera.hObj_proxy);
		if (ap.valid) {
			VECTOR3 ppos, spos;
			oapiGetGlobalPos(Camera.hObj_proxy, &ppos);
			oapiGetGlobalPos(hSun, &spos);
			const VECTOR3 dp = Camera.pos - ppos;
			const double r = length(dp);
			const VECTOR3 up = dp / std::max(r, 1.0);
			const VECTOR3 sd = unit(spos - ppos);
			const float tanap = float(GetTanAp());
			skyPC.vRight = oapi::FVECTOR4(Camera.x.x * tanap * Camera.aspect, Camera.x.y * tanap * Camera.aspect, Camera.x.z * tanap * Camera.aspect, ap.planetRad);
			skyPC.vUp    = oapi::FVECTOR4(Camera.y.x * tanap, Camera.y.y * tanap, Camera.y.z * tanap, ap.height);
			skyPC.vFwd   = oapi::FVECTOR4(Camera.z.x, Camera.z.y, Camera.z.z, ap.hR);
			skyPC.camUp  = oapi::FVECTOR4(float(up.x), float(up.y), float(up.z), float(r - ap.planetRad));
			skyPC.sunDir = oapi::FVECTOR4(float(sd.x), float(sd.y), float(sd.z), ap.sunE);
			skyPC.betaR  = oapi::FVECTOR4(ap.betaR[0], ap.betaR[1], ap.betaR[2], ap.betaM);
			skyPC.misc   = oapi::FVECTOR4(ap.hM, ap.g, ap.ozone, 0.0f);
			bSky = true;
		}
	}
	const VkClearColorValue clearCol = {
		{ bSky ? 0.0f : float(sky_color.x), bSky ? 0.0f : float(sky_color.y), bSky ? 0.0f : float(sky_color.z), 1.0f }
	};

	double camAGL = Camera.elev;
	if (Camera.hObj_proxy && oapiGetObjectType(Camera.hObj_proxy) == OBJTP_PLANET)
		camAGL -= oapiSurfaceElevation(Camera.hObj_proxy, Camera.lng, Camera.lat);
	const bool bSplitDepth = (camAGL > 2e3);

	if (swapchain.BeginScenePass(true, clearCol, true, 1.0f, true)) {
		if (celSphere)
			celSphere->Render(cmd);
		if (bSky)
			sky->Render(cmd, skyPC);

		if (bSplitDepth) {
			const float pNear = std::min(1e3f, std::max(100.0f, float(camAGL * 0.25)));
			PushCameraFrustumLimits(pNear, 3e8f);
			for (VkVObject *vo : planetList) {
				if (!vo || !vo->IsActive())
					continue;
				if (vo->Type() == OBJTP_STAR) {
					PushCameraFrustumLimits(1.0f, 1e6f);
					vo->Render(cmd);
					PopCameraFrustumLimits();
				} else {
					vo->Render(cmd);
				}
			}
			PopCameraFrustumLimits();
			swapchain.ClearSceneDepth(1.0f);
		} else {
			for (VkVObject *vo : planetList) {
				if (!vo || !vo->IsActive())
					continue;
				if (vo->Type() == OBJTP_STAR) {
					PushCameraFrustumLimits(1.0f, 1e6f);
					vo->Render(cmd);
					PopCameraFrustumLimits();
				} else {
					vo->Render(cmd);
				}
			}
		}

		for (VkVObject *vo : RenderList) {
			if (auto *vessel = dynamic_cast<VkVVessel *>(vo))
				vessel->RenderStage(cmd, false, false);
		}
		for (VkVObject *vo : RenderList) {
			if (auto *vessel = dynamic_cast<VkVVessel *>(vo))
				vessel->RenderStage(cmd, false, true);
		}

		// Smoke and trails first, engine flames over them
		for (auto &ps : streams)
			ps->Render(cmd, frameIdx, *this);
		for (VkVObject *vo : RenderList) {
			if (auto *vessel = dynamic_cast<VkVVessel *>(vo))
				vessel->RenderExhaust(cmd);
		}

		swapchain.EndScenePass();
	}

	if (canRecord && vFocus) {
		vFocus->PrepareRender(cmd, frameIdx, true);

		const float vcFar = std::max(10.0f, float(oapiGetSize(oapiGetFocusObject()) * 2.0));
		PushCameraFrustumLimits(0.05f, vcFar);
		if (swapchain.BeginScenePass(false, clearCol, true, 1.0f, true)) {
			vFocus->RenderStage(cmd, true, false);
			vFocus->RenderStage(cmd, true, true);
			swapchain.EndScenePass();
		}
		PopCameraFrustumLimits();
	}

	// The 3-D scene is complete: map it to the display target the overlays draw on
	swapchain.ResolveHdr();
}

void VkScene::RenderOverlay()
{
	if (celSphere)
		celSphere->RenderOverlay();
}

void VkScene::SetCameraAperture(float ap, float as)
{
	Camera.aperture = std::max(0.01f, ap);
	Camera.aspect = (as > 0.0f) ? as : 1.0f;

	const float tanap = std::tanf(Camera.aperture);
	Camera.vh = tanap;
	Camera.vw = tanap * Camera.aspect;
	Camera.vhf = std::sqrtf(1.0f + Camera.vh * Camera.vh);
	Camera.vwf = std::sqrtf(1.0f + Camera.vw * Camera.vw);
	Camera.apsq = tanap * std::sqrtf(1.0f + Camera.aspect * Camera.aspect);

	Camera.mProj.Zero();
	Camera.mProj.m11 = 1.0f / (Camera.aspect * tanap);
	Camera.mProj.m22 = 1.0f / tanap;
	const float nfDiff = std::max(0.01f, Camera.farplane - Camera.nearplane);
	Camera.mProj.m33 = Camera.farplane / nfDiff;
	Camera.mProj.m43 = Camera.mProj.m33 * (-Camera.nearplane);
	Camera.mProj.m34 = 1.0f;

	Camera.mProjView = VkMatMul(Camera.mView, Camera.mProj);

	oapi::FMATRIX4 mProjInf = Camera.mProj;
	mProjInf.m33 = 1.0f - 1e-6f;
	mProjInf.m43 = -Camera.nearplane;
	Camera.mProjViewInf = VkMatMul(Camera.mView, mProjInf);
}

void VkScene::SetCameraFrustumLimits(double nearlimit, double farlimit)
{
	Camera.nearplane = float(std::max(0.05, nearlimit));
	Camera.farplane = float(std::max(double(Camera.nearplane) + 10.0, farlimit));
	SetCameraAperture(Camera.aperture, Camera.aspect);
}

bool VkScene::UpdateCameraFromOrbiter(DWORD dwPass)
{
	(void)dwPass;
	oapiCameraGlobalPos(&Camera.pos);
	oapiCameraGlobalDir(&Camera.dir);
	Camera.hTarget = oapiCameraTarget();

	MATRIX3 grot{};
	oapiCameraRotationMatrix(&grot);

	Camera.mView.Ident();
	VkMatSetRotation(&Camera.mView, &grot);

	Camera.x = oapi::FVECTOR3(float(grot.m11), float(grot.m21), float(grot.m31));
	Camera.y = oapi::FVECTOR3(float(grot.m12), float(grot.m22), float(grot.m32));
	Camera.z = oapi::FVECTOR3(float(grot.m13), float(grot.m23), float(grot.m33));

	Camera.hObj_proxy = oapiCameraProxyGbody();
	Camera.hNear = Camera.hObj_proxy;
	Camera.hGravRef = Camera.hObj_proxy;

	if (Camera.hObj_proxy) {
		if (!GetVisObject(Camera.hObj_proxy))
			AddVisualRec(Camera.hObj_proxy);

		Camera.vProxy = GetVisObject(Camera.hObj_proxy);
		Camera.vNear = Camera.vProxy;
		Camera.vGravRef = Camera.vProxy;

		VECTOR3 ppos;
		oapiGetGlobalPos(Camera.hObj_proxy, &ppos);
		const VECTOR3 dp = Camera.pos - ppos;
		const double distProxy = length(dp);
		const double radProxy = oapiGetSize(Camera.hObj_proxy);
		Camera.alt_proxy = distProxy - radProxy;
		Camera.alt_near = Camera.alt_proxy;
		Camera.elev = Camera.alt_proxy;
		if (distProxy > 1.0)
			Camera.upos = VkVec3(dp / distProxy);
		oapiGlobalToEqu(Camera.hObj_proxy, Camera.pos, &Camera.lng, &Camera.lat, &Camera.elev);
		Camera.elev -= radProxy;
	} else {
		Camera.vProxy = nullptr;
		Camera.vNear = nullptr;
		Camera.vGravRef = nullptr;
		Camera.alt_proxy = 0.0;
		Camera.alt_near = 0.0;
		Camera.elev = 0.0;
	}

	const float aspect = (viewH > 0) ? (float(viewW) / float(viewH)) : 1.0f;
	SetCameraAperture(float(oapiCameraAperture()), aspect);
	return true;
}

bool VkScene::SetupInternalCamera(oapi::FMATRIX4 *mView, VECTOR3 *pos, double apr, double asp)
{
	if (!mView || !pos)
		return false;

	Camera.pos = *pos;
	Camera.mView = *mView;
	Camera.x = oapi::FVECTOR3(mView->m11, mView->m21, mView->m31);
	Camera.y = oapi::FVECTOR3(mView->m12, mView->m22, mView->m32);
	Camera.z = oapi::FVECTOR3(mView->m13, mView->m23, mView->m33);
	Camera.dir = _V(double(Camera.z.x), double(Camera.z.y), double(Camera.z.z));
	SetCameraAperture(float(apr), float(asp));
	return true;
}

void VkScene::PushCamera()
{
	CameraStack.push(Camera);
}

void VkScene::PopCamera()
{
	if (!CameraStack.empty()) {
		Camera = CameraStack.top();
		CameraStack.pop();
	}
}

oapi::FMATRIX4 VkScene::PushCameraFrustumLimits(float nearlimit, float farlimit)
{
	FRUSTUM fr{ Camera.nearplane, Camera.farplane };
	FrustumStack.push(fr);
	SetCameraFrustumLimits(nearlimit, farlimit);
	return Camera.mProjView;
}

oapi::FMATRIX4 VkScene::PopCameraFrustumLimits()
{
	if (!FrustumStack.empty()) {
		const FRUSTUM fr = FrustumStack.top();
		FrustumStack.pop();
		SetCameraFrustumLimits(fr.znear, fr.zfar);
	}
	return Camera.mProjView;
}

void VkScene::BeginPass(DWORD dwPass)
{
	PassStack.push(dwPass);
}

void VkScene::PopPass()
{
	if (!PassStack.empty())
		PassStack.pop();
}

DWORD VkScene::GetRenderPass() const
{
	if (PassStack.empty())
		return RENDERPASS_MAINSCENE;
	return PassStack.top();
}

bool VkScene::IsVisibleInCamera(const oapi::FVECTOR3 *pCnt, float radius) const
{
	if (!pCnt)
		return false;

	float z = Camera.z.x * pCnt->x + Camera.z.y * pCnt->y + Camera.z.z * pCnt->z;
	if (z < -radius)
		return false;
	if (z < 0.0f)
		z = -z;

	float y = Camera.y.x * pCnt->x + Camera.y.y * pCnt->y + Camera.y.z * pCnt->z;
	if (y < 0.0f)
		y = -y;
	if (y - (radius * Camera.vhf) > (Camera.vh * z))
		return false;

	float x = Camera.x.x * pCnt->x + Camera.x.y * pCnt->y + Camera.x.z * pCnt->z;
	if (x < 0.0f)
		x = -x;
	if (x - (radius * Camera.vwf) > (Camera.vw * z))
		return false;

	return true;
}

bool VkScene::WorldToScreenSpace(const VECTOR3 &wpos, oapi::IVECTOR2 *pt, const oapi::FMATRIX4 *pVP, float clip) const
{
	if (!pt || viewW == 0 || viewH == 0)
		return false;

	oapi::FVECTOR3 homog;
	const oapi::FVECTOR3 pos = VkVec3(wpos);
	const oapi::FMATRIX4 *vp = pVP ? pVP : &Camera.mProjView;
	if (!VkMatVectorMatrixMultiply(&homog, &pos, vp))
		return false;

	// Check unprojected clip w directly
	const float w = pos.x * vp->m14 + pos.y * vp->m24 + pos.z * vp->m34 + vp->m44;
	if (w < 0.0f)
		return false;

	const bool clipped = (homog.x < -clip || homog.x > clip || homog.y < -clip || homog.y > clip);
	if (std::hypot(homog.x, homog.y) < 1e-6) {
		pt->x = long(viewW / 2);
		pt->y = long(viewH / 2);
	} else {
		pt->x = long((float(viewW) * 0.5f * (1.0f + homog.x)) + 0.5f);
		pt->y = long((float(viewH) * 0.5f * (1.0f - homog.y)) + 0.5f);
	}
	return !clipped;
}

bool VkScene::WorldToScreenSpace2(const VECTOR3 &wpos, oapi::FVECTOR2 *pt, const oapi::FMATRIX4 *pVP, float clip) const
{
	if (!pt || viewW == 0 || viewH == 0)
		return false;

	oapi::FVECTOR3 homog;
	const oapi::FVECTOR3 pos = VkVec3(wpos);
	const oapi::FMATRIX4 *vp = pVP ? pVP : &Camera.mProjView;
	if (!VkMatVectorMatrixMultiply(&homog, &pos, vp))
		return false;

	const float w = pos.x * vp->m14 + pos.y * vp->m24 + pos.z * vp->m34 + vp->m44;
	bool clipped = (w < 0.0f) || (homog.x < -clip || homog.x > clip || homog.y < -clip || homog.y > clip);

	if (std::hypot(homog.x, homog.y) < 1e-6) {
		pt->x = float(viewW) * 0.5f;
		pt->y = float(viewH) * 0.5f;
	} else {
		pt->x = (float(viewW) * 0.5f * (1.0f + homog.x)) + 0.5f;
		pt->y = (float(viewH) * 0.5f * (1.0f - homog.y)) + 0.5f;
	}
	return !clipped;
}

bool VkScene::CameraDirection2Viewport(const VECTOR3 &dir, int &x, int &y) const
{
	const DWORD width = Camera.viewportW ? Camera.viewportW : viewW;
	const DWORD height = Camera.viewportH ? Camera.viewportH : viewH;
	if (width == 0 || height == 0)
		return false;

	const oapi::FVECTOR3 idir(-float(dir.x), -float(dir.y), -float(dir.z));
	oapi::FVECTOR3 homog;
	if (!VkMatVectorMatrixMultiply(&homog, &idir, &Camera.mProjView))
		return false;

	if (homog.x >= -1.0f && homog.y <= 1.0f && homog.z >= 0.0f) {
		if (std::hypot(homog.x, homog.y) < 1e-6) {
			x = int(width / 2);
			y = int(height / 2);
		} else {
			x = int(float(width) * 0.5f * (1.0f + homog.x));
			y = int(float(height) * 0.5f * (1.0f - homog.y));
		}
		return true;
	}
	return false;
}

void VkScene::GetCameraLngLat(double *lng, double *lat) const
{
	if (lng) *lng = Camera.lng;
	if (lat) *lat = Camera.lat;
}

// ==============================================================
// Environment light
// ==============================================================
namespace {

// The atmosphere model of Shaders/Atmosphere.glsl, evaluated on the CPU for the light
// that reaches a single point (a vessel, a base)
struct AtmoCpu {
	const VkAtmoParams &a;

	VECTOR3 Density(double h) const
	{
		h = std::max(h, 0.0);
		return _V(std::exp(-h / a.hR), std::exp(-h / a.hM), a.ozone * std::max(0.0, 1.0 - std::abs(h - 25000.0) / 15000.0));
	}
	VECTOR3 Transmit(const VECTOR3 &od) const
	{
		const double m = a.betaM * 1.11 * od.y;
		return _V(std::exp(-(a.betaR[0] * od.x + m + 0.650e-6 * od.z)),
		          std::exp(-(a.betaR[1] * od.x + m + 1.881e-6 * od.z)),
		          std::exp(-(a.betaR[2] * od.x + m + 0.085e-6 * od.z)));
	}
	bool SunDepth(const VECTOR3 &p, const VECTOR3 &sun, VECTOR3 &od) const
	{
		od = _V(0, 0, 0);
		const double r2 = dotp(p, p), b = dotp(p, sun);
		const double R = a.planetRad, rs = R + a.height;
		if (b < 0.0 && r2 - b * b < R * R)
			return false;
		const double disc = b * b - r2 + rs * rs;
		if (disc <= 0.0)
			return true;
		const double sq = std::sqrt(disc);
		const double t0 = std::max(0.0, -b - sq), t1 = -b + sq;
		const int N = 6;
		const double dt = (t1 - t0) / N;
		for (int i = 0; i < N; ++i)
			od += Density(length(p + sun * (t0 + (i + 0.5) * dt)) - R) * dt;
		return true;
	}
	/// Radiance arriving at o from direction d, per unit of solar irradiance
	VECTOR3 Scatter(const VECTOR3 &o, const VECTOR3 &d, const VECTOR3 &sun, int n) const
	{
		const double R = a.planetRad, rs = R + a.height;
		const double r2 = dotp(o, o), b = dotp(o, d);
		const double discA = b * b - r2 + rs * rs;
		if (discA <= 0.0)
			return _V(0, 0, 0);
		const double sA = std::sqrt(discA);
		const double t0 = std::max(0.0, -b - sA);
		double t1 = -b + sA;
		const double discG = b * b - r2 + R * R;
		if (b < 0.0 && discG > 0.0)
			t1 = std::min(t1, -b - std::sqrt(discG));
		if (t1 <= t0)
			return _V(0, 0, 0);

		const double mu = dotp(d, sun), g = a.g, g2 = g * g;
		const double pR = 3.0 / (16.0 * PI) * (1.0 + mu * mu);
		const double pM = 3.0 / (8.0 * PI) * ((1.0 - g2) * (1.0 + mu * mu)) /
			((2.0 + g2) * std::pow(std::max(1.0 + g2 - 2.0 * g * mu, 1e-4), 1.5));
		VECTOR3 od = _V(0, 0, 0), sumR = _V(0, 0, 0), sumM = _V(0, 0, 0);
		const double len = t1 - t0;
		double prev = 0.0;
		for (int i = 0; i < n; ++i) {
			const double f = double(i + 1) / n, end = len * f * f, dt = end - prev;
			const VECTOR3 p = o + d * (t0 + prev + 0.5 * dt);
			prev = end;
			const VECTOR3 dens = Density(length(p) - R) * dt;
			VECTOR3 odSun;
			if (SunDepth(p, sun, odSun)) {
				const VECTOR3 tr = Transmit(od + dens * 0.5 + odSun);
				sumR += tr * dens.x;
				sumM += tr * dens.y;
			}
			od += dens;
		}
		VECTOR3 L;
		for (int c = 0; c < 3; ++c) {
			const double multi = 1.0 + std::min(a.betaR[c] * a.hR * 4.0, 0.6);
			L.data[c] = sumR.data[c] * a.betaR[c] * pR * multi + sumM.data[c] * a.betaM * pM;
		}
		return L;
	}
};

} // namespace

VkEnvLight VkScene::ComputeEnvLight(const VECTOR3 &gpos) const
{
	VkEnvLight env;

	// The body that fills most of the sky below
	OBJHANDLE hBody = nullptr;
	double bestRatio = 1e30, bodyRad = 0.0, r = 0.0;
	VECTOR3 rel{};
	const DWORD nBody = oapiGetGbodyCount();
	for (DWORD i = 0; i < nBody; ++i) {
		OBJHANDLE h = oapiGetGbodyByIndex(i);
		if (!h || h == hSun || oapiGetObjectType(h) != OBJTP_PLANET)
			continue;
		VECTOR3 bpos;
		oapiGetGlobalPos(h, &bpos);
		const VECTOR3 d = gpos - bpos;
		const double dist = length(d);
		const double rad = oapiGetSize(h);
		if (rad <= 0.0 || dist <= 0.0)
			continue;
		const double ratio = dist / rad;
		if (ratio < bestRatio) {
			bestRatio = ratio; hBody = h; bodyRad = rad; r = dist; rel = d;
		}
	}
	if (!hBody || bestRatio > 3.0)
		return env; // deep space: nothing but the sun

	const VECTOR3 up = rel / r;
	env.up = oapi::FVECTOR4((float)up.x, (float)up.y, (float)up.z, 1.0f);

	// sunLight.Dir points from the sun into the scene
	const VECTOR3 sun = _V(-sunLight.Dir.x, -sunLight.Dir.y, -sunLight.Dir.z);
	const double cosZ = dotp(up, sun);

	// Direct sun after the air on its way, and the sky's light on a surface facing up.
	// Both are per unit of what a white surface facing the unobstructed sun reflects.
	VECTOR3 sunT = _V(1, 1, 1), sky = _V(0, 0, 0);
	const VkAtmoParams ap = ComputeAtmoParams(hBody);
	if (ap.valid && r - bodyRad < ap.height) {
		const AtmoCpu atmo{ ap };
		const VECTOR3 o = up * std::max(r, bodyRad + 1.0);
		VECTOR3 od;
		sunT = atmo.SunDepth(o, sun, od) ? atmo.Transmit(od) : _V(0, 0, 0);

		// Cosine-weighted directions over the sky: their plain average is the irradiance over pi
		VECTOR3 t1 = crossp(up, std::abs(up.y) < 0.9 ? _V(0, 1, 0) : _V(1, 0, 0));
		t1 = unit(t1);
		const VECTOR3 t2 = crossp(up, t1);
		const int nRing = 3, nAz = 6;
		for (int i = 0; i < nRing; ++i) {
			const double sinT = std::sqrt((i + 0.5) / nRing), cosT = std::sqrt(1.0 - sinT * sinT);
			for (int k = 0; k < nAz; ++k) {
				const double phi = PI2 * (k + 0.5 * (i & 1)) / nAz;
				const VECTOR3 d = up * cosT + (t1 * std::cos(phi) + t2 * std::sin(phi)) * sinT;
				sky += atmo.Scatter(o, d, sun, 8);
			}
		}
		sky *= ap.sunE / (nRing * nAz);
	}
	env.sky = oapi::FVECTOR4((float)sky.x, (float)sky.y, (float)sky.z, 0.0f);
	// The sun colour the shaders take is display-referred
	env.sunT = oapi::FVECTOR4((float)std::pow(sunT.x, 1.0 / 2.2), (float)std::pow(sunT.y, 1.0 / 2.2), (float)std::pow(sunT.z, 1.0 / 2.2), 1.0f);

	// The ground below reflects the sun and sky that reach it. Its albedo is an average for the
	// kind of body, not what is actually underneath.
	const double rr = std::min(1.0, bodyRad / r);
	const double groundCover = 1.0 - std::sqrt(std::max(0.0, 1.0 - rr * rr));
	const VECTOR3 albedo = ap.valid ? _V(0.20, 0.21, 0.17) : _V(0.13, 0.13, 0.13);
	const double cz = std::max(0.0, cosZ);
	env.ground = oapi::FVECTOR4(
		(float)(albedo.x * (sunT.x * cz + sky.x) * groundCover),
		(float)(albedo.y * (sunT.y * cz + sky.y) * groundCover),
		(float)(albedo.z * (sunT.z * cz + sky.z) * groundCover), 0.0f);
	return env;
}

VkAtmoParams VkScene::ComputeAtmoParams(OBJHANDLE hPlanet) const
{
	VkAtmoParams ap;
	if (!hPlanet || oapiGetObjectType(hPlanet) != OBJTP_PLANET || !oapiPlanetHasAtmosphere(hPlanet))
		return ap;
	const ATMCONST *atmc = oapiGetPlanetAtmConstants(hPlanet);
	if (!atmc || atmc->rho0 <= 0.0 || atmc->p0 <= 0.0)
		return ap;

	const double R = oapiGetSize(hPlanet);
	const double g0 = GGRAV * oapiGetMass(hPlanet) / (R * R);
	const double H = atmc->p0 / (atmc->rho0 * g0); // scale height of an isothermal atmosphere
	ap.planetRad = float(R);
	ap.hR = float(H);
	ap.height = float(12.0 * H);
	ap.g = 0.8f;

	char name[64] = "";
	oapiGetObjectName(hPlanet, name, sizeof(name));
	if (!strcmp(name, "Earth")) {
		// Measured values for air at sea level
		ap.betaR[0] = 5.802e-6f; ap.betaR[1] = 13.558e-6f; ap.betaR[2] = 33.1e-6f;
		ap.hR = 8000.0f;
		ap.height = 100e3f;
		ap.betaM = 3.996e-6f;
		ap.hM = 1200.0f;
		ap.ozone = 1.0f;
	} else {
		// No measured data here: take the hue from the body's configured sky colour and the
		// strength from its air density, with a floor so that a thin dusty atmosphere still shows
		const VECTOR3 c = atmc->color0;
		const double m = std::max({ c.x, c.y, c.z, 1e-3 });
		const double beta = std::max(33.1e-6 * atmc->rho0 / 1.225, 0.15 / H);
		ap.betaR[0] = float(beta * c.x / m); ap.betaR[1] = float(beta * c.y / m); ap.betaR[2] = float(beta * c.z / m);
		ap.betaM = float(0.12 * beta);
		ap.hM = float(0.15 * H);
		ap.ozone = 0.0f;
	}
	ap.valid = true;
	return ap;
}
