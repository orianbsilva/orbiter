// ==============================================================
// VkRayScene.h
// Ray-traced scene: acceleration structures for sun shadow rays
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#ifndef __VKCLIENT_VKRAYSCENE_H
#define __VKCLIENT_VKRAYSCENE_H

#include "VkAPI.h"
#include "VkMesh.h"
#include "VkSwapchain.h"
#include <array>
#include <memory>
#include <unordered_map>
#include <vector>

class VkContext;

/**
 * \brief Holds what shaders need to trace rays through the scene (VK_KHR_ray_query).
 *
 * Every mesh group gets a bottom-level structure built once from its vertex and index
 * buffers. Each frame the visuals register the groups they draw together with their
 * camera-relative world matrix, and a top-level structure is rebuilt from that list
 * before the scene pass starts. Shaders reach it through descriptor set 2.
 *
 * The object only exists when the device supports ray queries; all callers treat a
 * null pointer as "no ray tracing".
 */
class VkRayScene {
public:
	VkRayScene() = default;
	~VkRayScene();

	VkRayScene(const VkRayScene &) = delete;
	VkRayScene &operator=(const VkRayScene &) = delete;

	bool Init(VkContext &context);
	void Destroy();

	VkDescriptorSetLayout SetLayout() const { return setLayout; }
	VkDescriptorSet Set(uint32_t frameIdx) const { return frames[frameIdx].set; }

	/// Forget last frame's instances. Call after the frame's fence has been waited on.
	void BeginFrame(uint32_t frameIdx);

	/// Register a shadow-casting mesh group. \a world is the camera-relative world matrix.
	void AddInstance(const std::shared_ptr<VkMesh::GroupGeom> &geom, const oapi::FMATRIX4 &world);

	/// Build outstanding bottom-level structures and this frame's top level. Outside a render pass.
	void Build(VkCommandBuffer cmd, uint32_t frameIdx);

	uint32_t InstanceCount() const { return (uint32_t)instances.size(); }

private:
	struct Buf {
		VkBuffer buffer = VK_NULL_HANDLE;
		VmaAllocation alloc = VK_NULL_HANDLE;
		VkDeviceSize size = 0;
		void *mapped = nullptr;
		VkDeviceAddress addr = 0;
	};
	struct Blas {
		std::weak_ptr<VkMesh::GroupGeom> owner;
		VkAccelerationStructureKHR as = VK_NULL_HANDLE;
		Buf store;
		VkDeviceAddress addr = 0;
		bool built = false;
	};
	struct Retired {
		VkAccelerationStructureKHR as = VK_NULL_HANDLE;
		Buf buf;
		uint64_t frame = 0;
	};
	struct Frame {
		VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;
		Buf tlasStore;
		Buf instBuf;
		Buf scratch;
		uint32_t capacity = 0;
		VkDescriptorSet set = VK_NULL_HANDLE;
		std::vector<Buf> blasScratch; ///< scratch of bottom-level builds recorded in this frame
	};

	bool CreateBuf(Buf &out, VkDeviceSize size, VkBufferUsageFlags usage, bool hostVisible, VkDeviceSize align = 0);
	void DestroyBuf(Buf &b);
	Blas *GetBlas(const std::shared_ptr<VkMesh::GroupGeom> &geom);
	bool EnsureTlas(Frame &fr, uint32_t count);
	void Retire(VkAccelerationStructureKHR as, Buf &buf);
	void CollectGarbage(bool all);

	VkContext *ctx = nullptr;
	VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
	VkDescriptorPool pool = VK_NULL_HANDLE;
	VkDeviceSize scratchAlign = 1;

	std::unordered_map<const VkMesh::GroupGeom *, Blas> blas;
	std::vector<const VkMesh::GroupGeom *> pending; ///< bottom-level structures to build this frame
	std::vector<VkAccelerationStructureInstanceKHR> instances;
	std::vector<Retired> retired;
	std::array<Frame, VkSwapchain::kMaxFramesInFlight> frames{};
	uint64_t frameNo = 0;
};

#endif // !__VKCLIENT_VKRAYSCENE_H
