// ==============================================================
// VkSwapchain.h
// Swapchain, persistent scene target and 2-frames-in-flight loop
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// Licensed under the MIT License
// ==============================================================

#ifndef __VKCLIENT_VKSWAPCHAIN_H
#define __VKCLIENT_VKSWAPCHAIN_H

#include "VkAPI.h"
#include <chrono>
#include <vector>

class VkContext;

/**
 * \brief Manages the presentation swapchain, persistent offscreen scene color
 * target (`VK_IMAGE_USAGE_TRANSFER_SRC_BIT`), and 2-frames-in-flight command streams.
 */
class VkSwapchain {
public:
	static constexpr uint32_t kMaxFramesInFlight = 2;

	VkSwapchain() = default;
	~VkSwapchain();

	VkSwapchain(const VkSwapchain &) = delete;
	VkSwapchain &operator=(const VkSwapchain &) = delete;

	bool Create(VkContext &context, uint32_t width, uint32_t height, bool disableVSync);
	void Destroy();

	bool Recreate(uint32_t width, uint32_t height);

	bool BeginFrame(HWND hWnd);
	void ClearScene(const VkClearColorValue &clearColor);
	bool FillScene(const RECT *rect, DWORD col);
	bool BeginScenePass(
		bool clearColor,
		const VkClearColorValue &clearColorVal,
		bool clearDepth,
		float depthClearVal = 1.0f,
		bool withDepthAttachment = true,
		bool clearStencil = false,
		uint32_t stencilClearVal = 0);
	void EndScenePass();
	void ClearSceneDepth(float depth = 1.0f);
	bool BeginSceneOverlayPass();
	void EndSceneOverlayPass();
	void EndFrame();
	bool Present(HWND hWnd);

	bool IsValid() const { return swapchain.swapchain != VK_NULL_HANDLE; }
	bool IsFrameRecording() const { return frameRecording; }

	VkFormat SwapchainFormat() const { return swapchain.image_format; }
	VkExtent2D Extent() const { return swapchain.extent; }
	uint32_t ImageCount() const { return swapchain.image_count; }
	VkPresentModeKHR PresentMode() const { return swapchain.present_mode; }

	VkImage SceneImage() const { return sceneImage; }
	VkImageView SceneImageView() const { return sceneView; }
	VkFormat SceneFormat() const { return sceneFormat; }
	/// Format of the target the 3-D scene is drawn to: linear light, values above 1 allowed.
	VkFormat Scene3DFormat() const { return hdrFormat; }
	/// Map the HDR scene to the display target. Overlays and blits go on top of the result.
	void ResolveHdr();
	void SetExposure(float e) { exposure = e; }
	float Exposure() const { return exposure; }
	VkExtent2D SceneExtent() const { return sceneExtent; }
	VkImageLayout SceneLayout() const { return sceneLayout; }

	VkImage DepthImage() const { return depthImage; }
	VkImageView DepthImageView() const { return depthView; }
	VkFormat DepthFormat() const { return depthFormat; }
	VkImageLayout DepthLayout() const { return depthLayout; }
	bool DepthHasStencil() const { return depthFormat == VK_FORMAT_D24_UNORM_S8_UINT || depthFormat == VK_FORMAT_D32_SFLOAT_S8_UINT; }
	VkFormat SceneStencilFormat() const { return DepthHasStencil() ? depthFormat : VK_FORMAT_UNDEFINED; }

	VkCommandBuffer CurrentCommandBuffer() const { return frames[currentFrame].cmd; }
	uint32_t CurrentFrameIndex() const { return currentFrame; }

	VkCommandBuffer OffscreenCommandBuffer();
	VkCommandBuffer ActiveCommandBuffer() { return frameRecording ? frames[currentFrame].cmd : OffscreenCommandBuffer(); }
	uint32_t ActiveSlotIndex() const { return frameRecording ? currentFrame : (kMaxFramesInFlight + currentFrame); }
	uint64_t SlotGeneration(uint32_t slot) const { return (slot < kMaxFramesInFlight) ? frames[slot].generation : frames[slot - kMaxFramesInFlight].offscreenGeneration; }
	void DeferStagingFree(VkBuffer buf, VmaAllocation alloc);
	bool FlushOffscreenCommands();

	bool ReadbackSceneTarget(std::vector<uint8_t> &outBgra, uint32_t &outWidth, uint32_t &outHeight);

	void TransitionSceneLayout(
		VkCommandBuffer cmd,
		VkImageLayout newLayout,
		VkPipelineStageFlags2 srcStage,
		VkAccessFlags2 srcAccess,
		VkPipelineStageFlags2 dstStage,
		VkAccessFlags2 dstAccess);

	void TransitionDepthLayout(
		VkCommandBuffer cmd,
		VkImageLayout newLayout,
		VkPipelineStageFlags2 srcStage,
		VkAccessFlags2 srcAccess,
		VkPipelineStageFlags2 dstStage,
		VkAccessFlags2 dstAccess);

private:
	struct DeferredBuffer {
		VkBuffer buf = VK_NULL_HANDLE;
		VmaAllocation alloc = VK_NULL_HANDLE;
	};

	struct FrameSync {
		VkCommandPool cmdPool = VK_NULL_HANDLE;
		VkCommandBuffer cmd = VK_NULL_HANDLE;
		VkSemaphore imageAvailable = VK_NULL_HANDLE;
		VkFence inFlight = VK_NULL_HANDLE;
		uint64_t generation = 1;
		std::vector<DeferredBuffer> deferredStaging;

		VkCommandPool offscreenPool = VK_NULL_HANDLE;
		VkCommandBuffer cmdOffscreen = VK_NULL_HANDLE;
		uint64_t offscreenGeneration = 1;
		std::vector<DeferredBuffer> offscreenDeferredStaging;
		bool offscreenRecording = false;
		bool offscreenHasWork = false;
	};

	bool CreateSwapchainInternal(uint32_t width, uint32_t height);
	void DestroySwapchainInternal();

	bool CreateSceneTarget(uint32_t width, uint32_t height);
	void DestroySceneTarget();

	bool CreateFrameResources();
	void DestroyFrameResources();
	void DrainDeferredStaging(std::vector<DeferredBuffer> &buffers);

	VkContext *ctx = nullptr;
	bool noVSync = false;
	/// Frame interval enforced on the CPU when presentation itself does not wait for the display
	/// (non-blocking present mode chosen although vertical sync was requested); 0 = no pacing.
	double paceInterval = 0.0;
	std::chrono::steady_clock::time_point paceNext{};

	vkb::Swapchain swapchain;
	std::vector<VkImage> images;
	std::vector<VkImageView> imageViews;
	std::vector<VkSemaphore> renderFinishedSemaphores;

	VkImage sceneImage = VK_NULL_HANDLE;
	VkImageView sceneView = VK_NULL_HANDLE;
	VmaAllocation sceneAlloc = VK_NULL_HANDLE;
	VkFormat sceneFormat = VK_FORMAT_B8G8R8A8_UNORM;
	VkExtent2D sceneExtent{ 0, 0 };
	VkImageLayout sceneLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	// HDR scene target and the pass that maps it to sceneImage
	bool EnsureTonemapPipeline();
	void DestroyTonemap();
	VkImage hdrImage = VK_NULL_HANDLE;
	VkImageView hdrView = VK_NULL_HANDLE;
	VmaAllocation hdrAlloc = VK_NULL_HANDLE;
	VkFormat hdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
	VkImageLayout hdrLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	bool hdrPending = false;
	float exposure = 1.3f;
	VkSampler tmSampler = VK_NULL_HANDLE;
	VkDescriptorSetLayout tmSetLayout = VK_NULL_HANDLE;   ///< scene + glare
	VkDescriptorSetLayout srcSetLayout = VK_NULL_HANDLE;  ///< one source image
	VkDescriptorPool tmPool = VK_NULL_HANDLE;
	VkDescriptorSet tmSet = VK_NULL_HANDLE;
	VkPipelineLayout tmPipeLayout = VK_NULL_HANDLE;
	VkPipeline tmPipe = VK_NULL_HANDLE;

	// Glare chain: the scene at half size, quarter size, ... blurred back together
	static constexpr int kBloomLevels = 6;
	struct BloomLevel {
		VkImage image = VK_NULL_HANDLE;
		VkImageView view = VK_NULL_HANDLE;
		VmaAllocation alloc = VK_NULL_HANDLE;
		VkExtent2D extent{};
		VkDescriptorSet set = VK_NULL_HANDLE; ///< samples this level
	};
	BloomLevel bloom[kBloomLevels];
	int bloomCount = 0;
	VkDescriptorSet hdrSrcSet = VK_NULL_HANDLE; ///< samples the HDR scene
	VkPipelineLayout bloomPipeLayout = VK_NULL_HANDLE;
	VkPipeline bloomPipe = VK_NULL_HANDLE;    ///< replaces the target
	VkPipeline bloomAddPipe = VK_NULL_HANDLE; ///< adds to the target
	float bloomShare = 0.05f;
	void UpdateHdrDescriptors();
	void RenderBloom(VkCommandBuffer cmd);

	VkImage depthImage = VK_NULL_HANDLE;
	VkImageView depthView = VK_NULL_HANDLE;
	VmaAllocation depthAlloc = VK_NULL_HANDLE;
	VkFormat depthFormat = VK_FORMAT_D32_SFLOAT;
	VkImageLayout depthLayout = VK_IMAGE_LAYOUT_UNDEFINED;

	FrameSync frames[kMaxFramesInFlight]{};
	uint32_t currentFrame = 0;
	uint32_t currentImageIndex = 0;
	bool frameRecording = false;
	bool frameReadyToPresent = false;
	bool needsRecreate = false;

	VkFence offscreenFence = VK_NULL_HANDLE;
};

#endif // !__VKCLIENT_VKSWAPCHAIN_H
