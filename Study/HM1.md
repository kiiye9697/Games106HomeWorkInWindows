# HM1：glTF 动画与 PBR 材质

# 作业内容

- 目标：在 `homework/homework1` 原有的简化 glTF loader 上继续扩展，让它能够加载 `data/buster_drone/busterDrone.gltf`，并支持 glTF 动画、PBR 材质和法线贴图。
- 原始框架只支持静态模型、base color 贴图和简单 Blinn-Phong 光照。本次需要把它升级成更接近 glTF 2.0 规范的渲染流程。
- 需要修改的核心文件：
  - `homework/homework1/homework1.cpp`
  - `data/homework/shaders/glsl/homework1/mesh.vert`
  - `data/homework/shaders/glsl/homework1/mesh.frag`
- 修改 shader 后还要重新生成 `.spv`，否则程序运行时加载的仍然是旧 shader。

本次实现的功能：

1. 支持 glTF 节点动画，也兼容带 skin 的蒙皮动画。
2. 支持 glTF metallic-roughness PBR 材质。
3. 支持 base color、metallic-roughness、normal、occlusion、emissive 贴图。
4. 支持 tangent space normal map。
5. 在代码新增/改造位置用 `//UPDATE:` 标记，便于复查。

# 配置与运行

## 依赖检查

这个项目是 CMake + Vulkan + MSVC 工程。Windows 下建议准备：

- Visual Studio 2022 C++ Build Tools
- Windows SDK
- Vulkan SDK
- CMake
- VSCode 插件：
  - C/C++
  - CMake Tools

本机已经验证可用的关键工具：

```powershell
where cmake
where glslangValidator
```

如果 `glslangValidator` 找不到，需要确认 Vulkan SDK 的 `Bin` 目录已经加入环境变量。

## VSCode 配置

VSCode 打开项目根目录：

```text
G:\Git\games106
```

然后执行：

```text
CMake: Configure
CMake: Set Build Target -> homework1
CMake: Build
```

等价命令：

```powershell
cmake -S . -B build
cmake --build build --target homework1 --config Debug
```

运行：

```powershell
.\build\bin\Debug\homework1.exe --shaders glsl
```

## Shader 编译

本工程运行时加载的是 SPIR-V：

```text
data/homework/shaders/glsl/homework1/mesh.vert.spv
data/homework/shaders/glsl/homework1/mesh.frag.spv
```

所以每次改 `.vert` 或 `.frag` 后都要重新编译：

```powershell
glslangValidator -V data\homework\shaders\glsl\homework1\mesh.vert -o data\homework\shaders\glsl\homework1\mesh.vert.spv
glslangValidator -V data\homework\shaders\glsl\homework1\mesh.frag -o data\homework\shaders\glsl\homework1\mesh.frag.spv
```

## 运行资源

HM1 自己用到的 Buster Drone 模型和贴图在：

```text
data/buster_drone/
```

但是基础框架的 UI overlay 会读取字体：

```text
data/Roboto-Medium.ttf
```

这个字体原本来自 SaschaWillems 的 Vulkan assets。旧脚本 `download_assets.py` 里使用的 `http://vulkan.gpuinfo.org/downloads/vulkan_asset_pack_gltf.zip` 现在可能返回 403/404，因此本地已补入最小运行所需的字体文件。

注意：`.gitignore` 里有：

```text
data/roboto*.*
```

所以 `data/Roboto-Medium.ttf` 默认不会进入 git 状态。如果换机器运行，缺这个字体可能会弹运行时错误。

## 调试配置

可以在 VSCode 里加入 `.vscode/launch.json`：

```json
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "Run homework1",
      "type": "cppvsdbg",
      "request": "launch",
      "program": "${workspaceFolder}/build/bin/Debug/homework1.exe",
      "args": ["--shaders", "glsl"],
      "cwd": "${workspaceFolder}",
      "console": "externalTerminal"
    }
  ]
}
```

这样可以直接 F5 启动。

# 框架阅读

## 工程入口

顶层 `CMakeLists.txt` 只启用了：

```cmake
add_subdirectory(base)
add_subdirectory(homework)
```

`homework/CMakeLists.txt` 里通过 `buildHomework(homework1)` 创建可执行目标。它会把作业 cpp、base 代码和 shader 文件一起加入工程。

HM1 的整体流程在 `VulkanExample::prepare()`：

```text
VulkanExample::prepare()
  VulkanExampleBase::prepare()
  loadAssets()
  prepareUniformBuffers()
  setupDescriptors()
  preparePipelines()
  buildCommandBuffers()
```

其中 `VulkanExampleBase` 负责窗口、swapchain、render pass、framebuffer、command buffer、相机和 UI overlay。HM1 主要负责模型加载、descriptor、pipeline 和实际 draw call。

## 资源路径

shader 路径由：

```cpp
getHomeworkShadersPath()
```

拼出来。默认 shader 类型是 `glsl`，所以实际加载：

```text
data/homework/shaders/glsl/homework1/mesh.vert.spv
data/homework/shaders/glsl/homework1/mesh.frag.spv
```

模型路径由：

```cpp
loadglTFFile(getAssetPath() + "buster_drone/busterDrone.gltf");
```

拼出来。`getAssetPath()` 指向 `data/`。

# 实现

## 准备：原始 HM1 的限制

原始代码只读取：

```text
POSITION
NORMAL
TEXCOORD_0
baseColorTexture
```

对应 fragment shader 做的是简单漫反射和高光。它没有：

- animation sampler/channel
- skin/joint matrix
- tangent
- normal map
- metallic-roughness
- AO/emissive

所以本次实现的基本思路是：不换 loader，不引入完整 glTF 框架，只在原有结构上补作业需要的字段和流程。

## 实现方法 1：扩展 Vertex

为了支持 normal map 和 skinning，需要给顶点加入 tangent、joint index、joint weight。

```cpp
//UPDATE: Extra vertex attributes for normal mapping and optional glTF skinning.
glm::vec4 tangent;
glm::vec4 jointIndices;
glm::vec4 jointWeights;
```

同时 pipeline 的 vertex input 也要增加对应 location：

```cpp
//UPDATE: Match the expanded vertex shader inputs for tangent and optional skinning attributes.
vks::initializers::vertexInputAttributeDescription(0, 4, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(VulkanglTFModel::Vertex, tangent)),
vks::initializers::vertexInputAttributeDescription(0, 5, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(VulkanglTFModel::Vertex, jointIndices)),
vks::initializers::vertexInputAttributeDescription(0, 6, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(VulkanglTFModel::Vertex, jointWeights)),
```

这里要特别注意：C++ 里的 attribute location 必须和 vertex shader 完全一致。

## 实现方法 2：节点动画

原始节点只有一个静态 `matrix`，但 glTF 动画是通过 channel 修改 node 的 `translation`、`rotation`、`scale`。因此 node 结构需要扩展：

```cpp
//UPDATE: Store the glTF node index and animatable TRS state instead of only a baked matrix.
uint32_t index;
glm::vec3 translation{};
glm::vec3 scale{ 1.0f };
glm::quat rotation{};
int32_t skin = -1;
glm::mat4 matrix;
```

本地矩阵组合：

```cpp
return glm::translate(glm::mat4(1.0f), translation)
	* glm::mat4(rotation)
	* glm::scale(glm::mat4(1.0f), scale)
	* matrix;
```

全局矩阵通过父节点一路相乘：

```cpp
//UPDATE: Evaluate a node's current animated world matrix from the local TRS hierarchy.
glm::mat4 getNodeMatrix(VulkanglTFModel::Node* node)
```

这一点很关键。Buster Drone 主要是节点层级动画，而不是蒙皮动画；如果只做 joint matrix，不更新 node transform，就看不到正确动画。

## 实现方法 3：读取动画

glTF animation 由 sampler 和 channel 构成：

```text
sampler: input times + output values
channel: target node + target path
```

实现里加入：

```cpp
//UPDATE: Minimal glTF animation data structures for sampler/channel based TRS animation.
struct AnimationSampler;
struct AnimationChannel;
struct Animation;
```

每帧推进：

```cpp
//UPDATE: Advance the active glTF animation and apply interpolated TRS values to nodes.
void updateAnimation(float deltaTime)
```

插值方式：

```text
translation -> glm::mix
rotation    -> glm::slerp
scale       -> glm::mix
```

一个容易踩的坑：本框架 command buffer 是预录的，push constant 写入的是录制时的矩阵。如果动画每帧改变 node matrix，但不重录 command buffer，画面不会动。

所以 render 中需要：

```cpp
//UPDATE: Node matrices are pushed while recording command buffers, so animated nodes require re-recording.
glTFModel.updateAnimation(frameTimer);
if (!glTFModel.animations.empty()) {
	buildCommandBuffers();
}
```

这个做法不是最高效，但适合当前作业框架。

## 实现方法 4：兼容 Skinning

虽然 Buster Drone 当前不依赖 `JOINTS_0 / WEIGHTS_0`，但作业要求写的是 glTF 动画，参考示例也有 skinning，因此实现里保留了 skinning 支持。

读取 skin：

```cpp
//UPDATE: Load optional glTF skin data into host-visible SSBOs for vertex skinning.
void loadSkins(tinygltf::Model& input)
```

更新 joint matrix：

```cpp
jointMatrices[i] = inverseTransform * getNodeMatrix(skin.joints[i]) * skin.inverseBindMatrices[i];
```

没有 skin 的节点怎么办？绑定一个 identity dummy buffer：

```cpp
//UPDATE: Identity joint buffer used by non-skinned animated nodes.
vks::Buffer dummyJointBuffer;
```

这样 shader 里始终可以读 `jointMatrices[0]`，非 skin 网格不会炸。

## 实现方法 5：PBR 材质

原始 `Material` 只有 base color。现在扩展为：

```cpp
//UPDATE: Expanded from base color only to glTF metallic-roughness PBR material data.
glm::vec4 baseColorFactor;
glm::vec3 emissiveFactor;
float metallicFactor;
float roughnessFactor;
int32_t baseColorTextureIndex;
int32_t metallicRoughnessTextureIndex;
int32_t normalTextureIndex;
int32_t occlusionTextureIndex;
int32_t emissiveTextureIndex;
```

每个 material 分配一个 descriptor set：

```text
binding 0: baseColorMap
binding 1: metallicRoughnessMap
binding 2: normalMap
binding 3: occlusionMap
binding 4: emissiveMap
```

绘制 primitive 时绑定对应材质：

```cpp
vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 2, 1, &materials[primitive.materialIndex].descriptorSet, 0, nullptr);
```

并用 push constant 传递材质因子：

```cpp
pushConstBlock.baseColorFactor = material.baseColorFactor;
pushConstBlock.materialFactors = glm::vec4(material.metallicFactor, material.roughnessFactor, 0.0f, 0.0f);
pushConstBlock.emissiveFactor = glm::vec4(material.emissiveFactor, 1.0f);
pushConstBlock.textureFlags = glm::vec4(...);
```

`textureFlags` 用来处理缺省贴图。如果没有 normal map，就用插值法线；如果没有 AO，就设为 1。

## 实现方法 6：Shader 改造

vertex shader 中加入 joint matrix：

```glsl
//UPDATE: Joint matrices are bound even for non-skinned nodes via an identity dummy buffer.
layout(std430, set = 1, binding = 0) readonly buffer JointMatrices {
	mat4 jointMatrices[];
};
```

混合 skin matrix：

```glsl
//UPDATE: Blend skin matrices from JOINTS_0/WEIGHTS_0; identity weights handle non-skinned meshes.
mat4 skinMat =
	inJointWeights.x * jointMatrices[int(inJointIndices.x)] +
	inJointWeights.y * jointMatrices[int(inJointIndices.y)] +
	inJointWeights.z * jointMatrices[int(inJointIndices.z)] +
	inJointWeights.w * jointMatrices[int(inJointIndices.w)];
```

fragment shader 中使用 GGX / Smith / Schlick：

```text
D: GGX normal distribution
G: Schlick-GGX geometry term
F: Schlick Fresnel
```

normal map 的 TBN：

```glsl
vec3 T = normalize(inTangent.xyz);
vec3 B = normalize(cross(N, T) * inTangent.w);
mat3 TBN = mat3(T, B, N);
vec3 tangentNormal = texture(normalMap, inUV).xyz * 2.0 - 1.0;
```

最后使用 ACES 曲线：

```glsl
//UPDATE: ACES curve keeps the simple direct-lighting PBR result displayable.
vec3 tonemapACES(vec3 color)
```

# 测试

## 编译测试

执行：

```powershell
cmake --build build --target homework1 --config Debug
```

成功输出：

```text
homework1.vcxproj -> G:\Git\games106\build\bin\Debug\homework1.exe
```

## 运行测试

执行：

```powershell
.\build\bin\Debug\homework1.exe --shaders glsl
```

观察：

- Vulkan 窗口可以正常打开。
- Buster Drone 模型显示出来。
- UI overlay 能显示，`Wireframe` 可以切换。
- 进程保持运行并响应。

如果窗口报错，优先检查：

1. `data/Roboto-Medium.ttf` 是否存在。
2. `data/homework/shaders/glsl/homework1/*.spv` 是否是最新生成的。
3. `data/buster_drone/busterDrone.gltf` 和贴图是否存在。
4. 是否误用了 `--shaders hlsl`，当前我们主要更新的是 GLSL。

# 提高

## 1. 真正的后处理 Tone Mapping Pass（已实现）

作业进阶要求是额外增加一个 render pass 做 tone mapping。本实现已用 `ToneMapMode` enum 切换两种模式：

```cpp
enum class ToneMapMode {
    InShader,  // 基础：ACES 在 mesh.frag 内（默认）
    Separate,  // 进阶：独立 render pass
};
```

独立 pass 的结构（`postprocess_pass.h` + `homework1.cpp::preparePostProcess`）：

```text
Pass 1: scene -> offscreen color (swapchain 兼容格式) + depth
  mesh.frag 输出线性 HDR（applyTonemap = 0，跳过 shader 内 ACES）

Pass 2: 全屏三角形 -> swapchain
  postprocess.frag 采样 offscreen，做 ACES + gamma
```

相关文件：
- `homework/homework1/postprocess_pass.h` — 策略 enum + 资源结构
- `data/homework/shaders/glsl/homework1/postprocess.vert` — 全屏三角形（无 VBO，`gl_VertexIndex` 生成）
- `data/homework/shaders/glsl/homework1/postprocess.frag` — 采样 HDR + ACES + gamma
- `mesh.frag` 的 `UBOScene.applyTonemap`（ivec4）受 `toneMapMode` 控制

UI 在 "Tone mapping" 面板下提供两个 checkbox 切换。切换时 `updateUniformBuffers()`（改 applyTonemap）+ `buildCommandBuffers()`（改录制路径）。

> 设计取舍：offscreen color attachment 用 swapchain 兼容格式（而非真正 R16G16B16A16 HDR），这样场景 pipeline 可与 offscreen renderPass 兼容复用，无需为后处理再建一条场景 pipeline。这满足了"独立 render pass"的进阶结构要求；若需真正 HDR 精度，后续可扩展为创建绑定 offscreen renderPass 的场景 pipeline 变体并改用 R16G16B16A16。

## 2. glTF Sampler / Filter

当前 texture sampler 使用 `Texture2D::fromBuffer()` 的默认设置。完整 glTF 还应该读取：

```text
samplers[].magFilter
samplers[].minFilter
samplers[].wrapS
samplers[].wrapT
```

然后创建对应的 `VkSampler`。

## 3. 性能优化

当前节点动画通过重录 command buffer 更新 push constant，思路清晰但性能一般。更好的方式是：

```text
把 node matrix 放进 dynamic uniform buffer 或 storage buffer
command buffer 不每帧重录
shader 根据索引读取当前节点矩阵
```

这样可以减少 CPU 侧命令录制成本。

# 相关知识

## glTF 2.0 结构

```text
scene -> nodes
node -> mesh / children / TRS / skin
mesh -> primitives
primitive -> attributes / indices / material
material -> pbrMetallicRoughness / normalTexture / occlusionTexture / emissiveTexture
animation -> samplers + channels
skin -> joints + inverseBindMatrices
```

## Metallic-Roughness 通道

glTF metallic-roughness 贴图通道约定：

```text
R: usually unused
G: roughness
B: metallic
A: optional
```

金属和非金属的核心区别：

```text
非金属：F0 约等于 0.04，有 diffuse
金属：F0 接近 baseColor，diffuse 接近 0
```

## Push Constant

push constant 适合小块、频繁切换的数据：

```text
model matrix
material factors
texture flags
```

但要注意：在预录 command buffer 中，push constant 的值也是录进去的。如果值每帧变化，就要重录，或者改成 buffer。

# 后记

这次最容易误判的地方有两个。

第一个是 Buster Drone 的动画类型。它有 animation，但是没有 `JOINTS_0 / WEIGHTS_0`，所以只照着 skinning 示例写是不够的，必须支持节点 TRS 动画。

第二个是运行资源。代码和 shader 编译都通过了，但启动时可能因为 `Roboto-Medium.ttf` 缺失而报错。这个字体不是 HM1 模型本身需要的，而是基础 UI overlay 需要的。旧 asset pack 下载链接现在也不稳定，所以最好在配置说明里明确记录。

这次修完之后，`homework1.exe --shaders glsl` 可以正常运行，HM1 的基础要求（glTF 动画 + PBR + 法线贴图）已覆盖；进阶的独立后处理 tone mapping pass 也已实现（`ToneMapMode::Separate`），可在 UI 切换对比两种模式。
