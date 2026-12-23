// ==============================================================
// VkRayScene.cpp
// Ray-traced scene: acceleration structures for sun shadow rays
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#define STRICT 1

#include "VkRayScene.h"
#include "VkContext.h"
#include "VkLog.h"
#include <algorithm>
#include <cstring>

namespace {
constexpr VkBufferUsageFlags kAsStorage =
	VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
constexpr VkBufferUsageFlags kAsScratch =
	VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
constexpr VkBufferUsageFlags kAsInput =
	VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
constexpr uint64_t kRetireDelay = VkSwapchain::kMaxFramesInFlight + 2;

VkDeviceAddress BufferAddress(VkDevice dev, VkBuffer buf)
{
	VkBufferDeviceAddressInfo info{};
	info.sType  = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
	info.buffer = buf;
	return vkGetBufferDeviceAddress(dev, &info);
}

void AsBarrier(VkCommandBuffer cmd, VkPipelineStageFlags2 dstStage)
{
	VkMemoryBarrier2 mb{};
	mb.sType         = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
	mb.srcStageMask  = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
	mb.srcAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
	mb.dstStageMask  = dstStage;
	mb.dstAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR;
	VkDependencyInfo di{};
	di.sType              = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
	di.memoryBarrierCount = 1;
	di.pMemoryBarriers    = &mb;
	vkCmdPipelineBarrier2(cmd, &di);
}
} // namespace

VkRayScene::~VkRayScene()
{
	Destroy();
}

bool VkRayScene::Init(VkContext &context)
{
	Destroy();
	if (!context.IsValid() || !context.RayQueryEnabled())
		return false;
	ctx = &context;
	const VkDevice dev = ctx->Device();

	VkPhysicalDeviceAccelerationStructurePropertiesKHR asProps{};
	asProps.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
	VkPhysicalDeviceProperties2 props2{};
	props2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
	props2.pNext = &asProps;
	vkGetPhysicalDeviceProperties2(ctx->PhysicalDevice(), &props2);
	scratchAlign = std::max<VkDeviceSize>(1, asProps.minAccelerationStructureScratchOffsetAlignment);

	VkDescriptorSetLayoutBinding b{};
	b.binding         = 0;
	b.descriptorType  = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
	b.descriptorCount = 1;
	b.stageFlags      = VK_SHADER_STAGE_FRAGMENT_BIT;
	VkDescriptorSetLayoutCreateInfo lci{};
	lci.sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
	lci.bindingCount = 1;
	lci.pBindings    = &b;

	VkDescriptorPoolSize ps{};
	ps.type            = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
	ps.descriptorCount = VkSwapchain::kMaxFramesInFlight;
	VkDescriptorPoolCreateInfo pci{};
	pci.sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
	pci.maxSets       = VkSwapchain::kMaxFramesInFlight;
	pci.poolSizeCount = 1;
	pci.pPoolSizes    = &ps;

	if (vkCreateDescriptorSetLayout(dev, &lci, nullptr, &setLayout) != VK_SUCCESS ||
	    vkCreateDescriptorPool(dev, &pci, nullptr, &pool) != VK_SUCCESS)
	{
		VkLogErr("VkRayScene: descriptor setup failed");
		Destroy();
		return false;
	}

	for (Frame &fr : frames) {
		VkDescriptorSetAllocateInfo ai{};
		ai.sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
		ai.descriptorPool     = pool;
		ai.descriptorSetCount = 1;
		ai.pSetLayouts        = &setLayout;
		if (vkAllocateDescriptorSets(dev, &ai, &fr.set) != VK_SUCCESS || !EnsureTlas(fr, 64)) {
			VkLogErr("VkRayScene: per-frame setup failed");
			Destroy();
			return false;
		}
	}

	VkLogAlw("Ray-traced sun shadows enabled (VK_KHR_ray_query)");
	return true;
}

void VkRayScene::Destroy()
{
	if (!ctx)
		return;
	const VkDevice dev = ctx->Device();
	vkDeviceWaitIdle(dev);

	for (Frame &fr : frames) {
		if (fr.tlas != VK_NULL_HANDLE)
			vkDestroyAccelerationStructureKHR(dev, fr.tlas, nullptr);
		DestroyBuf(fr.tlasStore);
		DestroyBuf(fr.instBuf);
		DestroyBuf(fr.scratch);
		for (Buf &b : fr.blasScratch)
			DestroyBuf(b);
		fr = Frame{};
	}
	for (auto &kv : blas) {
		if (kv.second.as != VK_NULL_HANDLE)
			vkDestroyAccelerationStructureKHR(dev, kv.second.as, nullptr);
		DestroyBuf(kv.second.store);
	}
	blas.clear();
	pending.clear();
	instances.clear();
	CollectGarbage(true);

	if (pool != VK_NULL_HANDLE)
		vkDestroyDescriptorPool(dev, pool, nullptr);
	if (setLayout != VK_NULL_HANDLE)
		vkDestroyDescriptorSetLayout(dev, setLayout, nullptr);
	pool = VK_NULL_HANDLE;
	setLayout = VK_NULL_HANDLE;
	ctx = nullptr;
}

bool VkRayScene::CreateBuf(Buf &out, VkDeviceSize size, VkBufferUsageFlags usage, bool hostVisible, VkDeviceSize align)
{
	DestroyBuf(out);
	VkBufferCreateInfo bci{};
	bci.sType       = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
	bci.size        = std::max<VkDeviceSize>(size, 16);
	bci.usage       = usage;
	bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

	VmaAllocationCreateInfo aci{};
	aci.usage = VMA_MEMORY_USAGE_AUTO;
	if (hostVisible)
		aci.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;

	VmaAllocationInfo info{};
	const VkResult res = (align > 1)
		? vmaCreateBufferWithAlignment(ctx->Allocator(), &bci, &aci, align, &out.buffer, &out.alloc, &info)
		: vmaCreateBuffer(ctx->Allocator(), &bci, &aci, &out.buffer, &out.alloc, &info);
	if (res != VK_SUCCESS) {
		out = Buf{};
		return false;
	}
	out.size   = bci.size;
	out.mapped = info.pMappedData;
	out.addr   = BufferAddress(ctx->Device(), out.buffer);
	return true;
}

void VkRayScene::DestroyBuf(Buf &b)
{
	if (ctx && b.buffer != VK_NULL_HANDLE)
		vmaDestroyBuffer(ctx->Allocator(), b.buffer, b.alloc);
	b = Buf{};
}

void VkRayScene::Retire(VkAccelerationStructureKHR as, Buf &buf)
{
	Retired r;
	r.as = as;
	r.buf = buf;
	r.frame = frameNo;
	retired.push_back(r);
	buf = Buf{};
}

void VkRayScene::CollectGarbage(bool all)
{
	if (!ctx)
		return;
	size_t keep = 0;
	for (size_t i = 0; i < retired.size(); ++i) {
		Retired &r = retired[i];
		if (all || frameNo >= r.frame + kRetireDelay) {
			if (r.as != VK_NULL_HANDLE)
				vkDestroyAccelerationStructureKHR(ctx->Device(), r.as, nullptr);
			DestroyBuf(r.buf);
		} else {
			retired[keep++] = r;
		}
	}
	retired.resize(keep);
}

void VkRayScene::BeginFrame(uint32_t frameIdx)
{
	if (!ctx || frameIdx >= frames.size())
		return;
	++frameNo;
	instances.clear();

	// The frame that used these scratch buffers has completed
	for (Buf &b : frames[frameIdx].blasScratch)
		DestroyBuf(b);
	frames[frameIdx].blasScratch.clear();

	// Drop structures whose geometry no longer exists
	if ((frameNo & 127u) == 0) {
		for (auto it = blas.begin(); it != blas.end();) {
			if (it->second.owner.expired()) {
				Retire(it->second.as, it->second.store);
				it = blas.erase(it);
			} else {
				++it;
			}
		}
	}
	CollectGarbage(false);
}

VkRayScene::Blas *VkRayScene::GetBlas(const std::shared_ptr<VkMesh::GroupGeom> &geom)
{
	const VkMesh::GroupGeom *key = geom.get();
	auto it = blas.find(key);
	if (it != blas.end()) {
		if (it->second.owner.lock() == geom)
			return &it->second;
		// Address reused by a new geometry
		Retire(it->second.as, it->second.store);
		pending.erase(std::remove(pending.begin(), pending.end(), key), pending.end());
		blas.erase(it);
	}

	if (geom->staticVb.buffer == VK_NULL_HANDLE || geom->staticIb.buffer == VK_NULL_HANDLE ||
	    !(geom->staticVb.usageFlags & VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR) ||
	    !(geom->staticIb.usageFlags & VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR))
	{
		return nullptr;
	}

	VkAccelerationStructureGeometryKHR g{};
	g.sType        = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
	g.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
	g.flags        = VK_GEOMETRY_OPAQUE_BIT_KHR;
	g.geometry.triangles.sType        = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
	g.geometry.triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
	g.geometry.triangles.vertexStride = sizeof(VkNMVERTEX);
	g.geometry.triangles.maxVertex    = uint32_t(geom->vtx.size() - 1);
	g.geometry.triangles.indexType    = VK_INDEX_TYPE_UINT16;

	VkAccelerationStructureBuildGeometryInfoKHR bi{};
	bi.sType         = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
	bi.type          = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
	bi.flags         = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
	bi.mode          = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
	bi.geometryCount = 1;
	bi.pGeometries   = &g;

	const uint32_t nTri = uint32_t(geom->idx.size() / 3);
	VkAccelerationStructureBuildSizesInfoKHR sizes{};
	sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
	vkGetAccelerationStructureBuildSizesKHR(ctx->Device(), VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, &nTri, &sizes);

	Blas rec;
	rec.owner = geom;
	if (!CreateBuf(rec.store, sizes.accelerationStructureSize, kAsStorage, false))
		return nullptr;

	VkAccelerationStructureCreateInfoKHR ci{};
	ci.sType  = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
	ci.buffer = rec.store.buffer;
	ci.size   = sizes.accelerationStructureSize;
	ci.type   = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
	if (vkCreateAccelerationStructureKHR(ctx->Device(), &ci, nullptr, &rec.as) != VK_SUCCESS) {
		DestroyBuf(rec.store);
		return nullptr;
	}
	VkAccelerationStructureDeviceAddressInfoKHR ai{};
	ai.sType                 = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR;
	ai.accelerationStructure = rec.as;
	rec.addr = vkGetAccelerationStructureDeviceAddressKHR(ctx->Device(), &ai);

	pending.push_back(key);
	return &blas.emplace(key, std::move(rec)).first->second;
}

void VkRayScene::AddInstance(const std::shared_ptr<VkMesh::GroupGeom> &geom, const oapi::FMATRIX4 &world)
{
	if (!ctx || !geom || geom->isDynamic || geom->vtx.empty() || geom->idx.size() < 3)
		return;
	Blas *b = GetBlas(geom);
	if (!b)
		return;

	VkAccelerationStructureInstanceKHR inst{};
	// FMATRIX4 uses row vectors (translation in the fourth row); Vulkan wants a 3x4 for column vectors
	for (int r = 0; r < 3; ++r)
		for (int c = 0; c < 4; ++c)
			inst.transform.matrix[r][c] = world.data[c * 4 + r];
	inst.instanceCustomIndex                    = 0;
	inst.mask                                   = 0xFF;
	inst.instanceShaderBindingTableRecordOffset = 0;
	inst.flags                                  = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
	inst.accelerationStructureReference         = b->addr;
	instances.push_back(inst);
}

bool VkRayScene::EnsureTlas(Frame &fr, uint32_t count)
{
	if (fr.tlas != VK_NULL_HANDLE && count <= fr.capacity)
		return true;

	const VkDevice dev = ctx->Device();
	const uint32_t cap = std::max<uint32_t>(64, count + count / 2);

	if (fr.tlas != VK_NULL_HANDLE)
		vkDestroyAccelerationStructureKHR(dev, fr.tlas, nullptr);
	fr.tlas = VK_NULL_HANDLE;
	fr.capacity = 0;

	VkAccelerationStructureGeometryKHR g{};
	g.sType        = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
	g.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
	g.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;

	VkAccelerationStructureBuildGeometryInfoKHR bi{};
	bi.sType         = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
	bi.type          = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
	bi.flags         = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR;
	bi.mode          = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
	bi.geometryCount = 1;
	bi.pGeometries   = &g;

	VkAccelerationStructureBuildSizesInfoKHR sizes{};
	sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
	vkGetAccelerationStructureBuildSizesKHR(dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, &cap, &sizes);

	if (!CreateBuf(fr.tlasStore, sizes.accelerationStructureSize, kAsStorage, false) ||
	    !CreateBuf(fr.scratch, sizes.buildScratchSize, kAsScratch, false, scratchAlign) ||
	    !CreateBuf(fr.instBuf, VkDeviceSize(cap) * sizeof(VkAccelerationStructureInstanceKHR), kAsInput, true, 16))
	{
		return false;
	}

	VkAccelerationStructureCreateInfoKHR ci{};
	ci.sType  = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
	ci.buffer = fr.tlasStore.buffer;
	ci.size   = sizes.accelerationStructureSize;
	ci.type   = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
	if (vkCreateAccelerationStructureKHR(dev, &ci, nullptr, &fr.tlas) != VK_SUCCESS)
		return false;
	fr.capacity = cap;

	VkWriteDescriptorSetAccelerationStructureKHR was{};
	was.sType                      = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR;
	was.accelerationStructureCount = 1;
	was.pAccelerationStructures    = &fr.tlas;
	VkWriteDescriptorSet w{};
	w.sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
	w.pNext           = &was;
	w.dstSet          = fr.set;
	w.dstBinding      = 0;
	w.descriptorCount = 1;
	w.descriptorType  = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
	vkUpdateDescriptorSets(dev, 1, &w, 0, nullptr);
	return true;
}

void VkRayScene::Build(VkCommandBuffer cmd, uint32_t frameIdx)
{
	if (!ctx || cmd == VK_NULL_HANDLE || frameIdx >= frames.size())
		return;
	Frame &fr = frames[frameIdx];
	const VkDevice dev = ctx->Device();

	// Bottom-level structures registered since the last build
	if (!pending.empty()) {
		for (const VkMesh::GroupGeom *key : pending) {
			auto it = blas.find(key);
			if (it == blas.end() || it->second.built)
				continue;
			std::shared_ptr<VkMesh::GroupGeom> geom = it->second.owner.lock();
			if (!geom)
				continue;

			VkAccelerationStructureGeometryKHR g{};
			g.sType        = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
			g.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
			g.flags        = VK_GEOMETRY_OPAQUE_BIT_KHR;
			g.geometry.triangles.sType        = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
			g.geometry.triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
			g.geometry.triangles.vertexData.deviceAddress = BufferAddress(dev, geom->staticVb.buffer);
			g.geometry.triangles.vertexStride = sizeof(VkNMVERTEX);
			g.geometry.triangles.maxVertex    = uint32_t(geom->vtx.size() - 1);
			g.geometry.triangles.indexType    = VK_INDEX_TYPE_UINT16;
			g.geometry.triangles.indexData.deviceAddress = BufferAddress(dev, geom->staticIb.buffer);

			VkAccelerationStructureBuildGeometryInfoKHR bi{};
			bi.sType         = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
			bi.type          = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
			bi.flags         = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
			bi.mode          = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
			bi.geometryCount = 1;
			bi.pGeometries   = &g;
			bi.dstAccelerationStructure = it->second.as;

			const uint32_t nTri = uint32_t(geom->idx.size() / 3);
			VkAccelerationStructureBuildSizesInfoKHR sizes{};
			sizes.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
			vkGetAccelerationStructureBuildSizesKHR(dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, &nTri, &sizes);

			Buf scratch;
			if (!CreateBuf(scratch, sizes.buildScratchSize, kAsScratch, false, scratchAlign))
				continue;
			bi.scratchData.deviceAddress = scratch.addr;
			fr.blasScratch.push_back(scratch);

			VkAccelerationStructureBuildRangeInfoKHR range{};
			range.primitiveCount = nTri;
			const VkAccelerationStructureBuildRangeInfoKHR *pRange = &range;
			vkCmdBuildAccelerationStructuresKHR(cmd, 1, &bi, &pRange);
			it->second.built = true;
		}
		pending.clear();
		AsBarrier(cmd, VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR);
	}

	// Instances whose bottom level could not be built must not be referenced
	const uint32_t count = uint32_t(instances.size());
	if (!EnsureTlas(fr, count))
		return;
	if (count)
		std::memcpy(fr.instBuf.mapped, instances.data(), size_t(count) * sizeof(VkAccelerationStructureInstanceKHR));

	VkAccelerationStructureGeometryKHR g{};
	g.sType        = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
	g.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
	g.geometry.instances.sType              = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
	g.geometry.instances.data.deviceAddress = fr.instBuf.addr;

	VkAccelerationStructureBuildGeometryInfoKHR bi{};
	bi.sType         = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
	bi.type          = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
	bi.flags         = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR;
	bi.mode          = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
	bi.geometryCount = 1;
	bi.pGeometries   = &g;
	bi.dstAccelerationStructure  = fr.tlas;
	bi.scratchData.deviceAddress = fr.scratch.addr;

	VkAccelerationStructureBuildRangeInfoKHR range{};
	range.primitiveCount = count;
	const VkAccelerationStructureBuildRangeInfoKHR *pRange = &range;
	vkCmdBuildAccelerationStructuresKHR(cmd, 1, &bi, &pRange);
	AsBarrier(cmd, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT);
}
