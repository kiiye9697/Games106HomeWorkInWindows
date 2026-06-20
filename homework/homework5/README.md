# Homework5: PBR with Image Based Lighting

## 编译运行

本工程使用 CMake 生成平台工程，资源路径通过 `VK_EXAMPLE_DATA_DIR` 指向仓库的 `data/` 目录。

Windows 示例：

```powershell
cmake -S . -B build
cmake --build build --target homework5 --config Debug
.\build\bin\Debug\homework5.exe
```

shader 是离线编译的 SPIR-V。修改 GLSL 后需要重新生成对应的 `.spv`：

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

## 要求

1. 在 metallic-roughness 工作流下实现 PBR 材质渲染。
2. 使用 Image Based Lighting（IBL）提供环境光照。
3. 运行时预计算 BRDF LUT、irradiance cube、prefiltered environment cube。
4. 加载 `data/models/cerberus/` 模型与 albedo/normal/ao/metallic/roughness 贴图。
5. 支持实例化渲染（4x4x4）并暴露 exposure / gamma 调节。

## 思路

作业基于 SaschaWillems 的 `pbrtexture` 示例，参考 Epic 的 split-sum IBL 方案。整体分两部分：

1. 预计算阶段（`prepare()` 中一次性完成）：
   - `generateBRDFLUT()`：用全屏三角形把 BRDF 的积分结果烘焙成 512x512 的 R16G16 查找表，横轴 NdotV，纵轴 roughness。
   - `generateIrradianceCube()`：对环境 cube map 做半球卷积，得到低频漫反射 irradiance（64x64，R32G32B32A32，含 mips）。
   - `generatePrefilteredCube()`：用 GGX importance sampling 对环境 cube map 做预过滤，每个 mip 对应一档 roughness（512x512，R16G16B16A16，含 mips）。

2. 渲染阶段：
   - skybox：直接采样原始环境 cube map，做 Uncharted2 tone mapping。
   - pbr：Cook-Torrance BRDF（D_GGX + G_SchlicksmithGGX + F_Schlick）计算直接光，再用 prefiltered cube + BRDF LUT 组合出 IBL 的 specular，用 irradiance cube 提供 diffuse。

## 要点

### Split-Sum IBL

Epic 的近似把环境光积分拆成两项：

```text
∫ L * BRDF * cos dΩ  ≈  prefilteredEnv(R, roughness) * (F0 * scale + bias)
                                                      └─ 来自 BRDF LUT
```

- `prefilteredReflection()` 根据 roughness 在 prefiltered cube 的 mip 间插值采样。
- `texture(samplerBRDFLUT, vec2(NdotV, roughness)).rg` 给出 scale / bias。

### PBR 主光照

fragment shader 对 4 盏直接光累加 `specularContribution()`：

```text
D = D_GGX(dotNH, roughness)
G = G_SchlicksmithGGX(dotNL, dotNV, roughness)
F = F_Schlick(dotNV, F0)
spec = D * F * G / (4 * dotNL * dotNV)
kD = (1 - F) * (1 - metallic)
color = (kD * albedo / PI + spec) * dotNL
```

F0 非金属取 0.04，金属取 albedo。

### 法线贴图与实例化

vertex shader 读取 `TANGENT` 构造 TBN 把 normal map 还原到世界空间。实例化通过第二个 vertex binding（`VK_VERTEX_INPUT_RATE_INSTANCE`）传入 `inInstancePos`，4x4x4 共 64 个 cerberus 实例。

### Tone Mapping

最终颜色做 Uncharted2 tone mapping + gamma 校正：

```glsl
color = Uncharted2Tonemap(color * exposure);
color = color * (1.0 / Uncharted2Tonemap(vec3(11.2)));
color = pow(color, vec3(1.0 / gamma));
```

## 修改文件

- `homework/homework5/homework5.cpp`
- `data/homework/shaders/glsl/homework5/skybox.vert`
- `data/homework/shaders/glsl/homework5/skybox.frag`
- `data/homework/shaders/glsl/homework5/pbrtexture.vert`
- `data/homework/shaders/glsl/homework5/pbrtexture.frag`
- `data/homework/shaders/glsl/homework5/genbrdflut.vert`
- `data/homework/shaders/glsl/homework5/genbrdflut.frag`
- `data/homework/shaders/glsl/homework5/filtercube.vert`
- `data/homework/shaders/glsl/homework5/irradiancecube.frag`
- `data/homework/shaders/glsl/homework5/prefilterenvmap.frag`
- 对应的 `.spv` 文件
