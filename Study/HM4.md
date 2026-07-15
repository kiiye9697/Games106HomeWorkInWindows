# HM4：Cube Map 纹理与环境反射

# 作业内容

- 目标：理解 Vulkan 中 cube map 的创建、上传与采样方式，并用它实现天空盒和环境反射两种效果。
- HM4 位于：
  - `homework/homework4/homework4.cpp`
  - shader 复用基础示例：`data/shaders/glsl/texturecubemap/`（skybox.vert/frag、reflect.vert/frag）
- 这个作业是单文件结构，没有专属 shader，重点是 cube map 资源管线和两条 pipeline 的差异。

作业要求：

```text
加载 KTX cube map
用 cube map 渲染天空盒背景
对 3D 物体做环境反射
支持切换物体 / LOD bias / skybox 开关
把 RGBA8 cube map 压缩成块压缩格式（BC7/ASTC/ETC2）  ← 作业核心要求
```

HM4 最终画面：背景是横滨夜景天空盒，前景一个可切换的物体（球/茶壶/环面结/维纳斯）表面反射出环境，叠加 Blinn-Phong 光照。

> 说明：原始示例的 `loadCubemap` 用 `VK_FORMAT_R8G8B8A8_UNORM`（未压缩 RGBA8）加载。作业要求改成压缩格式。本实现让 `loadCubemap` 接受压缩格式参数，经 `vkCmdBlitImage` 在 GPU 上把 RGBA8 源转成 BC7 目标，设备不支持时自动回退。

# 配置与运行

## 依赖检查

HM4 依赖 CMake、MSVC、Windows SDK、Vulkan SDK，并需要 KTX 库（工程已内置）。建议检查：

```powershell
where cmake
where glslangValidator
```

HM4 不依赖任何厂商专有扩展，AMD / NVIDIA / Intel 显卡都能跑，比 HM2 友好很多。

## VSCode 配置

打开项目根目录 `G:\Git\games106`：

```text
CMake: Configure
CMake: Set Build Target -> homework4
CMake: Build
```

等价命令：

```powershell
cmake -S . -B build
cmake --build build --target homework4 --config Debug
```

运行：

```powershell
.\build\bin\Debug\homework4.exe --shaders glsl
```

## Shader 编译

HM4 用 `getShadersPath()`（注意不是 `getHomeworkShadersPath()`）加载基础示例 shader：

```text
data/shaders/glsl/texturecubemap/skybox.vert.spv
data/shaders/glsl/texturecubemap/skybox.frag.spv
data/shaders/glsl/texturecubemap/reflect.vert.spv
data/shaders/glsl/texturecubemap/reflect.frag.spv
```

修改后重新编译：

```powershell
glslangValidator -V data\shaders\glsl\texturecubemap\skybox.vert -o data\shaders\glsl\texturecubemap\skybox.vert.spv
glslangValidator -V data\shaders\glsl\texturecubemap\skybox.frag -o data\shaders\glsl\texturecubemap\skybox.frag.spv
glslangValidator -V data\shaders\glsl\texturecubemap\reflect.vert -o data\shaders\glsl\texturecubemap\reflect.vert.spv
glslangValidator -V data\shaders\glsl\texturecubemap\reflect.frag -o data\shaders\glsl\texturecubemap\reflect.frag.spv
```

这是一个容易忽略的点：`getShadersPath()` 返回 `data/shaders/<dir>/`，`getHomeworkShadersPath()` 返回 `data/homework/shaders/<dir>/`，两者目录不同。HM4 用前者，所以作业目录下没有 shader 文件夹。

## 运行资源

HM4 用到的资源：

```text
data/models/cube.gltf              天空盒立方体
data/models/sphere.gltf            可切换物体
data/models/teapot.gltf
data/models/torusknot.gltf
data/models/venus.gltf
data/textures/cubemap_yokohama_rgba.ktx   横滨夜景 cube map
data/Roboto-Medium.ttf             UI 字体
```

`cubemap_yokohama_rgba.ktx` 属于额外 asset pack，如果缺失会触发 `exitFatal` 提示运行 `download_assets.py`。但旧下载链接现在不稳定，需要自行准备。

## 调试配置

`.vscode/launch.json`：

```json
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "Run homework4",
      "type": "cppvsdbg",
      "request": "launch",
      "program": "${workspaceFolder}/build/bin/Debug/homework4.exe",
      "args": ["--shaders", "glsl"],
      "cwd": "${workspaceFolder}",
      "console": "externalTerminal"
    }
  ]
}
```

# 框架阅读

## 工程入口

`homework/CMakeLists.txt` 的 HOMEWORKS 列表包含 `homework4`（注意没有 homework3）。`buildHomework(homework4)` 把 `homework4.cpp` 加入工程。HM4 没有头文件，整个类定义都在 cpp 里。

HM4 的整体流程在 `prepare()`：

```text
VulkanExampleBase::prepare()
loadAssets()           skybox + 4 个物体 + cube map
prepareUniformBuffers()
setupDescriptorSetLayout()
preparePipelines()
setupDescriptorPool()
setupDescriptorSets()
buildCommandBuffers()
```

## 资源路径

shader 路径（基础示例目录）：

```cpp
getShadersPath() + "texturecubemap/skybox.vert.spv"
```

模型路径：

```cpp
getAssetPath() + "models/cube.gltf"
getAssetPath() + "models/" + filenames[i]
```

cube map 路径：

```cpp
getAssetPath() + "textures/cubemap_yokohama_rgba.ktx"
```

# 实现

## 准备：cube map 的本质

Vulkan 里 cube map 就是一张 `arrayLayers = 6` 的 2D 图像，加 `VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT` 标志。view 类型是 `VK_IMAGE_VIEW_TYPE_CUBE`，shader 里用 `samplerCube` 采样，输入是一个 3D 方向向量。

6 个 face 的顺序固定：

```text
0: +X   1: -X   2: +Y   3: -Y   4: +Z   5: -Z
```

KTX 文件本身已经按这个顺序存储，所以上传时每个 face 对应一个 `baseArrayLayer`。

## 实现方法 1：加载 KTX

`loadCubemap()` 用 libktx 读取 `.ktx` 文件。流程：

```text
ktxTexture_CreateFromNamedFile
  得到 baseWidth / baseHeight / numLevels / 原始数据
创建 host-visible staging buffer，memcpy 全部 ktx 数据
创建 device-local cube image
  arrayLayers = 6
  flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT
  mipLevels = cubeMap.mipLevels
对每个 face 的每个 mip level 算 offset，构造 VkBufferImageCopy
vkCmdCopyBufferToImage 一次性上传所有 face/mip
layout: UNDEFINED -> TRANSFER_DST_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL
```

关键细节：`ktxTexture_GetImageOffset(ktxTexture, level, 0, face, &offset)` 给出每个 face/mip 在 ktx 数据里的偏移，必须用它而不是自己算，因为 KTX 的内存布局和 Vulkan 不一定一致。

## 实现方法 1b：纹理压缩（BC7）— 作业核心要求

作业要求把 RGBA8 的 `cubemap_yokohama_rgba.ktx` 压缩成块压缩格式。`loadCubemap` 现在两条路径：

```text
未压缩路径（format = R8G8B8A8）:
  staging buffer -> vkCmdCopyBufferToImage -> 目标 image（格式与源一致）

压缩路径（format = BC7_UNORM_BLOCK）:
  1. 创建临时 RGBA8 cube image，上传 KTX 数据
  2. 创建 BC7 cube image（目标）
  3. 逐 face/mip: vkCmdBlitImage(RGBA8 -> BC7)
     GPU 在 blit 时完成格式转换/压缩
  4. 销毁临时 image
```

设备支持检测：

```cpp
VkFormatProperties props;
vkGetPhysicalDeviceFormatProperties(physicalDevice, BC7, &props);
need = SAMPLED_IMAGE | BLIT_DST | TRANSFER_DST;
if ((props.optimalTilingFeatures & need) == need) use BC7;
else fallback to R8G8B8A8 + 打日志
```

关键点：
- `vkCmdBlitImage` 支持 RGBA8 → BC7 的格式转换（前提是设备对 BC7 报告 `BLIT_DST_BIT`）。NVIDIA/AMD 独显普遍支持。
- `vkCmdCopyBufferToImage` **不能**做格式转换（源 buffer 字节流必须已是目标格式），所以压缩必须走 blit。
- 调用点 `loadAssets()` 现传 `VK_FORMAT_BC7_UNORM_BLOCK`；设备不支持时 `loadCubemap` 内部自动回退到 RGBA8。
- `isCompressedFormat()` 判断格式是否为块压缩（BC1-7 / ASTC / ETC2），决定走哪条路径。

## 实现方法 2：Sampler 与 View

cube map 的 sampler：

```cpp
sampler.addressModeU/V/W = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE
sampler.maxLod = cubeMap.mipLevels
sampler.anisotropyEnable = VK_TRUE   // 如果支持
```

view：

```cpp
view.viewType = VK_IMAGE_VIEW_TYPE_CUBE
view.subresourceRange.layerCount = 6
view.subresourceRange.levelCount = cubeMap.mipLevels
```

CLAMP_TO_EDGE 是 cube map 的标配，因为方向向量在面边缘采样时不应 wrap。

## 实现方法 3：Descriptor

descriptor set layout 两个 binding：

```text
binding 0: uniform buffer (UBOVS)
binding 1: combined image sampler (cube map)
```

skybox 和 object 各分配一个 descriptor set，都绑定同一张 cube map。区别在 uniform buffer（skybox 用自己的 modelView，去掉平移）。

## 实现方法 4：天空盒 Pipeline

skybox 用 `cube.gltf` 当背景立方体。pipeline 特点：

```text
cullMode = VK_CULL_MODE_FRONT_BIT   // 从内部看，剔除正面
depthTestEnable = VK_FALSE
depthWriteEnable = VK_FALSE
```

vertex shader 把顶点位置直接当 cube map 方向：

```glsl
outUVW = inPos;
gl_Position = ubo.projection * ubo.model * vec4(inPos, 1.0);
```

fragment 直接采样：

```glsl
outFragColor = texture(samplerCubeMap, inUVW);
```

C++ 侧把 skybox 的 view matrix 平移清零：

```cpp
uboVS.modelView = camera.matrices.view;
uboVS.modelView[3] = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
```

这样背景永远包围相机，不会随平移移动。

## 实现方法 5：反射 Pipeline

reflect pipeline 对物体表面做环境反射：

```text
cullMode = VK_CULL_MODE_BACK_BIT
depthTestEnable = VK_TRUE
depthWriteEnable = VK_TRUE
```

vertex shader 输出世界坐标位置和法线，fragment 计算：

```glsl
vec3 cI = normalize(inPos);
vec3 cR = reflect(cI, normalize(inNormal));
cR = vec3(ubo.invModel * vec4(cR, 0.0));
cR.xy *= -1.0;  // Vulkan cube map 坐标系修正
vec4 color = texture(samplerColor, cR, ubo.lodBias);
```

再用 Blinn-Phong 叠加：

```glsl
vec3 ambient  = 0.5 * color.rgb;
vec3 diffuse  = max(dot(N, L), 0.0) * vec3(1.0);
vec3 specular = pow(max(dot(R, V), 0.0), 16.0) * vec3(0.5);
outFragColor = vec4(ambient + diffuse * color.rgb + specular, 1.0);
```

`invModel` 把反射方向从世界转回模型空间采样，`cR.xy *= -1.0` 是因为 Vulkan 的 cube map 坐标系和 OpenGL 相比 Y 翻转、X 也不同，必须修正否则反射方向错乱。

## 实现方法 6：物体切换

`loadAssets()` 一次加载 4 个模型：

```cpp
std::vector<std::string> filenames = { "sphere.gltf", "teapot.gltf", "torusknot.gltf", "venus.gltf" };
objectNames = { "Sphere", "Teapot", "Torusknot", "Venus" };
```

UI `comboBox` 切换 `models.objectIndex` 后重录 command buffer：

```cpp
vkCmdBindPipeline(..., pipelines.reflect);
models.objects[models.objectIndex].draw(drawCmdBuffers[i]);
```

# 测试

## 编译测试

```powershell
cmake --build build --target homework4 --config Debug
```

成功输出：

```text
homework4.vcxproj -> G:\Git\games106\build\bin\Debug\homework4.exe
```

## 运行测试

```powershell
.\build\bin\Debug\homework4.exe --shaders glsl
```

观察：

- 背景显示横滨夜景天空盒。
- 前景物体表面反射环境，转动相机反射内容变化。
- UI 能切换 4 种物体。
- LOD bias 滑块影响 cube map 采样 mip 层级，值变大反射变糊。
- 取消勾选 Skybox 后背景变清屏色。

如果启动报错，优先检查：

1. `data/textures/cubemap_yokohama_rgba.ktx` 是否存在（asset pack）。
2. `data/models/cube.gltf` 和 4 个物体文件是否完整。
3. `data/Roboto-Medium.ttf` 是否存在。
4. `data/shaders/glsl/texturecubemap/*.spv` 是否存在（注意是基础目录不是 homework 目录）。

# 提高

## 1. 使用 HDR 环境贴图

当前 cube map 是 `R8G8B8A8_UNORM`（LDR）。要做 PBR 反射需要 HDR 环境贴图（如 `R16G16B16A16_SFLOAT`），并配合 tone mapping，这正好是 HM5 的做法。可以尝试把 HM4 的 cube map 换成 HDR，并在 fragment 里加 ACES tone mapping。

## 2. 折射（Glass 效果）

除了 `reflect`，还可以用 `refract` 实现透明介质的折射：

```glsl
float ratio = 1.0 / 1.5;  // 空气 -> 玻璃
vec3 refracted = refract(normalize(inViewVec), N, ratio);
color = texture(samplerColor, refracted);
```

这样能做出玻璃球效果。

## 3. 动态环境贴图

当前环境贴图是静态 KTX。动态环境贴图的做法是把场景渲染到一个 runtime cube map（6 个面各 render 一次），再用于反射。HM5 的 `generateIrradianceCube` 就是类似的“渲染到 cube map”流程，可以参考。

# 相关知识

## Cube Map Face 朝向

6 个 face 的坐标系和 Vulkan 屏幕坐标系不完全一致。OpenGL 的 cube map 习惯和 Vulkan 差一个 Y 翻转，这就是 reflect shader 里 `cR.xy *= -1.0` 的由来。如果反射看起来方向不对，多半是这个坐标修正没做或做反了。

## KTX 与 VkBufferImageCopy

KTX 是 Khronos 的纹理容器格式，能存 mip / cube / array / block 压缩纹理。它的内存布局可能和 Vulkan 期望的 `rowPitch` 不完全对齐，但 `ktxTexture_GetImageOffset` 保证每个 face/mip 的起始偏移是对的，所以可以逐 face/mip 用 `VkBufferImageCopy` 上传，不需要手动处理行对齐。

## 天空盒的深度技巧

天空盒关闭深度写入，让它永远画在最远；但如果先画天空盒再画物体，物体能正确通过深度测试盖住天空盒。HM4 的 command buffer 就是这个顺序：先 skybox（depth test 关），再 reflect object（depth test 开）。如果顺序反了，物体可能被天空盒盖住。

## combined image sampler

HM4 用 `VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER`，把 sampler 和 image view 绑在一起。也可以用 separate sampler + sampled image 两个 binding，灵活但要多写 descriptor。combined 形式更简单，适合大多数静态纹理场景。

# 后记

HM4 没有什么厂商扩展坑，代码也相对直白，但它把“资源管线”这件事讲得很完整：从 KTX 文件到 staging buffer，再到 device-local cube image、layout 转换、sampler/view、descriptor，最后两条 pipeline。这条链路是后面所有纹理相关作业的基础。

容易踩的坑主要是两个：一个是 shader 路径用了 `getShadersPath()` 而不是 `getHomeworkShadersPath()`，所以作业目录下没有 shader，改 shader 要去 `data/shaders/glsl/texturecubemap/`；另一个是反射方向的 `cR.xy *= -1.0` 坐标修正，不做的话反射方向会错乱但程序不报错，比较难发现。理解了这两点，HM4 的核心就清楚了。
