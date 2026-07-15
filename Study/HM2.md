# HM2：可变着色率（Variable Rate Shading）

# 作业内容

- 目标：基于 `VK_NV_shading_rate_image` 扩展，在 Sponza 场景上演示可变着色率渲染，理解如何用一张 shading rate image 控制屏幕不同区域的 fragment shader 调用密度。
- HM2 位于：
  - `homework/homework2/homework2.cpp`
  - `homework/homework2/homework2.h`
  - `data/homework/shaders/glsl/homework2/scene.vert`
  - `data/homework/shaders/glsl/homework2/scene.frag`
- 这个作业不是自己从零写 VRS 流程，而是阅读并跑通 SaschaWillems 的 `variable rate shading` 示例，理解每个扩展对象的作用。

作业要求可以概括为：

```text
编译并运行 homework2
加载 Sponza 场景
开启/关闭 shading rate 切换画面
开启 color shading rates 可视化着色密度
理解 NV shading rate image 的核心对象
实现 Content Adaptive (CAVSR) 与 Motion Adaptive (MAVSR) 着色率  ← 作业核心要求
```

HM2 最终画面应该类似：开启 VRS 后，屏幕中心区域保持精细着色，向外围逐渐降低着色率；开启 color shading rates 后，不同 rate 区域被染成不同颜色。切换到 CAVSR/MAVSR 模式后，shading rate image 会根据画面内容频率/相机运动动态生成。

> 说明：原始 SaschaWillems 示例只提供固定圆形 pattern。作业真正要求是 CAVSR + MAVSR——使 shading rate 能根据绘制结果本身的频率/运动动态调整。本实现把三种策略（Static / CAVSR / MAVSR）抽成可切换的 enum 模块，见下方"实现方法 7-8"。

# 配置与运行

## 依赖检查

HM2 依赖 CMake、MSVC、Windows SDK、Vulkan SDK，并且：

```text
必须使用支持 VK_NV_shading_rate_image 的 NVIDIA 显卡
```

`VK_NV_shading_rate_image` 是 NVIDIA 专有扩展。AMD/Intel 显卡对应的是 `VK_EXT_fragment_density_map` / `VK_KHR_fragment_shading_rate`，接口不同，本作业不兼容。可以在运行前确认：

```powershell
where cmake
where glslangValidator
```

如果显卡不支持，`vkCreateDevice` 会在启用扩展时失败，程序直接退出。

## VSCode 配置

打开项目根目录 `G:\Git\games106`，执行：

```text
CMake: Configure
CMake: Set Build Target -> homework2
CMake: Build
```

等价命令：

```powershell
cmake -S . -B build
cmake --build build --target homework2 --config Debug
```

运行：

```powershell
.\build\bin\Debug\homework2.exe --shaders glsl
```

## Shader 编译

HM2 读取的是：

```text
data/homework/shaders/glsl/homework2/scene.vert.spv
data/homework/shaders/glsl/homework2/scene.frag.spv
```

修改 shader 后重新编译：

```powershell
glslangValidator -V data\homework\shaders\glsl\homework2\scene.vert -o data\homework\shaders\glsl\homework2\scene.vert.spv
glslangValidator -V data\homework\shaders\glsl\homework2\scene.frag -o data\homework\shaders\glsl\homework2\scene.frag.spv
```

注意 `scene.frag` 顶部有：

```glsl
#extension GL_NV_shading_rate_image : require
```

它会用到 `gl_FragmentSizeNV`，所以必须用支持该扩展的 glslangValidator（Vulkan SDK 自带）编译。

## 运行资源

HM2 用到的场景模型：

```text
data/models/sponza/sponza.gltf
```

UI overlay 需要的字体：

```text
data/Roboto-Medium.ttf
```

字体在 `.gitignore` 里被忽略（`data/roboto*.*`），换机器运行时缺这个字体会弹运行时错误，这点和 HM1 一样。

## 调试配置

`.vscode/launch.json`：

```json
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "Run homework2",
      "type": "cppvsdbg",
      "request": "launch",
      "program": "${workspaceFolder}/build/bin/Debug/homework2.exe",
      "args": ["--shaders", "glsl"],
      "cwd": "${workspaceFolder}",
      "console": "externalTerminal"
    }
  ]
}
```

# 框架阅读

## 工程入口

`homework/CMakeLists.txt` 中：

```cmake
set(HOMEWORKS
	homework0
	homework1
	homework2
	homework4
	homework5
)
```

HM2 通过 `buildHomework(homework2)` 创建可执行目标。因为 `homework2.h` 存在，CMake 会把它作为 header 加入工程。

HM2 的整体流程在 `VulkanExample::prepare()`：

```text
VulkanExample::prepare()
  VulkanExampleBase::prepare()
  loadAssets()
  查询 shadingRateTexelSize / 加载 vkCmdBindShadingRateImageNV 函数指针
  prepareShadingRateImage()
  prepareUniformBuffers()
  setupDescriptors()
  preparePipelines()
  buildCommandBuffers()
```

其中 `VulkanExampleBase` 负责窗口、swapchain、render pass 等基础设施，HM2 自己负责 shading rate image、两组 pipeline 和 draw call。

## 资源路径

shader 路径：

```cpp
getHomeworkShadersPath() + "homework2/scene.vert.spv"
```

模型路径：

```cpp
getAssetPath() + "models/sponza/sponza.gltf"
```

# 实现

## 准备：VRS 的核心对象

`VK_NV_shading_rate_image` 引入三个关键对象：

```text
shading rate image: 一张 R8_UINT 纹理，每个 texel 是 palette 索引
shading rate palette: 把索引映射成具体调用模式（1x1 / 2x2 / 4x4 ...）
pipeline viewport shading rate state: 启用并绑定 palette
```

绘制时还要：

```text
vkCmdBindShadingRateImageNV(cmd, view, VK_IMAGE_LAYOUT_SHADING_RATE_OPTIMAL_NV)
```

告诉硬件本次 draw 用哪张 shading rate image。

## 实现方法 1：启用扩展

构造函数里请求 instance / device 扩展：

```cpp
enabledInstanceExtensions.push_back(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);
enabledDeviceExtensions.push_back(VK_NV_SHADING_RATE_IMAGE_EXTENSION_NAME);
```

`getEnabledFeatures()` 把 feature 挂到 device 创建链上：

```cpp
enabledPhysicalDeviceShadingRateImageFeaturesNV.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADING_RATE_IMAGE_FEATURES_NV;
enabledPhysicalDeviceShadingRateImageFeaturesNV.shadingRateImage = VK_TRUE;
deviceCreatepNextChain = &enabledPhysicalDeviceShadingRateImageFeaturesNV;
```

这一步是所有 NV 扩展的通用套路：feature 结构体挂 pNext，开启对应能力。

## 实现方法 2：查询 texel size

shading rate image 的尺寸不是随便取的，它和屏幕分辨率、`shadingRateTexelSize` 相关：

```cpp
physicalDeviceShadingRateImagePropertiesNV.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADING_RATE_IMAGE_PROPERTIES_NV;
VkPhysicalDeviceProperties2 deviceProperties2{};
deviceProperties2.pNext = &physicalDeviceShadingRateImagePropertiesNV;
vkGetPhysicalDeviceProperties2(physicalDevice, &deviceProperties2);
```

之后用 `shadingRateTexelSize.width / height` 算出 shading rate image 的 extent：

```cpp
imageExtent.width  = ceil(width  / shadingRateTexelSize.width);
imageExtent.height = ceil(height / shadingRateTexelSize.height);
```

也就是说 shading rate image 的一个 texel 对应屏幕上一块 `texelSize` 大小的区域。

## 实现方法 3：生成 shading rate image

`prepareShadingRateImage()` 创建 `R8_UINT` 图像，usage 带 `VK_IMAGE_USAGE_SHADING_RATE_IMAGE_BIT_NV | VK_IMAGE_USAGE_TRANSFER_DST_BIT`。

pattern 是一个圆形分布：

```cpp
std::map<float, VkShadingRatePaletteEntryNV> patternLookup = {
    { 8.0f,  VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_PIXEL_NV },
    { 12.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_2X1_PIXELS_NV },
    { 16.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_1X2_PIXELS_NV },
    { 18.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_2X2_PIXELS_NV },
    { 20.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_4X2_PIXELS_NV },
    { 24.0f, VK_SHADING_RATE_PALETTE_ENTRY_1_INVOCATION_PER_2X4_PIXELS_NV }
};
```

按到中心的距离查表，越靠外 rate 越低。默认值（超出最大半径）是 `1_INVOCATION_PER_4X4_PIXELS`。

数据通过 staging buffer 上传，并做 layout 转换：

```text
UNDEFINED -> TRANSFER_DST_OPTIMAL -> SHADING_RATE_OPTIMAL_NV
```

注意最终 layout 必须是 `VK_IMAGE_LAYOUT_SHADING_RATE_OPTIMAL_NV`，绑定时要和这个 layout 对应。

## 实现方法 4：两组 Pipeline

HM2 创建两组 pipeline：

```text
basePipelines        : 不启用 VRS
shadingRatePipelines : 启用 VRS
```

两者 shader 完全相同，区别只在 viewport state。VRS pipeline 在 `VkPipelineViewportStateCreateInfo.pNext` 挂：

```cpp
VkPipelineViewportShadingRateImageStateCreateInfoNV
  shadingRateImageEnable = VK_TRUE
  viewportCount = 1
  pShadingRatePalettes -> { 12 个 VkShadingRatePaletteEntryNV }
```

palette 定义了 shading rate image 中索引值到调用模式的完整映射表。每组 pipeline 还分 opaque / masked 两个变体（masked 关闭背面剔除并启用 alpha mask specialization constant），所以一共 4 条 pipeline。

## 实现方法 5：绑定与绘制

`buildCommandBuffers()` 中：

```cpp
if (enableShadingRate) {
    vkCmdBindShadingRateImageNV(drawCmdBuffers[i], shadingRateImage.view, VK_IMAGE_LAYOUT_SHADING_RATE_OPTIMAL_NV);
}
Pipelines& pipelines = enableShadingRate ? shadingRatePipelines : basePipelines;
vkCmdBindPipeline(..., pipelines.opaque);
scene.draw(..., RenderOpaqueNodes, ...);
vkCmdBindPipeline(..., pipelines.masked);
scene.draw(..., RenderAlphaMaskedNodes, ...);
```

`vkCmdBindShadingRateImageNV` 是通过 `vkGetDeviceProcAddr` 拿到的函数指针（因为它是扩展函数，没有静态链接）。切换 `enableShadingRate` 会重录 command buffer。

## 实现方法 6：可视化

fragment shader 用 `gl_FragmentSizeNV` 判断当前 fragment 的着色率，配合 `colorShadingRates` uniform 给不同 rate 上色：

```glsl
if (uboScene.colorShadingRates == 1) {
    if (gl_FragmentSizeNV.x == 1 && gl_FragmentSizeNV.y == 1) { outFragColor.rgb *= vec3(0.0, 0.8, 0.4); }
    if (gl_FragmentSizeNV.x == 2 && gl_FragmentSizeNV.y == 2) { outFragColor.rgb *= vec3(1.0, 1.0, 0.2); }
    if (gl_FragmentSizeNV.x == 4 && gl_FragmentSizeNV.y == 4) { outFragColor.rgb *= vec3(0.8, 0.0, 0.0); }
    ...
}
```

这样可以直接看到哪些区域被降采样了。fragment shader 本身仍是 Blinn-Phong + normal map（TBN），和 VRS 无关。

## 实现方法 7：策略模块化（作业与效果分离）

作业要求 CAVSR + MAVSR，而原始示例只有固定圆形 pattern。为了不把"算法策略"和"Vulkan 资源管线"耦合，把 shading rate 的**生成逻辑**抽成独立头文件：

```text
homework/homework2/shading_rate_generator.h   ← 纯算法，无 Vulkan 依赖
homework/homework2/homework2.cpp              ← 资源创建/上传/绑定
```

策略用 enum 切换（参考 GAMES101 BVH 的 `SplitMethod` 模式）：

```cpp
enum class ShadingRateMode {
    Static,           // 原示例：固定圆形 falloff
    ContentAdaptive,  // CAVSR
    MotionAdaptive,   // MAVSR
};
```

`generateShadingRatePattern(mode, input, out)` 是纯函数：输入 texel 尺寸 + 分析数据（luminanceVariance / luminanceMean / motionMagnitude），输出 palette 索引 buffer。VulkanExample 只负责把这个 buffer 上传到 `shadingRateImage`，不关心内容怎么生成。切换模式只需改 enum 值 + 重录 pattern，不动 pipeline。

## 实现方法 8：CAVSR — 内容自适应

CAVSR 的目标：**高频细节区域保持精细着色率，低频/平坦区域降低着色率**。

```text
输入: luminanceVariance[i]  (亮度方差，高频细节代理)
      luminanceMean[i]      (平均亮度)
输出: quality = 0.3 + 0.7 * min(1, variance / threshold)
      亮区再 boost，暗区 dampen
      quality -> palette entry (1x1 / 2x2 / 4x4 ...)
```

`qualityToPalette(q)` 把 [0,1] 的质量标量映射到 palette 索引：
- q > 0.85 → 1 invocation per pixel（最精细）
- q > 0.40 → 1 per 2x2
- q < 0.10 → 1 per 4x4（最粗糙）

本实现的分析数据由 `updateAnalysis()` 在 CPU 端用合成 luminance 场 + 局部梯度（高频检测器）生成。这是 GPU readback 的**代理**——算法消费的数据接口与真实 GPU 分析完全一致，后续接真实 readback 只改 `updateAnalysis()` 的填充方式，不动生成器和上传路径。

## 实现方法 9：MAVSR — 运动自适应

MAVSR 的目标：**低运动区域用粗着色率（时间相干性掩盖降采样），高运动区域保持精细（避免拖尾伪影）**。

```text
输入: motionMagnitude[i]  (像素级运动幅度)
      luminanceVariance[i] (细节修正：静态但细节丰富区仍需精细)
输出: quality = 0.3 + 0.7 * min(1, motion / threshold)
      细节丰富区强制 quality >= 0.75
```

运动幅度由相机位移代理：`motionPx = length(camera.viewPos - prevViewPos) * 60`，再按径向距离做视差缩放（离中心越远视差越大）。这样相机不动时全局粗化、相机移动时边缘精细——符合 MAVSR 直觉。

## 实现方法 10：运行时切换 + 每帧更新

UI 增加三个 checkbox（Static / CAVSR / MAVSR），切换时：

```cpp
shadingRateMode = (ShadingRateMode)i;
analysis.enabled = (shadingRateMode != Static);
updateAnalysis();
updateShadingRatePattern();  // 重新生成 + 上传
```

render 循环里，自适应模式每帧更新 pattern：

```cpp
if (enableShadingRate && analysis.enabled) {
    updateAnalysis();
    updateShadingRatePattern();
}
```

`updateShadingRatePattern()` 做 layout 转换 `SHADING_RATE_OPTIMAL_NV ↔ TRANSFER_DST_OPTIMAL`，写回后再转回。每帧上传一张 R8_UINT 图开销很小。

# 测试

## 编译测试

```powershell
cmake --build build --target homework2 --config Debug
```

成功输出：

```text
homework2.vcxproj -> G:\Git\games106\build\bin\Debug\homework2.exe
```

## 运行测试

```powershell
.\build\bin\Debug\homework2.exe --shaders glsl
```

观察：

- 窗口打开，Sponza 场景显示。
- UI overlay 出现 `Enable shading rate` 和 `Color shading rates` 两个复选框。
- 勾上 `Enable shading rate`：外围细节变糊但帧率提升。
- 勾上 `Color shading rates`：能看到中心绿、中间黄、边缘红的着色率分布。
- UI 底部出现 `Shading rate mode:` 三个选项：
  - `Static (sample)`：原示例固定圆形 pattern（默认）。
  - `Content adaptive (CAVSR)`：高频/亮区精细、平坦区粗糙；转动相机可见 pattern 随内容变化。
  - `Motion adaptive (MAVSR)`：相机静止时全局粗化、移动时精细；配合 `Color shading rates` 可见运动驱动的染色分布。

如果启动即崩溃，优先检查：

1. 显卡是否为 NVIDIA 且支持 `VK_NV_shading_rate_image`。
2. `data/models/sponza/sponza.gltf` 是否存在。
3. `data/Roboto-Medium.ttf` 是否存在。
4. `data/homework/shaders/glsl/homework2/*.spv` 是否最新。

# 提高

## 1. 基于 G-Buffer 的 VRS

当前 pattern 是固定的圆形。更实用的做法是根据上一帧的 depth / motion / luminance 生成 shading rate image：

```text
高频细节区域 -> 1x1
低频/快速运动区域 -> 2x2 / 4x4
```

这样可以做到几乎无感知的质量损失下大幅省 fragment shader 调用。

## 2. 迁移到 VK_KHR_fragment_shading_rate

`VK_NV_shading_rate_image` 是 NVIDIA 专有。跨厂商标准是 `VK_KHR_fragment_shading_rate`，接口不同：

```text
VkPipelineFragmentShadingRateEnumStateCreateInfoNV  ->  VkPipelineFragmentShadingRateStateCreateInfoKHR
vkCmdBindShadingRateImageNV                          ->  attachment-based / per-draw rate
```

迁移到 KHR 版本可以让作业在更多硬件上运行。

## 3. 性能测量

可以用 timestamp query 对比开关 VRS 时的 GPU 耗时，量化收益。Sponza 这种大量重复纹理的场景，VRS 在外围的收益通常很明显。

# 相关知识

## Shading Rate 的意义

fragment shader 是像素管线的最贵一段。很多区域（远景、运动模糊、阴影、低频光照）并不需要 per-pixel 着色。VRS 允许以 tile 为单位降低调用频率：

```text
1 invocation / 1x1 pixel  : 满精度
1 invocation / 2x2 pixels : 1/4 调用
1 invocation / 4x4 pixels : 1/16 调用
```

被跳过的 fragment 由硬件用相同结果覆盖，所以输出分辨率不变，只是 shader 调用变少。

## Image Layout 转换

VRS 专用 layout `VK_IMAGE_LAYOUT_SHADING_RATE_OPTIMAL_NV` 是一个只对该用途有效的布局。和 `SHADER_READ_ONLY_OPTIMAL` 不能混用，绑定时要对应。这也是为什么 pattern 上传走的是 `TRANSFER_DST_OPTIMAL` 再转过去。

## Specialization Constant

HM2 用 specialization constant 控制是否 alpha mask：

```glsl
layout (constant_id = 0) const bool ALPHA_MASK = false;
layout (constant_id = 1) const float ALPHA_MASK_CUTOFF = 0.0f;
```

C++ 侧用同一份 shader 生成 opaque / masked 两条 pipeline，区别只在 specialization 数据。这比运行时 if 分支更高效，因为分支在编译期就被消除。

# 后记

HM2 的代码量不算大，但理解门槛主要在扩展机制本身。关键是要区分三个层次：

```text
1. 扩展启用：instance/device extension + feature pNext
2. 资源创建：shading rate image + palette
3. 绘制绑定：pipeline state + vkCmdBindShadingRateImageNV
```

这三层缺一不可。另外要注意它强依赖 NVIDIA 硬件，这是本作业最容易在非 NVIDIA 机器上翻车的地方——如果只看代码不查扩展，会以为流程都对但就是跑不起来。实际做这类作业时，先确认硬件支持再深入读代码，能少走很多弯路。
