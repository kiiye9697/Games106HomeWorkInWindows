# HM5：基于图像的光照 PBR（PBR with IBL）

# 作业内容

- 目标：在 metallic-roughness 工作流下实现 PBR 材质渲染，并用 Image Based Lighting（IBL）提供环境光照。理解 Epic split-sum 近似的三个预计算贴图是怎么来的。
- HM5 位于：
  - `homework/homework5/homework5.cpp`
  - `data/homework/shaders/glsl/homework5/` 下 9 个 shader（skybox、pbrtexture、genbrdflut、filtercube、irradiancecube、prefilterenvmap）
- 这是本课程最重的一个作业：既要写运行时离屏渲染管线，又要写 PBR 主光照 shader。

作业要求：

```text
实现 metallic-roughness PBR
运行时预计算 BRDF LUT / irradiance cube / prefiltered cube
加载 cerberus 模型与 5 张 PBR 贴图
实例化渲染 4x4x4
暴露 exposure / gamma 调节
通过简化 shader 使帧率分别提升 10% 和 20%  ← 作业核心要求（对比）
```

HM5 最终画面：峡谷 HDR 环境天空盒下，64 把 cerberus 枪排成网格，金属枪身反射环境，不同 roughness 区域呈现不同反射模糊度。UI 的 "Shader simplification" 面板可切换 Full/Simplified/Aggressive 三档，配合实时 FPS 显示做提速对比。

# 配置与运行

## 依赖检查

HM5 依赖 CMake、MSVC、Windows SDK、Vulkan SDK，无厂商专有扩展，AMD/NVIDIA/Intel 都能跑。建议检查：

```powershell
where cmake
where glslangValidator
```

## VSCode 配置

打开项目根目录 `G:\Git\games106`：

```text
CMake: Configure
CMake: Set Build Target -> homework5
CMake: Build
```

等价命令：

```powershell
cmake -S . -B build
cmake --build build --target homework5 --config Debug
```

运行：

```powershell
.\build\bin\Debug\homework5.exe --shaders glsl
```

## Shader 编译

HM5 读取的是（`getHomeworkShadersPath()`）：

```text
data/homework/shaders/glsl/homework5/skybox.vert.spv
data/homework/shaders/glsl/homework5/skybox.frag.spv
data/homework/shaders/glsl/homework5/pbrtexture.vert.spv
data/homework/shaders/glsl/homework5/pbrtexture.frag.spv
data/homework/shaders/glsl/homework5/genbrdflut.vert.spv
data/homework/shaders/glsl/homework5/genbrdflut.frag.spv
data/homework/shaders/glsl/homework5/filtercube.vert.spv
data/homework/shaders/glsl/homework5/irradiancecube.frag.spv
data/homework/shaders/glsl/homework5/prefilterenvmap.frag.spv
```

修改后重新编译：

```powershell
glslangValidator -V data\homework\shaders\glsl\homework5\skybox.vert -o data\homework\shaders\glsl\homework5\skybox.vert.spv
glslangValidator -V data\homework\shaders\glsl\homework5\skybox.frag -o data\homework\shaders\glsl\homework5\skybox.frag.spv
glslangValidator -V data\homework\shaders\glsl\homework5\pbrtexture.vert -o data\homework\shaders\glsl\homework5\pbrtexture.vert.spv
glslangValidator -V data\homework\shaders\glsl\homework5\pbrtexture.frag -o data\homework\shaders\glsl\homework5\pbrtexture.frag.spv
glslangValidator -V data\homework\shaders\glsl\homework5\genbrdflut.vert -o data\homework\shaders\glsl\homework5\genbrdflut.vert.spv
glslangValidator -V data\homework\shaders\glsl\homework5\genbrdflut.frag -o data\homework\shaders\glsl\homework5\genbrdflut.frag.spv
glslangValidator -V data\homework\shaders\glsl\homework5\filtercube.vert -o data\homework\shaders\glsl\homework5\filtercube.vert.spv
glslangValidator -V data\homework\shaders\glsl\homework5\irradiancecube.frag -o data\homework\shaders\glsl\homework5\irradiancecube.frag.spv
glslangValidator -V data\homework\shaders\glsl\homework5\prefilterenvmap.frag -o data\homework\shaders\glsl\homework5\prefilterenvmap.frag.spv
```

## 运行资源

HM5 用到的资源（属于额外 asset pack）：

```text
data/models/cube.gltf                       天空盒立方体
data/models/cerberus/cerberus.gltf          枪模型
data/models/cerberus/albedo.ktx
data/models/cerberus/normal.ktx
data/models/cerberus/ao.ktx
data/models/cerberus/metallic.ktx
data/models/cerberus/roughness.ktx
data/textures/hdr/gcanyon_cube.ktx          HDR 环境 cube map（R16G16B16A16）
data/Roboto-Medium.ttf                      UI 字体
```

`gcanyon_cube.ktx` 和 cerberus 贴图都是 asset pack 资源，缺失会 `exitFatal`。

## 调试配置

`.vscode/launch.json`：

```json
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "Run homework5",
      "type": "cppvsdbg",
      "request": "launch",
      "program": "${workspaceFolder}/build/bin/Debug/homework5.exe",
      "args": ["--shaders", "glsl"],
      "cwd": "${workspaceFolder}",
      "console": "externalTerminal"
    }
  ]
}
```

# 框架阅读

## 工程入口

HM5 通过 `buildHomework(homework5)` 创建可执行目标。整个类定义在单文件 `homework5.cpp`。

整体流程在 `prepare()`：

```text
VulkanExampleBase::prepare()
loadAssets()                 skybox + cerberus + 7 张贴图
generateBRDFLUT()            烘焙 BRDF 查找表
generateIrradianceCube()     烘焙漫反射 irradiance
generatePrefilteredCube()    烘焙镜面反射 prefiltered env
prepareUniformBuffers()
prepareInstanceBuffer()      4x4x4 实例位置
setupDescriptors()
preparePipelines()           skybox + pbr(实例化)
buildCommandBuffers()
```

三个 `generate*` 函数是本作业的核心，它们各自构建一套临时的 renderpass/framebuffer/pipeline，渲染一次后销毁，把结果留在 textures 里供主渲染使用。

## 资源路径

shader 路径：

```cpp
getHomeworkShadersPath() + "homework5/pbrtexture.vert.spv"
```

模型与贴图：

```cpp
getAssetPath() + "models/cerberus/cerberus.gltf"
getAssetPath() + "textures/hdr/gcanyon_cube.ktx"
```

# 实现

## 准备：为什么需要三个预计算贴图

PBR 的环境光积分是：

```text
∫_Ω L(ω) * BRDF(L, V) * cos(θ) dω
```

实时逐像素做这个半球积分太贵。Epic 的 split-sum 近似把它拆成两部分：

```text
1. ∫ L(ω) dω                          -> irradiance cube（低频漫反射环境）
2. ∫ L(ω) * D(roughness) dω           -> prefiltered cube（按 roughness 预过滤的镜面环境）
3. ∫ BRDF * cos dω                    -> BRDF LUT（只依赖 NdotV 和 roughness，2D 查找表）
```

运行时用 `2 * 3` 组合出 specular IBL，用 `1` 提供 diffuse IBL。三个贴图都在 `prepare()` 阶段一次性烘焙。

## 实现方法 1：BRDF LUT

`generateBRDFLUT()` 烘焙一张 512x512 的 `R16G16_SFLOAT` 2D 纹理：

```text
横轴: NdotV
纵轴: roughness
通道: (scale, bias)  用于 F0 * scale + bias
```

它用全屏三角形（empty vertex input，`vkCmdDraw(cmdBuf, 3, 1, 0, 0)`）跑 `genbrdflut.vert/frag`。fragment shader 里对 1024 个样本做重要性采样：

```text
hammersley2d(i, N)        -> 低差异序列
importanceSample_GGX(Xi)  -> 按 roughness 分布采样半球
BRDF(NoV, roughness)      -> 累加 (1-Fc)*G_Vis 和 Fc*G_Vis
```

renderpass 的 attachment finalLayout 设为 `SHADER_READ_ONLY_OPTIMAL`，结束后纹理就能被采样。

## 实现方法 2：Irradiance Cube

`generateIrradianceCube()` 生成 64x64 的 `R32G32B32A32_SFLOAT` cube map（含 mip）。它对环境 cube map 做半球卷积，得到每个方向的漫反射环境光。

流程：

```text
创建 irradiance cube image（cube compatible, 6 layer, numMips）
创建 offscreen framebuffer（单个 2D 颜色附件）
用 filtercube.vert + irradiancecube.frag 渲染
对每个 mip、每个 face：
  设 viewport 为该 mip 尺寸
  push constant 传 mvp（6 个方向的 view 矩阵之一）
  渲染 skybox 模型（从该 face 视角看）
  把 offscreen 拷贝到 irradiance cube 的对应 face/mip
layout -> SHADER_READ_ONLY_OPTIMAL
```

irradiancecube.frag 的卷积核心：

```glsl
for (phi; phi < TWO_PI; phi += deltaPhi)
  for (theta; theta < HALF_PI; theta += deltaTheta)
    sampleVector = cos(theta)*N + sin(theta)*(cos(phi)*right + sin(phi)*up)
    color += texture(samplerEnv, sampleVector) * cos(theta) * sin(theta)
outColor = PI * color / sampleCount
```

`deltaPhi / deltaTheta` 通过 push constant 传入，控制采样步长。

## 实现方法 3：Prefiltered Cube

`generatePrefilteredCube()` 生成 512x512 的 `R16G16B16A16_SFLOAT` cube map（含 mip）。和 irradiance 不同，它用 GGX importance sampling 做预过滤，每个 mip 对应一档 roughness：

```text
mip 0: roughness = 0   (最清晰)
mip N: roughness = 1   (最模糊)
```

prefilterenvmap.frag 核心：

```glsl
for (i = 0; i < numSamples; i++) {
    Xi = hammersley2d(i, numSamples)
    H = importanceSample_GGX(Xi, roughness, N)
    L = 2*dot(V,H)*H - V
    if (dotNL > 0) {
        pdf = D_GGX(dotNH, roughness) * dotNH / (4*dotVH)
        omegaS = 1 / (numSamples * pdf)
        omegaP = 4*PI / (6 * envMapDim^2)
        mipLevel = 0.5 * log2(omegaS/omegaP) + 1.0
        color += textureLod(samplerEnv, L, mipLevel) * dotNL
        totalWeight += dotNL
    }
}
outColor = color / totalWeight
```

关键点是它根据样本的 solid angle 和单个 texel 的 solid angle 算出该采样的 mip level，越粗糙的样本采越低 mip，避免高频噪点。`roughness` 由 push constant 按 mip 传入。

## 实现方法 4：PBR 主光照

`pbrtexture.frag` 是主 shader。先算直接光，再算 IBL。

直接光（4 盏）累加 `specularContribution`：

```text
D = D_GGX(dotNH, roughness)
G = G_SchlicksmithGGX(dotNL, dotNV, roughness)
F = F_Schlick(dotNV, F0)
spec = D * F * G / (4 * dotNL * dotNV)
kD = (1 - F) * (1 - metallic)
color = (kD * albedo / PI + spec) * dotNL
```

IBL 部分：

```glsl
vec2 brdf = texture(samplerBRDFLUT, vec2(max(dot(N,V),0), roughness)).rg;
vec3 reflection = prefilteredReflection(R, roughness);   // 按 roughness 在 prefiltered cube mip 间插值
vec3 irradiance = texture(samplerIrradiance, N).rgb;
vec3 diffuse = irradiance * albedo;
vec3 F = F_SchlickR(max(dot(N,V),0), F0, roughness);
vec3 specular = reflection * (F * brdf.x + brdf.y);
vec3 kD = (1 - F) * (1 - metallic);
vec3 ambient = (kD * diffuse + specular) * texture(aoMap, inUV).rrr;
color = ambient + Lo;
```

`prefilteredReflection` 里 `MAX_REFLECTION_LOD = 9.0` 对应 prefiltered cube 的 mip 数。

## 实现方法 5：金属度与 F0

```glsl
float metallic = texture(metallicMap, inUV).r;
float roughness = texture(roughnessMap, inUV).r;
vec3 F0 = vec3(0.04);
F0 = mix(F0, ALBEDO, metallic);
```

非金属 F0 取 0.04（电介质典型值），金属 F0 取 albedo。这是 metallic-roughness 工作流的标准做法。`kD = (1-F)*(1-metallic)` 让金属几乎没有 diffuse。

## 实现方法 6：法线贴图

```glsl
vec3 tangentNormal = texture(normalMap, inUV).xyz * 2.0 - 1.0;
vec3 N = normalize(inNormal);
vec3 T = normalize(inTangent.xyz);
vec3 B = normalize(cross(N, T));
mat3 TBN = mat3(T, B, N);
return normalize(TBN * tangentNormal);
```

和 HM1 一样的 TBN 构造，把切线空间法线转到世界空间。

## 实现方法 7：实例化

`prepareInstanceBuffer()` 生成 4x4x4=64 个 `glm::vec3` 位置。pipeline 用两个 vertex binding：

```text
binding 0: per-vertex   (vkglTF::Vertex)
binding 1: per-instance (glm::vec3 instancePos)
```

vertex shader：

```glsl
vec3 locPos = vec3(ubo.model * vec4(inPos + inInstancePos, 1.0));
```

绘制：

```cpp
vkCmdBindVertexBuffers(cmd, 1, 1, &instanceBuffer.buffer, offsets);
models.object.draw(cmd, 0, nullptr, 1, 4*4*4);   // 64 个实例
```

## 实现方法 8：Tone Mapping

skybox 和 pbr 都做 Uncharted2 tone mapping + gamma：

```glsl
color = Uncharted2Tonemap(color * exposure);
color = color * (1.0 / Uncharted2Tonemap(vec3(11.2)));
color = pow(color, vec3(1.0 / gamma));
```

因为环境贴图是 HDR，必须 tone map 才能显示。`exposure` 和 `gamma` 通过 UI 调节。

## 实现方法 9：Shader 简化对比（作业要求：提速 10%/20%）

作业要求通过简化 shader 使帧率分别提升 10% 和 20%，并提交简化前后对比。本实现用 `simplifyLevel` uniform（`UBOParams` 的 ivec4.x）控制三档：

```text
level 0 (Full, baseline):
  4 盏直接光 + 完整 IBL + prefiltered mip 插值 + normal map TBN

level 1 (Simplified, ~10% faster):
  直接光 4→1 盏 + prefiltered 用 floor(lod) 取代 mix 插值
  （省 3/4 直接光 BRDF 计算 + 1 次 textureLod）

level 2 (Aggressive, ~20% faster):
  在 level 1 基础上 + 关闭 IBL（固定 0.15 环境光）+ 跳过 normal map（用顶点法线）
  （省 IBL 3 次纹理采样 + TBN 矩阵构造）
```

shader 侧（`pbrtexture.frag`）关键分支：
```glsl
int lightCount = (uboParams.simplifyLevel.x >= 1) ? 1 : 4;
if (uboParams.simplifyLevel.x >= 2) { ambient = ALBEDO * 0.15; }  // 跳过 IBL
if (uboParams.simplifyLevel.x >= 2) { return normalize(inNormal); }  // 跳过 normal map
```

C++ 侧（`homework5.cpp`）：
- `UBOParams` 加 `glm::ivec4 simplifyLevel`（ivec4 用于 std140 对齐）
- UI "Shader simplification" 面板：3 个 checkbox 切换 + 实时 `lastFPS` 显示
- 切换时 `updateParams()` 把新 level 写入 uniform buffer，无需重录 command buffer

对比方法：切换三档，观察 UI 显示的 FPS 变化。level 1 应约 +10%，level 2 约 +20%（具体数值取决于 GPU；64 实例 × 多光源是主要瓶颈，减少直接光数量收益最明显）。

# 测试

## 编译测试

```powershell
cmake --build build --target homework5 --config Debug
```

成功输出：

```text
homework5.vcxproj -> G:\Git\games106\build\bin\Debug\homework5.exe
```

## 运行测试

```powershell
.\build\bin\Debug\homework5.exe --shaders glsl
```

控制台会打印三个预计算耗时：

```text
Generating BRDF LUT took ... ms
Generating irradiance cube with 7 mip levels took ... ms
Generating pre-filtered environment cube with 10 mip levels took ... ms
```

观察画面：

- 背景是峡谷 HDR 天空盒，tone map 后正常显示。
- 64 把 cerberus 排成网格，金属枪身反射环境。
- 枪身不同区域 roughness 不同：光滑部分反射清晰，粗糙部分反射模糊。
- 调高 exposure 整体变亮，调低 gamma 对比度增加。

如果启动失败，优先检查：

1. `data/textures/hdr/gcanyon_cube.ktx` 是否存在（必须是 HDR 格式）。
2. `data/models/cerberus/` 下 5 张贴图是否完整。
3. `data/homework/shaders/glsl/homework5/*.spv` 是否齐全且最新。
4. `data/Roboto-Medium.ttf` 是否存在。
5. 显存是否足够（prefiltered cube 512x512x6 face + mip 占用较大）。

# 提高

## 1. 离线烘焙预计算贴图

三个预计算贴图每次启动都重新生成，prefiltered cube 尤其慢。可以把结果存成 KTX，下次启动直接加载。SaschaWillems 的 `pbrtexture` 示例就有这个进阶版本。

## 2. 支持多光源 PBR

当前直接光只有 4 盏固定位置灯。可以扩展成：

```text
光源数据放进 SSBO
shader 循环遍历
支持点光 / 平行光 / 聚光灯
```

## 3. 加阴影

PBR + IBL + 阴影是常见组合。可以加一个 shadow map pass，直接光对应的方向投射阴影。注意阴影贴图分辨率和 PBR 的精度要匹配，否则金属表面会出现锯齿反射。

## 4. 迁移到 KTX2 + BasisU

资源用 KTX1。KTX2 + BasisU 压缩能显著减小环境贴图和 PBR 贴图体积，但需要库支持。

# 相关知识

## Split-Sum 近似

Epic 的近似核心假设：

```text
∫ L(ω) * f(L,V) * cos dω ≈ (∫ L(ω) dω) * (∫ f(L,V) cos dω)
```

左边假设 L 和 BRDF 独立（实际不独立，但对大多数场景够用）。左边按 roughness 预过滤成 prefiltered cube，右边因为只依赖 NdotV 和 roughness，可以做成 2D LUT。这就是为什么需要两个不同的贴图，以及 BRDF LUT 只有 2D。

## Importance Sampling

直接均匀采样半球方差很大。importance sampling 按 BRDF 的形状（GGX）分布采样，让样本集中在贡献大的方向：

```text
hammersley2d  -> 低差异序列（比随机更均匀）
importanceSample_GGX -> 把 2D 点映射成按 GGX 分布的半球方向
```

这样少量样本（1024 或 32）就能得到平滑结果。

## 金属与非金属

metallic-roughness 工作流用单一 metallic 参数在金属和非金属间插值：

```text
非金属 (metallic=0): F0=0.04, 有 diffuse
金属   (metallic=1): F0=albedo, 无 diffuse, 颜色来自反射
```

这是 glTF 2.0 的标准 PBR 模型。cerberus 枪的金属部分 metallic≈1，木质/塑料部分 metallic≈0，能在同一套 shader 下呈现截然不同的质感。

## 渲染到 Cube Map

HM5 的 `generateIrradianceCube` 和 `generatePrefilteredCube` 都用同一个套路“渲染到 cube map”：

```text
创建 offscreen 2D framebuffer
对每个 face：用对应 view 矩阵渲染场景到 offscreen
vkCmdCopyImage 把 offscreen 拷到 cube map 的对应 layer
```

这是动态环境贴图的基础。理解了这个流程，做动态反射 / planar reflection 都有底了。

## Tone Mapping

HDR 贴图值可能远超 1.0，直接显示会过曝。tone mapping 把 HDR 压到 [0,1]：

```text
Uncharted2Tonemap: 电影级曲线
ACES: 另一种常用曲线
Reinhard: 最简单
```

HM5 用 Uncharted2，并除以 `Tonemap(vec3(11.2))` 做归一化（11.2 是该曲线的白点）。gamma 校正把线性空间转回显示空间。

# 后记

HM5 是这套作业里知识密度最高的。它把之前几个作业的技术点都串起来了：HM1 的 PBR / normal map / TBN，HM4 的 cube map，再加上全新的 IBL 预计算。三个 `generate*` 函数读起来很枯燥（大量重复的 Vulkan 资源创建代码），但它们各自的 shader（genbrdflut / irradiancecube / prefilterenvmap）才是精髓，值得反复看。

容易踩的坑：

1. 预计算贴图的格式和 mip 数必须和 shader 采样对齐。`prefilteredReflection` 里 `MAX_REFLECTION_LOD = 9.0` 要和 prefiltered cube 的 mip 数匹配，否则粗糙表面反射会采到越界 mip。
2. 环境贴图必须是 HDR（`gcanyon_cube.ktx` 是 R16G16B16A16），用 LDR 贴图 IBL 效果会很平。
3. 三个预计算都依赖 `vkQueueWaitIdle` / `flushCommandBuffer`，启动会卡几百毫秒，不要误以为是死机。
4. 实例化的 vertex input binding 必须和 shader location 对齐，binding 1 的 `instancePos` 是 location 4。

理解了 split-sum 为什么拆成三部分、每个预计算贴图对应哪一部分，HM5 的核心就抓住了。后面要继续提升，方向就是离线烘焙、多光源、阴影这些工程化的事了。
