/*
* PostProcessPass — optional independent HDR tone-mapping render pass for HM1.
*
* Design goal (作业与效果分离 / 进阶要求独立实现):
*   The base HM1 implementation applies ACES tone mapping directly inside the
*   scene fragment shader (mesh.frag). The homework's *advanced* requirement
*   asks for a separate render pass:
*
*     Pass 1 (scene): render the glTF scene into an HDR offscreen color image
*     Pass 2 (post):  full-screen triangle sampling the HDR image, applying
*                     ACES tone map + gamma, writing to the swapchain image
*
*   To keep the base path intact and let the two approaches coexist, this
*   component is toggled by a ToneMapMode enum (cf. BVH SplitMethod):
*     InShader  — original: tonemap in mesh.frag (default, base requirement)
*     Separate  — advanced: independent post pass implemented here
*
*   The VulkanExample class owns one PostProcessPass instance and decides per
*   frame which path to record. Switching is a UI checkbox, no recompile.
*/
#pragma once

#include <vulkan/vulkan.h>
#include <string>

namespace homework1 {

enum class ToneMapMode {
    InShader,  // base: ACES inside mesh.frag
    Separate,  // advanced: independent post-process render pass
};

struct PostProcessResources {
    bool                prepared = false;
    VkRenderPass        renderPass     = VK_NULL_HANDLE;
    VkFramebuffer       framebuffer    = VK_NULL_HANDLE;  // per swapchain image
    VkFormat            colorFormat    = VK_FORMAT_R16G16B16A16_SFLOAT; // HDR
    VkImage             colorImage     = VK_NULL_HANDLE;
    VkDeviceMemory      colorMemory    = VK_NULL_HANDLE;
    VkImageView         colorView      = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool    descriptorPool = VK_NULL_HANDLE;
    VkDescriptorSet     descriptorSet  = VK_NULL_HANDLE;
    VkPipelineLayout    pipelineLayout = VK_NULL_HANDLE;
    VkPipeline          pipeline       = VK_NULL_HANDLE;
    VkSampler           sampler        = VK_NULL_HANDLE;
};

// Forward-declared callbacks — the example fills these in so the module stays
// free of framework headers. Kept minimal on purpose.
//
// createColorAttachment(device, physDevice, format, extent, out) -> VkResult
// buildShaderStages(device, shadersPath, &vertStage, &fragStage)
//
// The actual Vulkan plumbing lives in homework1.cpp::preparePostProcess(); this
// header only declares the shared state + enum so the example can reference it.

} // namespace homework1
