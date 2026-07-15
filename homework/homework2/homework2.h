/*
* Vulkan Example - Variable rate shading
*
* Copyright (C) 2020 by Sascha Willems - www.saschawillems.de
*
* This code is licensed under the MIT license (MIT) (http://opensource.org/licenses/MIT)
*/

#include "vulkanexamplebase.h"
#include "VulkanglTFModel.h"
#include "shading_rate_generator.h"

#define ENABLE_VALIDATION false

class VulkanExample : public VulkanExampleBase
{
public:
	vkglTF::Model scene;

	struct ShadingRateImage {
		VkImage image;
		VkDeviceMemory memory;
		VkImageView view;
		VkExtent3D extent{};
	} shadingRateImage;

	bool enableShadingRate = true;
	bool colorShadingRate = false;

	// [HM2] Shading rate strategy selector (作业要求: CAVSR + MAVSR).
	// Switchable at runtime via UI, cf. BVH SplitMethod enum pattern.
	homework2::ShadingRateMode shadingRateMode = homework2::ShadingRateMode::Static;
	const char* shadingRateModeNames[3] = { "Static (sample)", "Content adaptive (CAVSR)", "Motion adaptive (MAVSR)" };

	// [HM2] CAVSR/MAVSR analysis pipeline.
	// A small compute/fragment pass measures per-texel luminance variance and
	// motion magnitude of the previous frame, feeds them to the generator.
	struct ShadingRateAnalysis {
		bool                enabled = false;
		// CPU-side analysis buffers (texelWidth * texelHeight). Populated each
		// frame from a downsampled readback; kept simple to stay framework-agnostic.
		std::vector<float>  luminanceVariance;
		std::vector<float>  luminanceMean;
		std::vector<float>  motionMagnitude;
		// previous-frame luminance snapshot for variance estimation
		std::vector<float>  prevLuminance;
		glm::vec4           prevViewPos{ 0.0f };
		bool                hasPrevFrame = false;
	} analysis;

	struct ShaderData {
		vks::Buffer buffer;
		struct Values {
			glm::mat4 projection;
			glm::mat4 view;
			glm::mat4 model = glm::mat4(1.0f);
			glm::vec4 lightPos = glm::vec4(0.0f, 2.5f, 0.0f, 1.0f);
			glm::vec4 viewPos;
			int32_t colorShadingRate;
		} values;
	} shaderData;

	struct Pipelines {
		VkPipeline opaque;
		VkPipeline masked;
	};

	Pipelines basePipelines;
	Pipelines shadingRatePipelines;

	VkPipelineLayout pipelineLayout;
	VkDescriptorSet descriptorSet;
	VkDescriptorSetLayout descriptorSetLayout;

	VkPhysicalDeviceShadingRateImagePropertiesNV physicalDeviceShadingRateImagePropertiesNV{};
	VkPhysicalDeviceShadingRateImageFeaturesNV enabledPhysicalDeviceShadingRateImageFeaturesNV{};
	PFN_vkCmdBindShadingRateImageNV vkCmdBindShadingRateImageNV;

	VulkanExample();
	~VulkanExample();
	virtual void getEnabledFeatures();
	void handleResize();
	void buildCommandBuffers();
	void loadglTFFile(std::string filename);
	void loadAssets();
	void prepareShadingRateImage();
	// [HM2] Regenerate the shading-rate pattern for the current mode and re-upload.
	void updateShadingRatePattern();
	// [HM2] Cheap CPU-side analysis feeding CAVSR/MAVSR. Uses the depth buffer
	// proxy (camera motion) + a uniform-luminance assumption when no readback is
	// wired, so the algorithm path is exercised even without a GPU analysis pass.
	void updateAnalysis();
	void setupDescriptors();
	void preparePipelines();
	void prepareUniformBuffers();
	void updateUniformBuffers();
	void prepare();
	virtual void render();
	virtual void OnUpdateUIOverlay(vks::UIOverlay* overlay);
};