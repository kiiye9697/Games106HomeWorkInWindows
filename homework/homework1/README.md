# Homework1: glTF Animation and PBR

## 编译运行

本工程使用 CMake 生成平台工程，资源路径通过 `VK_EXAMPLE_DATA_DIR` 指向仓库的 `data/` 目录。

Windows 示例：

```powershell
cmake -S . -B build
cmake --build build --target homework1 --config Debug
.\build\bin\Debug\homework1.exe
```

shader 是离线编译的 SPIR-V。修改 GLSL 后需要重新生成对应的 `.spv`：

```powershell
glslangValidator -V data\homework\shaders\glsl\homework1\mesh.vert -o data\homework\shaders\glsl\homework1\mesh.vert.spv
glslangValidator -V data\homework\shaders\glsl\homework1\mesh.frag -o data\homework\shaders\glsl\homework1\mesh.frag.spv
```

## 要求

1. 在 `homework/homework1` 原有简化 glTF loader 基础上实现，不替换为其它完整框架。
2. 加载并显示 `data/buster_drone/busterDrone.gltf`。
3. 支持 glTF 动画。实现包含节点 TRS 动画，并兼容带 `skin` 的蒙皮动画路径。
4. 支持 glTF metallic-roughness PBR 材质，读取 base color、metallic-roughness、normal、occlusion、emissive 贴图。
5. 支持法线贴图，顶点阶段传递 tangent，片元阶段构造 TBN 矩阵。

## 思路

原始 hm1 只读取 position、normal、uv、baseColorTexture，并在 fragment shader 中做简单 Blinn-Phong。改造时保留单文件 loader 结构，只扩展必要的 glTF 数据：

1. 节点从固定 `matrix` 改为 `translation + rotation + scale + matrix` 的组合，动画更新时直接覆盖 TRS。
2. 加入 `AnimationSampler` 和 `AnimationChannel`，每帧按当前时间在线性关键帧之间插值，更新目标节点。
3. 加入 `Skin` 和 joint matrix SSBO。带 skin 的节点绑定自身 joint buffer；无 skin 的节点绑定一个 identity dummy buffer，让同一套 shader 也能处理 Buster Drone 这种节点动画模型。
4. 材质不再只绑定一张 base color，而是为每个 material 分配一个 descriptor set，包含 5 个 sampler：base color、metallic-roughness、normal、occlusion、emissive。
5. 绘制每个 primitive 时用 push constant 传节点最终矩阵和材质因子，用 descriptor set 绑定当前材质贴图。

## 要点

### glTF 动画

`loadAnimations()` 读取 sampler 的输入时间和输出值；`updateAnimation()` 用 `frameTimer` 推进时间，并对 `translation`、`rotation`、`scale` 分别做 `mix` 或 `slerp`。

Buster Drone 文件含 animation 但没有 `JOINTS_0/WEIGHTS_0`，所以它主要依赖节点层级动画。为此 command buffer 在动画更新后会重录，使 push constant 中的节点矩阵更新到 GPU 命令中。

### 蒙皮兼容

如果模型含 `skins`，`loadSkins()` 会读取 joint 节点和 inverse bind matrices，并创建 storage buffer。`updateJoints()` 计算：

```cpp
jointMatrix = inverse(meshNodeWorld) * jointWorld * inverseBindMatrix
```

vertex shader 根据 `JOINTS_0` 和 `WEIGHTS_0` 混合 joint matrices。没有 skin 的模型使用 identity matrix，不影响普通节点动画。

### PBR 材质

fragment shader 使用 Cook-Torrance 模型：

```text
D: GGX normal distribution
G: Schlick-GGX geometry term
F: Schlick Fresnel
```

glTF metallic-roughness 贴图中 `B` 通道为 metallic，`G` 通道为 roughness；它们再乘以材质因子。base color 和 emissive 按 sRGB 转线性空间，最终做 ACES tone mapping 和 gamma correction。

### 法线贴图

顶点读取 `TANGENT`，shader 中构造：

```glsl
T = tangent.xyz
B = cross(N, T) * tangent.w
TBN = mat3(T, B, N)
```

normal map 从 `[0, 1]` 还原到 `[-1, 1]` 后乘以 TBN，得到世界空间法线。

## 修改文件

- `homework/homework1/homework1.cpp`
- `data/homework/shaders/glsl/homework1/mesh.vert`
- `data/homework/shaders/glsl/homework1/mesh.frag`
- `data/homework/shaders/glsl/homework1/mesh.vert.spv`
- `data/homework/shaders/glsl/homework1/mesh.frag.spv`
