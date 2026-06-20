# games106 

现代图形绘制流水线原理与实践，作业框架。

这个fork来自[SaschaWillems/Vulkan: Examples and demos for the new Vulkan API (github.com)](https://github.com/SaschaWillems/Vulkan) 在这个项目中有非常多的example可以学习。在学习一个API的时候，代码示例永远是最好的老师。本课程的作业需要在已有的代码示例中做修改。

## Build

详情可以查看项目原来的 [BUILD文档](./BUILD.md) ，可以在Windows/Linux/Andorid/macOS/iOS中构建

### 环境要求

- **CMake** >= 3.16（homework3 需要 >= 3.16）
- **Vulkan SDK**（homework0/1/2/4/5 需要）
- **支持 Vulkan 的 GPU**，且 homework2 需要 `VK_NV_shading_rate_image` 扩展（NVIDIA Turing 及以上）
- 首次构建 homework3 时需要网络（FetchContent 拉取 libigl + assimp）

> 框架默认选择 GPU index 0 创建设备。如果你的 index 0 是集显且不支持所需扩展，可在运行时通过 `--gpu <index>` 参数指定其他 GPU，或修改 `base/vulkanexamplebase.cpp` 中的设备选择逻辑。

### 快速构建（全部作业）

#### 1. 主项目（homework0/1/2/4/5，Vulkan 框架）

```bash
cmake -S . -B build
cmake --build build --config Debug
```

Windows 上生成的可执行文件位于 `build/bin/Debug/`（或 `build/bin/Release/`，取决于 config）。

#### 2. homework3（独立，libigl + assimp）

homework3 由于依赖的 imgui 版本与主项目 `external/imgui` 冲突，**不能**用 `add_subdirectory` 集成进主项目构建树，必须独立构建。可通过 `HW3_OUTPUT_TO_MAIN_BIN` 选项将 exe 输出到主项目 `build/bin/` 目录下，方便统一管理。

```bash
cmake -S homework/homework3 -B homework/homework3/build -DHW3_OUTPUT_TO_MAIN_BIN=ON
cmake --build homework/homework3/build --config Release
```

首次构建会下载 libigl + assimp（约 200MB），后续构建不需要网络。依赖缓存位于 `homework/homework3/build/_deps/`。

### 运行所有作业

所有 exe 都输出到 `build/bin/` 下：

| 作业 | 可执行文件 | 运行命令 |
|------|-----------|----------|
| homework0 | `build/bin/Debug/homework0.exe` | `./build/bin/Debug/homework0.exe --shaders glsl` |
| homework1 | `build/bin/Debug/homework1.exe` | `./build/bin/Debug/homework1.exe --shaders glsl` |
| homework2 | `build/bin/Debug/homework2.exe` | `./build/bin/Debug/homework2.exe --shaders glsl` |
| homework3 | `build/bin/Release/GAMES106-HW3.exe` | 见下方 homework3 专项说明 |
| homework4 | `build/bin/Debug/homework4.exe` | `./build/bin/Debug/homework4.exe --shaders glsl` |
| homework5 | `build/bin/Debug/homework5.exe` | `./build/bin/Debug/homework5.exe --shaders glsl` |

> homework0/1/2/4/5 是 Vulkan 作业，**必须在项目根目录运行**（找 shader 和资源）。homework3 是独立的 libigl 作业，工作目录应指向 `homework/homework3/debug-model`。

---

## HomeWork

作业的课程代码在 `./homework` 目录下，shader 在 `./data/homework/shaders` 下。上传作业也按照一样的文件结构。上传对应的文件即可。

### originhomework（原始未实现作业模板）

`originhomework/` 目录存放的是各作业**原始未实现**的框架代码，供后续 fork 本仓库的同学作为做题起点：

- `homework0/1/2/4/5`：来自上游作业仓库的初始版本（Vulkan 框架），尚未实现作业要求。
- `homework3/`：QEM 网格简化作业的待实现模板，`include/QEMUHEMesh.h` 中的 `DoSimplification()` 留空并附带算法步骤提示。

做题时，把 `originhomework/` 下对应作业的文件复制到 `homework/` 中，然后在 `homework/` 里实现即可。`homework/` 目录是已完成的参考实现。

> 注意：`originhomework/CMakeLists.txt` 是独立的作业模板清单（仅含 homework0/1/2/4/5，homework3 独立构建），不要直接用于构建主工程。主工程构建用根目录的 `homework/CMakeLists.txt`。

### 作业提交

课程学生注册方法：登录 [http://cn.ces-alpha.org/course/register/GAMES106/](http://cn.ces-alpha.org/course/register/GAMES106/) 注册账号，填写个人信息，输入验证码ilovegraphics，即可进入课程主页，查看并提交作业

---

### homework0 — 环境熟悉

**代码位置**：`homework/homework0/homework0.cpp`
**Shader**：`data/homework/shaders/glsl/homework0/`
**可执行文件**：`build/bin/Debug/homework0.exe`

作业0，作为一个熟悉编译环境的课程作业。最后显示一个三角形。有兴趣可以尝试在Android或者iOS上运行。

![triangle](./screenshots/triangle.jpg)

---

### homework1 — GLTF Loading 扩展

**代码位置**：
- `homework/homework1/homework1.cpp` — 主逻辑
- `homework/homework1/homework1.h`
**Shader**：`data/homework/shaders/glsl/homework1/mesh.vert` / `mesh.frag`
**可执行文件**：`build/bin/Debug/homework1.exe`

作业1，扩展GLTF loading。作业1提供了一个gltf显示的demo，只支持静态模型，以及颜色贴图。作业1需要在这个基础上进行升级。

#### 作业要求
1. 作业要求的gltf文件已经上传到了 `data/buster_drone/busterDrone.gltf`
2. 支持gltf的骨骼动画。
3. 支持gltf的PBR的材质，包括法线贴图。
4. 必须在homework1的基础上做修改，提交其他框架的代码算作不合格。
5. 进阶作业：增加一个Tone Mapping的后处理pass。增加GLTF的滤镜功能。tonemap选择ACES实现如下。这个实现必须通过额外增加一个renderpass的方式实现。
```c++
// tonemap 所使用的函数
float3 Tonemap_ACES(const float3 c) {
    // Narkowicz 2015, "ACES Filmic Tone Mapping Curve"
    // const float a = 2.51;
    // const float b = 0.03;
    // const float c = 2.43;
    // const float d = 0.59;
    // const float e = 0.14;
    // return saturate((x*(a*x+b))/(x*(c*x+d)+e));

    //ACES RRT/ODT curve fit courtesy of Stephen Hill
	float3 a = c * (c + 0.0245786) - 0.000090537;
	float3 b = c * (0.983729 * c + 0.4329510) + 0.238081;
	return a / b;
}
```

直接运行会不成功缺少GLTF模型。以及字体文件。根据[文档](./data/README.md)下载 [https://vulkan.gpuinfo.org/downloads/vulkan_asset_pack_gltf.zip](https://vulkan.gpuinfo.org/downloads/vulkan_asset_pack_gltf.zip) 并且解压到./data文件夹中

下面是相关的资料：

- GLTF格式文档 [https://github.com/KhronosGroup/glTF](https://github.com/KhronosGroup/glTF)
- 带动画的GLTF模型已经上传到了目录 `data/buster_drone/busterDrone.gltf`。这个gltf文件来自于 [https://github.com/GPUOpen-LibrariesAndSDKs/Cauldron-Media/tree/v1.0.4/buster_drone](https://github.com/GPUOpen-LibrariesAndSDKs/Cauldron-Media/tree/v1.0.4/buster_drone)
  - Buster Drone by LaVADraGoN, published under a Attribution-NonCommercial 4.0 International (CC BY-NC 4.0) license
  - 作者存放在sketchfab上展示的页面 [https://sketchfab.com/3d-models/buster-drone-294e79652f494130ad2ab00a13fdbafd](https://sketchfab.com/3d-models/buster-drone-294e79652f494130ad2ab00a13fdbafd)
- 完成这个作业需要额外学习的内容，都可以在作业框架下找到示例代码用于学习和参照（example code 是学习一个api最好的老师）
  - 骨骼动画在这个工程下有可以学习的样例 `examples/gltfskinning/gltfskinning.cpp`
  - PBR材质 
    - 直接光照 `examples/pbrbasic/pbrbasic.cpp` 
    - 环境光照 `examples/pbribl/pbribl.cpp`

---

### homework2 — Content & Motion Adaptive Variable Rate Shading

**代码位置**：
- `homework/homework2/homework2.cpp` — 主逻辑
- `homework/homework2/homework2.h`
**Shader**：`data/homework/shaders/glsl/homework2/scene.vert` / `scene.frag`
**可执行文件**：`build/bin/Debug/homework2.exe`
**参考论文**：[data/Visually Lossless Content and Motion Adaptive Shading in Games.pdf](./data/Visually%20Lossless%20Content%20and%20Motion%20Adaptive%20Shading%20in%20Games.pdf)

扩展 `homework/homework2`（来自 `examples/variablerateshading`）中的示例，使得 shading rate 可以根据绘制结果本身的频率动态调整，从而在不影响整体绘制质量的前提下，减少着色率。

可以阅读并参考 "Visually Lossless Content and Motion Adaptive Shading in Games" 中的描述，完成：
1. Content Adaptive Variable Shading Rate (CAVSR)
2. Motion Adaptive Variable Shading Rate (MAVSR)

> 注意：本作业依赖 `VK_NV_shading_rate_image` 扩展，必须在 NVIDIA 独显上运行（集显不支持）。

---

### homework3 — 网格简化 QEM（独立作业）

> **此作业独立于 Vulkan 框架，构建方式与其他作业不同，请仔细阅读。**

**代码位置**：
- `homework/homework3/include/QEMUHEMesh.h` — **核心：QEM 算法实现**（`DoSimplification()` 函数）
- `homework/homework3/src/application.cpp` — libigl viewer + ImGui UI
- `homework/homework3/src/mesh_reduction.cpp` — 三个简化入口函数
- `homework/homework3/src/assimp_helper.cpp` — assimp 模型 IO 封装
- `homework/homework3/include/UHEMesh/` — 半边数据结构库（header-only）
**原始作业要求**：[homework/homework3/HW5_Readme.pdf](./homework/homework3/HW5_Readme.pdf)
**可执行文件**：`build/bin/Release/GAMES106-HW3.exe`
**详细笔记**：[Study/HM3.md](./Study/HM3.md)

homework3 比较独立，作业的框架代码以及作业要求来自：[GAMES106-HW5](https://github.com/Chaphlagical/GAMES106-HW5)。这是一个基于 QEM（Quadric Error Metrics）的网格简化作业，使用 libigl（可视化）+ assimp（模型 IO）+ UHEMesh（半边结构），不涉及 Vulkan。

#### 作业要求（三个 Task）

| Task | 模式 | 说明 |
|------|------|------|
| 1 | Position | 仅保持位置，4×4 quadric 矩阵 |
| 2 | PositionNormal | 额外保持法线，避免着色失真 |
| 3 | PositionNormalUV | 额外保持 UV，避免纹理滑移 |

对应 UI 里的三个按钮：`Reduction`、`ReductionWithAppearancePresentation`、`ReductionWithUVMap`。

#### 为什么不能和主项目一起构建

homework3 用 FetchContent 拉取 libigl v2.4.0，它会带来新版 imgui backends（使用 `BackendRendererUserData`、`FramebufferScale` 等 API）。但主项目 `external/imgui/imgui.h` 是较老版本，没有这些成员。如果把 homework3 用 `add_subdirectory` 集成进主项目 build 树，会导致 imgui 编译失败，**影响其他所有作业**。

因此 homework3 **独立构建**，只通过 `HW3_OUTPUT_TO_MAIN_BIN` 选项把 exe 输出到主项目 `build/bin/` ，和其他作业放在一起。`homework/CMakeLists.txt` 里 homework3 被注释掉，不会进入主项目构建。

#### 配置与构建

```bash
cmake -S homework/homework3 -B homework/homework3/build -DHW3_OUTPUT_TO_MAIN_BIN=ON
cmake --build homework/homework3/build --config Release
```

输出：`build/bin/Release/GAMES106-HW3.exe`

#### 运行

```bash
# 在项目根目录下，工作目录指向 debug-model（有 6 个调试用 OBJ 模型）
cd homework/homework3/debug-model
../../build/bin/Release/GAMES106-HW3.exe
```

操作流程：
1. **Load Scene** → 勾选 Triangulate → Load → 选择 `debug-model/` 下的 OBJ（如 bunny.obj）
2. **Scene Info** 查看原始顶点/面数
3. **Mesh Reduction** → 选 Config（Reduction / ReductionWithAppearancePresentation / ReductionWithUVMap）→ 拖 Ratio（如 0.5）→ 点 Reduction
4. 观察简化后网格：面数按比例减少，外形基本保持
5. **Color Config** 切换 Texture/Mesh/Submesh 查看简化效果

#### 核心实现说明

`include/QEMUHEMesh.h` 的 `DoSimplification(mode, targetFaceCount)` 已实现完整 QEM 算法：

1. **初始化 quadric**：每个顶点的 4×4 quadric = 所有相邻面平面方程 quadric 之和
2. **优先队列**：所有边按折叠代价入最小堆
3. **迭代折叠**：取最小代价边 → `CollapseEdge` → 新顶点用最优位置 → 更新受影响边代价
4. **stale entry 处理**：`isInHeap` 标记 + 代价比较，避免优先队列里旧条目

三种模式的代价组成：
- Position：仅位置 quadric
- PositionNormal：+ 法线 quadric × 100 权重
- PositionNormalUV：+ UV quadric × 50 权重

> 如果只改了 `QEMUHEMesh.h`，重新编译很快（只编译 mesh_reduction.cpp）。依赖（libigl/assimp）首次拉取后缓存在 `homework/homework3/build/_deps/`，后续构建不需要网络。

---

### homework4 — Cube Map 纹理与环境反射

**代码位置**：`homework/homework4/homework4.cpp`（单文件，无头文件）
**Shader**：复用基础示例 `data/shaders/glsl/texturecubemap/`（skybox.vert/frag、reflect.vert/frag）
**可执行文件**：`build/bin/Debug/homework4.exe`
**详细笔记**：[Study/HM4.md](./Study/HM4.md)

扩展 `homework/homework4`（来自 `example/texturecubemap`）中的示例。

作业要求：
1. 修改函数 `void loadCubemap(std::string filename, VkFormat format, bool forceLinearTiling)`。示例中的 `textures/cubemap_yokohama_rgba.ktx` 是一张 RGBA8 的 ktx 图，使用任意平台支持的压缩格式压缩，比如 BC7，ASTC，或者 ETC2 等等之类的压缩格式。把这张 RGBA 格式的图片压缩成压缩纹理。

> 注意：HM4 用 `getShadersPath()`（不是 `getHomeworkShadersPath()`）加载 shader，所以作业目录下没有 shader 文件夹，改 shader 要去 `data/shaders/glsl/texturecubemap/`。

---

### homework5 — PBR Texture 简化

**代码位置**：`homework/homework5/homework5.cpp`（单文件）
**Shader**：`data/homework/shaders/glsl/homework5/`
**可执行文件**：`build/bin/Debug/homework5.exe`
**详细笔记**：[Study/HM5.md](./Study/HM5.md)

扩展 `homework/homework5`（来自 `example/pbrtexture`）中的示例。

作业要求：

通过简化 shader 使帧率分别提升 10% 和 20%，提交简化前后的 shader 代码对比和时间对比。

---

## 学习笔记

`Study/` 目录下有每个作业的详细笔记：

| 文件 | 内容 |
|------|------|
| [00_写在前面_环境配置与调试.md](./Study/00_写在前面_环境配置与调试.md) | 环境配置总览 |
| [01_全作业配置流程与踩坑总结.md](./Study/01_全作业配置流程与踩坑总结.md) | 配置流程与踩坑 |
| [02_HM要求核查与关键实现点.md](./Study/02_HM要求核查与关键实现点.md) | 各作业要求核查 |
| [HM0.md](./Study/HM0.md) | homework0 笔记 |
| [HM1.md](./Study/HM1.md) | homework1 笔记 |
| [HM2.md](./Study/HM2.md) | homework2 笔记 |
| [HM3.md](./Study/HM3.md) | homework3 笔记（QEM 网格简化） |
| [HM4.md](./Study/HM4.md) | homework4 笔记 |
| [HM5.md](./Study/HM5.md) | homework5 笔记 |
