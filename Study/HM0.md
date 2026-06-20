# HM0：Vulkan 基础三角形

# 作业内容

- 目标：熟悉 GAMES106 作业框架和 Vulkan 编译运行环境，最后在窗口中显示一个彩色三角形。
- HM0 位于：
  - `homework/homework0/homework0.cpp`
  - `data/homework/shaders/glsl/homework0/homework0.vert`
  - `data/homework/shaders/glsl/homework0/homework0.frag`
- 这个作业更像 Vulkan 入门模板：代码量很长，但核心目标很明确，就是完成一条最基础的 graphics pipeline。

作业要求本身比较简单：

```text
编译工程
运行 homework0
看到三角形
理解基础 Vulkan 绘制流程
```

HM0 最终画面应该类似 README 里的 `screenshots/triangle.jpg`：背景清屏后，屏幕中央出现一个 RGB 顶点插值的三角形。

# 配置与运行

## 依赖检查

HM0 和 HM1 一样，依赖 CMake、MSVC、Windows SDK、Vulkan SDK。

建议检查：

```powershell
where cmake
where glslangValidator
```

如果 `glslangValidator` 找不到，一般是 Vulkan SDK 的 `Bin` 目录没有加入 PATH。

## VSCode 配置

打开项目根目录：

```text
G:\Git\games106
```

VSCode 里执行：

```text
CMake: Configure
CMake: Set Build Target -> homework0
CMake: Build
```

等价命令：

```powershell
cmake -S . -B build
cmake --build build --target homework0 --config Debug
```

运行：

```powershell
.\build\bin\Debug\homework0.exe --shaders glsl
```

HM0 关闭了 UI overlay：

```cpp
settings.overlay = false;
```

所以它不依赖 `Roboto-Medium.ttf`，比 HM1 更适合作为最小环境测试。

## Shader 编译

HM0 读取的是：

```text
data/homework/shaders/glsl/homework0/homework0.vert.spv
data/homework/shaders/glsl/homework0/homework0.frag.spv
```

如果修改 shader，重新编译：

```powershell
glslangValidator -V data\homework\shaders\glsl\homework0\homework0.vert -o data\homework\shaders\glsl\homework0\homework0.vert.spv
glslangValidator -V data\homework\shaders\glsl\homework0\homework0.frag -o data\homework\shaders\glsl\homework0\homework0.frag.spv
```

## VSCode 调试配置

可以在 `.vscode/launch.json` 中加入：

```json
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "Run homework0",
      "type": "cppvsdbg",
      "request": "launch",
      "program": "${workspaceFolder}/build/bin/Debug/homework0.exe",
      "args": ["--shaders", "glsl"],
      "cwd": "${workspaceFolder}",
      "console": "externalTerminal"
    }
  ]
}
```

# 框架阅读

## 工程入口

`homework/CMakeLists.txt` 中的作业列表包含：

```cmake
set(HOMEWORKS
	homework0
	homework1
	homework2
	homework4
	homework5
)
```

所以 CMake 会生成 `homework0` 可执行目标。

Windows 下 HM0 自己写了 `WinMain`，入口流程：

```cpp
vulkanExample = new VulkanExample();
vulkanExample->initVulkan();
vulkanExample->setupWindow(hInstance, WndProc);
vulkanExample->prepare();
vulkanExample->renderLoop();
```

这里 `initVulkan()` 和 `setupWindow()` 来自 `VulkanExampleBase`，HM0 自己重点实现 `prepare()` 之后的绘制资源。

## prepare 流程

HM0 的核心准备函数：

```cpp
void prepare()
{
	VulkanExampleBase::prepare();
	prepareSynchronizationPrimitives();
	prepareVertices(USE_STAGING);
	prepareUniformBuffers();
	setupDescriptorSetLayout();
	preparePipelines();
	setupDescriptorPool();
	setupDescriptorSet();
	buildCommandBuffers();
	prepared = true;
}
```

这基本就是 Vulkan 画一个三角形的标准最小流程：

```text
base 初始化 swapchain/render pass/framebuffer
创建同步对象
创建 vertex/index buffer
创建 uniform buffer
创建 descriptor set layout
创建 graphics pipeline
创建 descriptor pool / descriptor set
录制 command buffer
进入 render loop
```

# 实现

## 准备：顶点数据

HM0 的顶点结构非常简单：

```cpp
struct Vertex {
	float position[3];
	float color[3];
};
```

实际三角形顶点：

```cpp
std::vector<Vertex> vertexBuffer =
{
	{ {  1.0f,  1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } },
	{ { -1.0f,  1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } },
	{ {  0.0f, -1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } }
};
```

索引：

```cpp
std::vector<uint32_t> indexBuffer = { 0, 1, 2 };
```

也就是说最终就是一个 indexed triangle。

## 实现方法 1：Vertex / Index Buffer

HM0 使用 staging buffer：

```cpp
#define USE_STAGING true
```

流程是：

```text
创建 host visible staging buffer
map memory
memcpy 顶点/索引数据
创建 device local vertex/index buffer
用 command buffer 执行 vkCmdCopyBuffer
释放 staging buffer
```

为什么要 staging？

- CPU 能直接写 host visible memory。
- GPU 访问 device local memory 更快。
- 所以先写 staging，再复制到 device local，是 Vulkan 中静态几何数据的常见做法。

## 实现方法 2：Uniform Buffer

vertex shader 需要三个矩阵：

```glsl
layout (binding = 0) uniform UBO
{
	mat4 projectionMatrix;
	mat4 modelMatrix;
	mat4 viewMatrix;
} ubo;
```

C++ 侧对应：

```cpp
struct {
	glm::mat4 projectionMatrix;
	glm::mat4 modelMatrix;
	glm::mat4 viewMatrix;
} uboVS;
```

更新方式：

```cpp
uboVS.projectionMatrix = camera.matrices.perspective;
uboVS.viewMatrix = camera.matrices.view;
uboVS.modelMatrix = glm::mat4(1.0f);
```

然后 map uniform buffer，把 `uboVS` 复制进去。

这里使用的是：

```text
VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT
VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
```

所以写入后不需要手动 flush。

## 实现方法 3：Descriptor Set

descriptor set layout 表示 shader 需要什么资源。HM0 只有一个 UBO：

```text
set 0, binding 0: uniform buffer
```

流程：

```text
setupDescriptorSetLayout()
setupDescriptorPool()
setupDescriptorSet()
```

核心关系：

```text
descriptor set layout: 声明 shader 接口
descriptor pool: 分配 descriptor set 的池子
descriptor set: 真正绑定 uniformBufferVS.descriptor
pipeline layout: 把 descriptor set layout 接到 pipeline 上
```

## 实现方法 4：Graphics Pipeline

HM0 的 pipeline 创建比较“手写”，没有大量依赖 helper，适合看 Vulkan pipeline 状态。

主要状态包括：

```text
Input Assembly: triangle list
Rasterization: fill, no cull
Color Blend: disabled
Depth Stencil: depth test/write enabled
Multisampling: 1 sample
Viewport/Scissor: dynamic
Vertex Input: position + color
Shader Stages: vertex + fragment
```

顶点输入要和 shader 对齐：

```cpp
vertexInputAttributs[0].location = 0; // position
vertexInputAttributs[1].location = 1; // color
```

shader 中也正好是：

```glsl
layout (location = 0) in vec3 inPos;
layout (location = 1) in vec3 inColor;
```

这一点在 Vulkan 里非常硬：location、format、offset 对不上，轻则画面不对，重则 validation 报错。

## 实现方法 5：Shader

vertex shader：

```glsl
outColor = inColor;
gl_Position = ubo.projectionMatrix * ubo.viewMatrix * ubo.modelMatrix * vec4(inPos.xyz, 1.0);
```

fragment shader：

```glsl
outFragColor = vec4(inColor, 1.0);
```

所以颜色来自顶点颜色，并由光栅化阶段自动插值。

## 实现方法 6：Command Buffer

HM0 为每个 swapchain framebuffer 录制一个 command buffer：

```text
begin command buffer
begin render pass
set viewport
set scissor
bind descriptor set
bind pipeline
bind vertex buffer
bind index buffer
draw indexed
end render pass
end command buffer
```

关键 draw call：

```cpp
vkCmdDrawIndexed(drawCmdBuffers[i], indices.count, 1, 0, 0, 1);
```

这里 `indices.count` 是 3，所以画出一个三角形。

## 实现方法 7：同步

HM0 没有完全依赖 base class 的同步封装，而是自己创建：

```cpp
VkSemaphore presentCompleteSemaphore;
VkSemaphore renderCompleteSemaphore;
std::vector<VkFence> queueCompleteFences;
```

一帧的同步逻辑：

```text
acquire swapchain image
等待当前 command buffer 对应 fence
提交 command buffer，等待 presentCompleteSemaphore
提交完成后 signal renderCompleteSemaphore
present 时等待 renderCompleteSemaphore
```

这部分很啰嗦，但它是 Vulkan 和 OpenGL 最大的心智差别之一：同步需要显式写出来。

# 测试

## 编译测试

```powershell
cmake --build build --target homework0 --config Debug
```

成功后应生成：

```text
build/bin/Debug/homework0.exe
```

## 运行测试

```powershell
.\build\bin\Debug\homework0.exe --shaders glsl
```

观察结果：

- 程序窗口可以打开。
- 背景是深蓝色清屏色。
- 屏幕中央显示一个 RGB 插值三角形。
- 没有 UI overlay。

如果运行失败，优先检查：

1. `data/homework/shaders/glsl/homework0/homework0.vert.spv` 是否存在。
2. `data/homework/shaders/glsl/homework0/homework0.frag.spv` 是否存在。
3. 是否使用了错误 shader 参数，比如 `--shaders hlsl` 但没有同步改 HLSL。
4. Vulkan SDK / 显卡驱动是否正常。

# 提高

## 1. 改变三角形顶点

可以修改 `prepareVertices()` 中的三个顶点位置，观察 NDC 坐标和投影矩阵如何影响最终画面。

例如把顶点改小：

```cpp
{ {  0.5f,  0.5f, 0.0f }, { 1.0f, 0.0f, 0.0f } },
{ { -0.5f,  0.5f, 0.0f }, { 0.0f, 1.0f, 0.0f } },
{ {  0.0f, -0.5f, 0.0f }, { 0.0f, 0.0f, 1.0f } }
```

可以更直观地看到顶点坐标和屏幕范围的关系。

## 2. 加旋转动画

当前 model matrix 是单位矩阵：

```cpp
uboVS.modelMatrix = glm::mat4(1.0f);
```

可以让它随时间旋转，然后每帧更新 uniform buffer：

```cpp
uboVS.modelMatrix = glm::rotate(glm::mat4(1.0f), time, glm::vec3(0.0f, 0.0f, 1.0f));
```

这可以帮助理解 uniform buffer 和 command buffer 的关系。因为 uniform buffer 内容可以更新，不一定要重录 command buffer。

## 3. 开启 Validation Layer

可以把：

```cpp
#define ENABLE_VALIDATION false
```

改成：

```cpp
#define ENABLE_VALIDATION true
```

或者运行时加：

```powershell
.\build\bin\Debug\homework0.exe --validation
```

这样可以看到更多 Vulkan 使用错误提示。

# 相关知识

## Vulkan 最小绘制链路

```text
Instance
PhysicalDevice
LogicalDevice
Queue
Swapchain
RenderPass
Framebuffer
Buffer
DescriptorSet
Pipeline
CommandBuffer
Semaphore/Fence
Present
```

HM0 基本上把这条链路都走了一遍。

## Staging Buffer

staging buffer 是 CPU 到 GPU 传数据的中转站：

```text
CPU writes host-visible memory
GPU copies to device-local memory
Draw uses device-local memory
```

静态顶点、索引、纹理都常用这种方式上传。

## Descriptor

descriptor 是 shader 访问资源的桥：

```text
shader binding -> descriptor set layout -> descriptor set -> actual buffer/image
```

HM0 只有一个 UBO，所以 descriptor 部分比较清晰，适合初学时反复看。

## Pipeline State Object

Vulkan pipeline 把很多状态提前固定：

```text
shader
vertex input
input assembly
rasterization
depth stencil
color blend
multisampling
dynamic states list
```

相比 OpenGL 的状态机，Vulkan 要提前规划更多，但运行时切换更明确。

# 后记

HM0 看起来只是画一个三角形，但它其实是整个课程作业的环境验证关卡。只要 HM0 能跑，说明：

```text
CMake 配置没问题
Vulkan SDK 没问题
shader 路径没问题
swapchain / render pass / pipeline 基础链路没问题
```

后面的 HM1、HM2、HM4、HM5 都是在这套基础设施上继续加功能。HM0 最适合用来定位“环境问题”和“Vulkan 基础流程问题”：如果 HM0 都跑不起来，先别急着查复杂渲染逻辑，优先看 SDK、shader、驱动和 CMake 配置。
