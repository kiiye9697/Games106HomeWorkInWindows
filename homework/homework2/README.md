# Homework2: Variable Rate Shading

## 编译运行

本工程使用 CMake 生成平台工程，资源路径通过 `VK_EXAMPLE_DATA_DIR` 指向仓库的 `data/` 目录。

Windows 示例：

```powershell
cmake -S . -B build
cmake --build build --target homework2 --config Debug
.\build\bin\Debug\homework2.exe
```

shader 是离线编译的 SPIR-V。修改 GLSL 后需要重新生成对应的 `.spv`：

```powershell
glslangValidator -V data\homework\shaders\glsl\homework2\scene.vert -o data\homework\shaders\glsl\homework2\scene.vert.spv
glslangValidator -V data\homework\shaders\glsl\homework2\scene.frag -o data\homework\shaders\glsl\homework2\scene.frag.spv
```

## 要求

1. 理解并运行 VK_NV_shading_rate_image 扩展下的可变着色率渲染。
2. 加载并显示 `data/models/sponza/sponza.gltf` 场景。
3. 生成一张 shading rate image，按空间位置控制每个区域的着色调用密度。
4. 提供开关在 base pipeline 与 shading rate pipeline 之间切换，并能可视化不同 shading rate。

## 思路

作业基于 SaschaWillems 的 `variable rate shading` 示例。核心是利用 NVIDIA 的 `VK_NV_shading_rate_image` 扩展，在光栅化阶段按一张 `R8_UINT` 的图像决定每个 tile 的 fragment shader 调用频率。

1. 启用 `VK_NV_SHADING_RATE_IMAGE_EXTENSION_NAME`，并在 device 创建链上挂 `VkPhysicalDeviceShadingRateImageFeaturesNV`。
2. 查询 `VkPhysicalDeviceShadingRateImagePropertiesNV.shadingRateTexelSize`，据此计算 shading rate image 的尺寸。
3. 生成一张圆形分布的 pattern：中心 1 invocation per pixel，向外逐渐降到 1 invocation per 4x4 pixels。
4. 创建两组 pipeline：`basePipelines`（关闭 VRS）和 `shadingRatePipelines`（在 viewport state 上挂 `VkPipelineViewportShadingRateImageStateCreateInfoNV` 并提供 palette）。
5. 录制 command buffer 时通过 `vkCmdBindShadingRateImageNV` 绑定 shading rate image。
6. fragment shader 中用 `gl_FragmentSizeNV` 区分当前着色率，配合 `colorShadingRate` 开关做可视化着色。

## 要点

### Shading Rate Image

shading rate image 是一张单通道 8-bit 整数纹理，每个 texel 对应屏幕上一块 `shadingRateTexelSize` 大小的区域，其值是 palette 的索引。`prepareShadingRateImage()` 按到中心的距离查表写入对应 palette entry，得到一个中心精细、边缘粗糙的圆形分布。

### Pipeline 与 Palette

VRS pipeline 在 `VkPipelineViewportStateCreateInfo` 的 `pNext` 上挂：

```cpp
VkPipelineViewportShadingRateImageStateCreateInfoNV
  shadingRateImageEnable = VK_TRUE
  pShadingRatePalettes -> { 12 个 VkShadingRatePaletteEntryNV }
```

palette 把 shading rate image 中的索引值映射成具体的 `1x1 / 2x1 / 1x2 / 2x2 / 4x2 / 2x4 / 4x4` 等调用模式。

### 可视化

fragment shader 开启 `colorShadingRates` 时根据 `gl_FragmentSizeNV` 给不同 rate 上色：1x1 偏绿、2x2 偏黄、4x4 偏红，方便直观对比 VRS 开关前后的着色密度变化。

### 硬件限制

`VK_NV_shading_rate_image` 是 NVIDIA 专有扩展，需要 NVIDIA 显卡和驱动支持。非 NVIDIA 设备上启用该扩展会创建 device 失败。

## 修改文件

- `homework/homework2/homework2.cpp`
- `homework/homework2/homework2.h`
- `data/homework/shaders/glsl/homework2/scene.vert`
- `data/homework/shaders/glsl/homework2/scene.frag`
- `data/homework/shaders/glsl/homework2/scene.vert.spv`
- `data/homework/shaders/glsl/homework2/scene.frag.spv`
