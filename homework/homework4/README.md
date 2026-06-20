# Homework4: Cube Map 纹理与环境反射

## 编译运行

本工程使用 CMake 生成平台工程，资源路径通过 `VK_EXAMPLE_DATA_DIR` 指向仓库的 `data/` 目录。

Windows 示例：

```powershell
cmake -S . -B build
cmake --build build --target homework4 --config Debug
.\build\bin\Debug\homework4.exe
```

本作业复用基础示例的 `texturecubemap` shader，不需要额外编译 homework4 专属 shader：

```text
data/shaders/glsl/texturecubemap/skybox.vert.spv
data/shaders/glsl/texturecubemap/skybox.frag.spv
data/shaders/glsl/texturecubemap/reflect.vert.spv
data/shaders/glsl/texturecubemap/reflect.frag.spv
```

如需修改这些 shader，重新编译：

```powershell
glslangValidator -V data\shaders\glsl\texturecubemap\skybox.vert -o data\shaders\glsl\texturecubemap\skybox.vert.spv
glslangValidator -V data\shaders\glsl\texturecubemap\skybox.frag -o data\shaders\glsl\texturecubemap\skybox.frag.spv
glslangValidator -V data\shaders\glsl\texturecubemap\reflect.vert -o data\shaders\glsl\texturecubemap\reflect.vert.spv
glslangValidator -V data\shaders\glsl\texturecubemap\reflect.frag -o data\shaders\glsl\texturecubemap\reflect.frag.spv
```

## 要求

1. 加载并显示 KTX 格式的 cube map 纹理。
2. 用 cube map 渲染天空盒背景。
3. 对场景中的 3D 物体做环境反射。
4. 支持切换不同物体、调节 LOD bias、开关 skybox。

## 思路

作业基于 SaschaWillems 的 `texturecubemap` 示例。Vulkan 中 cube map 由 6 个面组成，通过 `VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT` + `arrayLayers = 6` + `VK_IMAGE_VIEW_TYPE_CUBE` 创建。每个 mip level 的每个 face 各对应一个 `VkBufferImageCopy` 区域，从 staging buffer 一次性上传。

渲染分两条 pipeline：

1. skybox：用 cube.gltf 当作背景立方体，`cullMode = FRONT`，关闭深度写入，view matrix 去掉平移分量，让天空盒始终包围相机。
2. reflect：对 sphere/teapot/torusknot/venus 等物体，在 fragment 阶段用 `reflect(viewDir, normal)` 采样 cube map，叠加 Blinn-Phong 漫反射和高光。

## 要点

### Cube Map 加载

`loadCubemap()` 读取 `data/textures/cubemap_yokohama_rgba.ktx`：

```text
ktxTexture -> staging buffer -> vkCmdCopyBufferToImage
  每个 face 的每个 mip level 一个 VkBufferImageCopy
  imageSubresource.baseArrayLayer = face
  imageSubresource.mipLevel = level
```

sampler 使用 `VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE` 和各向异性过滤，view 类型为 `VK_IMAGE_VIEW_TYPE_CUBE`。

### 天空盒

skybox shader 把顶点位置直接当作 cube map 采样方向：

```glsl
outUVW = inPos;
gl_Position = ubo.projection * ubo.model * vec4(inPos, 1.0);
```

C++ 侧把 view matrix 的平移清零，使背景不随相机平移而移动。

### 环境反射

reflect shader 计算：

```glsl
vec3 cI = normalize(inPos);
vec3 cR = reflect(cI, normalize(inNormal));
cR = vec3(ubo.invModel * vec4(cR, 0.0));
cR.xy *= -1.0;  // 适配 Vulkan cube map 坐标系
vec4 color = texture(samplerColor, cR, ubo.lodBias);
```

再叠加 ambient + diffuse + specular 形成最终颜色。

### 物体切换与 LOD

UI overlay 提供：

```text
Object type -> sphere / teapot / torusknot / venus
LOD bias     -> [0, mipLevels]
Skybox       -> on/off
```

切换物体或 skybox 会重录 command buffer；调节 LOD bias 只更新 uniform buffer。

## 修改文件

- `homework/homework4/homework4.cpp`
- `data/shaders/glsl/texturecubemap/skybox.vert`
- `data/shaders/glsl/texturecubemap/skybox.frag`
- `data/shaders/glsl/texturecubemap/reflect.vert`
- `data/shaders/glsl/texturecubemap/reflect.frag`
- 对应的 `.spv` 文件
