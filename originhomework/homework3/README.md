# GAMES106 Homework 3 - Mesh Simplification (QEM)

> 基于 [GAMES106-HW5](https://github.com/Chaphlagical/GAMES106-HW5) 适配

## 作业简介

使用 **二次误差度量 (Quadric Error Metrics, QEM)** 算法实现边折叠 (Edge Collapse) 网格简化。

### 三个实验任务

| 任务 | 模式 | 说明 |
|------|------|------|
| Task 1 | `Position` | 基本 QEM 网格简化（仅几何位置） |
| Task 2 | `PositionNormal` | 考虑法线属性的网格简化 |
| Task 3 | `PositionNormalUV` | 考虑法线 + UV 的网格简化 |

## 与其他作业的区别

本作业 **不依赖** Vulkan / SaschaWillems 框架，是独立项目：
- **可视化**: libigl (glfw + imgui)
- **模型 I/O**: assimp (支持 obj/glTF/glbf 等格式)
- **半边结构**: UHEMesh (默认) 或 OpenMesh (可选)

## 目录结构

```
homework3/
├── CMakeLists.txt          # 独立构建配置
├── README.md               # 本文件
├── HW5_Readme.pdf          # 原始作业要求 PDF
├── src/
│   ├── main.cpp            # 入口
│   ├── application.cpp/h    # ImGui UI + 场景管理
│   ├── assimp_helper.cpp/h # 模型加载/保存封装
│   └── mesh_reduction.cpp/h # 简化接口（委托给 QEM 类）
├── include/
│   ├── QEMUHEMesh.h        # QEM 实现 (UHEMesh 半边)
│   ├── QEMOpenMesh.h       # QEM 实现 (OpenMesh 半边，可选)
│   ├── QEMDebug.h          # 调试辅助
│   └── UHEMesh/            # 头文件半边库 (header-only)
│       ├── *.h
│       └── *.inl
├── cmake/                  # FetchContent 模块
│   ├── libigl.cmake
│   ├── assimp.cmake
│   └── openmesh.cmake
├── debug-model/            # 调试用模型
│   ├── qem-simple.obj      # 4 个三角形的 Quad
│   ├── qem-grid-*.obj      # 网格测试模型
│   ├── qem-test-fixed.obj  # 基础简化测试
│   └── qem-debug-normal-curved.obj  # 法线测试模型
└── img/                    # 参考效果截图
```

## 构建方式

### 方式一：独立构建（推荐）

```powershell
cd homework3
mkdir build && cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

### 方式二：从主项目根目录构建

在主项目 CMake 配置时，homework3 会作为子目录自动加入：
```powershell
# 根目录 build 目录下会生成 GAMES106-HW3.exe
```

### 编译选项

| 选项 | 默认值 | 说明 |
|------|--------|------|
| `HW3_USE_UHEMESH` | ON | 使用 UHEMesh 半边结构 |
| `HW3_USE_OPENMESH` | OFF | 改用 OpenMesh（与上者互斥） |

示例：启用 OpenMesh 版本
```bash
cmake .. -DHW3_USE_UHEMESH=OFF -DHW3_USE_OPENMESH=ON
```

## 运行

程序启动后：
1. 按 `Ctrl+O` 或菜单加载 `.obj/.glb/.gltf` 模型文件
2. 在右侧面板选择简化模式 (Method 1/2/3)
3. 设置目标面数比例 (Ratio, 如 0.5 = 保留 50% 面数)
4. 点击 **Reduction** 执行简化

### libigl 快捷键

| 按键 | 功能 |
|------|------|
| 拖拽 | 旋转场景 |
| `L` | 切换线框模式 |
| `T` | 切换实体填充 |
| `O` | 切换正交/透视投影 |
| `<` / `>` | 切换多个模型 |
| `Z` | 重置视角 |

## 需要实现的核心算法

### TODO: `DoSimplification()` 函数 (`include/QEMUHEMesh.h`)

核心 QEM 边折叠流程：

1. **初始化**：为每个顶点计算基本二次误差矩阵 \(K_p\)
2. **建堆**：对每条可折叠边 \((v_0, v_1)\) 计算收缩代价
3. **迭代**：
   - 取代价最小的边
   - 执行 `CollapseEdge()`
   - 更新受影响边的代价
4. **终止**：面数 <= targetFaceCount

详细算法参考论文: *Garland & Heckbert 1997 "Surface Simplification Using Quadric Error Metrics"*

## 测试模型推荐

| 模型 | 用途 |
|------|------|
| `debug-model/qem-simple.obj` | 最简单验证：4 三角形 Quad |
| `debug-model/qem-grid-3.obj` | 小规模网格调试 |
| `debug-model/qem-test-fixed.obj` | 基础简化正确性 |
| `debug-model/qem-debug-normal-curved.obj` | 法线保持效果对比 |
| [DamagedHelmet.glb](https://github.com/KhronosGroup/glTF-Sample-Models) | 最终效果展示 |

## 外部依赖

| 库 | 来源 | 许可证 |
|----|------|--------|
| [libigl v2.4.0](https://github.com/libigl/libigl) | FetchContent 自动拉取 | MPL2 |
| [assimp v5.2.5](https://github.com/assimp/assimp) | FetchContent 自动拉取 | BSD-3-Clause |
| [UHEMesh](https://github.com/Ubpa/UHEMesh) | 项目自带 header-only | - |
| [Eigen](http://eigen.tuxfamily.org) | libigl 传递依赖 | MPL2 |
