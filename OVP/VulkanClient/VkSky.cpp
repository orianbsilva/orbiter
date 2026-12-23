// Copyright (c) Martin Schweiger
// Licensed under the MIT License

// ==============================================================
// VkSky.cpp
// Sky pass: sunlight scattered by the atmosphere of the body the camera is at
// Part of the ORBITER VISUALISATION PROJECT (OVP) - VulkanClient
// ==============================================================

#include "VkSky.h"
#include "VkContext.h"
#include "VkSwapchain.h"
#include "VkLog.h"
#include "Shaders/TonemapVertSpv.h"
#include "Shaders/SkyFragSpv.h"

bool VkSky::Init(VkContext &context, VkSwapchain &swap)
{
	ctx = &context;
	const VkDevice dev = ctx->Device();

	VkPushConstantRange pcr{ VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(VkSkyPC) };
	VkPipelineLayoutCreateInfo plci{};
	plci.sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	plci.pushConstantRangeCount = 1;
	plci.pPushConstantRanges    = &pcr;
	if (vkCreatePipelineLayout(dev, &plci, nullptr, &layout) != VK_SUCCESS)
		return false;

	auto makeModule = [&](const uint32_t *code, size_t bytes) {
		VkShaderModuleCreateInfo smci{};
		smci.sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
		smci.codeSize = bytes;
		smci.pCode    = code;
		VkShaderModule m = VK_NULL_HANDLE;
		vkCreateShaderModule(dev, &smci, nullptr, &m);
		return m;
	};
	VkShaderModule vs = makeModule(g_TonemapVertSpv, sizeof(g_TonemapVertSpv));
	VkShaderModule fs = makeModule(g_SkyFragSpv, sizeof(g_SkyFragSpv));

	VkPipelineShaderStageCreateInfo stages[2]{};
	stages[0].sType = stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;   stages[0].module = vs; stages[0].pName = "main";
	stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = fs; stages[1].pName = "main";

	VkPipelineVertexInputStateCreateInfo vi{};
	vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
	VkPipelineInputAssemblyStateCreateInfo ia{};
	ia.sType    = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
	ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
	VkPipelineViewportStateCreateInfo vp{};
	vp.sType         = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
	vp.viewportCount = 1;
	vp.scissorCount  = 1;
	VkPipelineRasterizationStateCreateInfo rs{};
	rs.sType       = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
	rs.polygonMode = VK_POLYGON_MODE_FILL;
	rs.cullMode    = VK_CULL_MODE_NONE;
	rs.lineWidth   = 1.0f;
	VkPipelineMultisampleStateCreateInfo ms{};
	ms.sType                = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
	ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
	VkPipelineDepthStencilStateCreateInfo ds{};
	ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;

	// result = scattered light + background * transmittance (in alpha)
	VkPipelineColorBlendAttachmentState cba{};
	cba.blendEnable         = VK_TRUE;
	cba.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
	cba.dstColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
	cba.colorBlendOp        = VK_BLEND_OP_ADD;
	cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
	cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
	cba.alphaBlendOp        = VK_BLEND_OP_ADD;
	cba.colorWriteMask      = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
	VkPipelineColorBlendStateCreateInfo cb{};
	cb.sType           = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
	cb.attachmentCount = 1;
	cb.pAttachments    = &cba;

	const VkDynamicState dynStates[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dyn{};
	dyn.sType             = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
	dyn.dynamicStateCount = 2;
	dyn.pDynamicStates    = dynStates;

	const VkFormat colorFmt = swap.Scene3DFormat();
	VkPipelineRenderingCreateInfo rci{};
	rci.sType                   = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
	rci.colorAttachmentCount    = 1;
	rci.pColorAttachmentFormats = &colorFmt;
	rci.depthAttachmentFormat   = swap.DepthFormat();
	rci.stencilAttachmentFormat = swap.SceneStencilFormat();

	VkGraphicsPipelineCreateInfo gp{};
	gp.sType               = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
	gp.pNext               = &rci;
	gp.stageCount          = 2;
	gp.pStages             = stages;
	gp.pVertexInputState   = &vi;
	gp.pInputAssemblyState = &ia;
	gp.pViewportState      = &vp;
	gp.pRasterizationState = &rs;
	gp.pMultisampleState   = &ms;
	gp.pDepthStencilState  = &ds;
	gp.pColorBlendState    = &cb;
	gp.pDynamicState       = &dyn;
	gp.layout              = layout;
	const bool ok = vs && fs &&
		vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gp, nullptr, &pipe) == VK_SUCCESS;
	if (vs) vkDestroyShaderModule(dev, vs, nullptr);
	if (fs) vkDestroyShaderModule(dev, fs, nullptr);
	if (!ok)
		VkLogErr("VkSky: pipeline creation failed");
	return ok;
}

void VkSky::Destroy()
{
	if (!ctx || ctx->Device() == VK_NULL_HANDLE)
		return;
	if (pipe != VK_NULL_HANDLE)   vkDestroyPipeline(ctx->Device(), pipe, nullptr);
	if (layout != VK_NULL_HANDLE) vkDestroyPipelineLayout(ctx->Device(), layout, nullptr);
	pipe = VK_NULL_HANDLE;
	layout = VK_NULL_HANDLE;
}

void VkSky::Render(VkCommandBuffer cmd, const VkSkyPC &pc)
{
	if (pipe == VK_NULL_HANDLE)
		return;
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe);
	vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(VkSkyPC), &pc);
	vkCmdDraw(cmd, 3, 1, 0, 0);
}
