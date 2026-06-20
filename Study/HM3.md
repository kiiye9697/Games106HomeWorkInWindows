# HM3：网格简化（QEM 二次误差度量）

# 作业内容

- 目标：实现基于 Quadric Error Metrics (QEM) 的网格简化算法，支持三种属性保持模式。
- HM3 位于：
  - `homework/homework3/`（独立于 Vulkan 框架）
  - 核心实现：`include/QEMUHEMesh.h` 的 `DoSimplification()`
  - 框架代码：`src/application.cpp`、`src/mesh_reduction.cpp`
- 这个作业不用 Vulkan，用 libigl（可视化）+ assimp（模型 IO）+ UHEMesh（半边数据结构），是一个纯粹的几何处理作业。

作业要求（来自 `HW5_Readme.pdf`）：

```text
Task 1: Position        — 仅保持位置，4x4 quadric
Task 2: PositionNormal  — 额外保持法线
Task 3: PositionNormalUV — 额外保持 UV
```

对应 UI 里的三个按钮：`Reduction`、`ReductionWithAppearancePresentation`、`ReductionWithUVMap`。

HM3 最终效果：载入一个 OBJ 模型，拖动 Ratio 滑块（0~1），点击 Reduction 后网格面数按比例减少，外观尽可能保持不变。

# 配置与运行

## 依赖检查

HM3 依赖 CMake、MSVC，以及通过 FetchContent 自动拉取的：

```text
libigl  v2.4.0   — 几何处理 + glfw/imgui viewer
assimp  v5.2.5   — 模型导入导出
UHEMesh          — header-only 半边库（已内置 include/UHEMesh/）
```

拉取需要网络（GitHub），本机走 Clash 代理 `127.0.0.1:7890`：

```powershell
$env:HTTPS_PROXY='http://127.0.0.1:7890'
$env:HTTP_PROXY='http://127.0.0.1:7890'
```

## 构建

HM3 独立于主项目构建，但通过 `HW3_OUTPUT_TO_MAIN_BIN` 选项把 exe 输出到主项目 `build/bin/`，和其他作业放一起：

```powershell
$env:HTTPS_PROXY='http://127.0.0.1:7890'
cmake -S homework/homework3 -B homework/homework3/build -DHW3_OUTPUT_TO_MAIN_BIN=ON
cmake --build homework/homework3/build --config Release
```

成功输出：

```text
GAMES106-HW3.exe -> G:\Git\games106\build\bin\Release\GAMES106-HW3.exe
```

注意：HM3 不能集成进主项目 build 树（`add_subdirectory`），因为主项目 `external/imgui/` 是老版本，与 libigl 拉的新版 imgui backends API 冲突（`BackendRendererUserData`、`FramebufferScale` 等成员不存在）。所以 `homework/CMakeLists.txt` 里 homework3 被注释掉，单独构建。

## 运行

```powershell
.\build\bin\Release\GAMES106-HW3.exe
```

工作目录应指向 `homework/homework3/debug-model/`（CMake 已设 `VS_DEBUGGER_WORKING_DIRECTORY`），里面有 6 个调试用 OBJ 模型。也可以用 UI 的 Load 按钮载入任意模型。

## 调试配置

`.vscode/launch.json`：

```json
{
  "version": "0.2.0",
  "configurations": [
    {
      "name": "Run homework3",
      "type": "cppvsdbg",
      "request": "launch",
      "program": "${workspaceFolder}/build/bin/Release/GAMES106-HW3.exe",
      "args": [],
      "cwd": "${workspaceFolder}/homework/homework3/debug-model",
      "console": "externalTerminal"
    }
  ]
}
```

# 框架阅读

## 工程结构

```text
homework/homework3/
├── CMakeLists.txt          构建配置（FetchContent + 输出重定向）
├── include/
│   ├── QEMUHEMesh.h        ← 核心：QEM 类 + DoSimplification()
│   ├── QEMDebug.h          日志宏
│   └── UHEMesh/            半边库（Ubpa::HEMesh）
├── src/
│   ├── main.cpp            入口
│   ├── application.cpp     libigl viewer + ImGui UI
│   ├── mesh_reduction.cpp  三个 Reduction 函数（调用 QEM）
│   └── assimp_helper.cpp   assimp 封装
├── debug-model/            6 个 OBJ 调试模型
└── img/                    参考效果图
```

## 数据流

```text
assimp 加载文件 → Mesh (V/F/N/UV)
    ↓
QEM::ImportMesh() → HEMesh (半边结构)
    ↓
QEM::DoSimplification(mode, targetFaceCount)
    ↓
QEM::ExportMesh() → Mesh
    ↓
libigl viewer 显示
```

`Mesh` 结构（`assimp_helper.h`）：

```cpp
struct Mesh {
    Eigen::MatrixXd V;   // 顶点位置 Nx3
    Eigen::MatrixXi F;   // 面索引 Mx3
    Eigen::MatrixXd N;   // 法线 Nx3
    Eigen::MatrixXd UV;  // UV Nx2
    int texture = -1;
    std::vector<overlayEdge> overlayEdges;  // 边界高亮
};
```

## UHEMesh 半边结构

UHEMesh 是 Ubpa 的 header-only 半边库，模板化设计：

```cpp
class V : public TVertex<Traits>   // 顶点：pos/normal/uv + quadric
class E : public TEdge<Traits>     // 边：EdgeCost
class P : public TPolygon<Traits>  // 面（三角形）
class H : public THalfEdge<Traits> // 半边
```

关键 API：

```cpp
heMesh.Vertices()          // 所有顶点
heMesh.Edges()             // 所有边（返回 random_set，有 contains()）
heMesh.Polygons()          // 所有面
heMesh.IsCollapsable(e)    // 边是否可折叠
heMesh.CollapseEdge(e, pos, normal, uv)  // 折叠边，返回新顶点
v->OutHalfEdges()          // 顶点的出半边
p->AdjHalfEdges()          // 面的相邻半边（遍历可得顶点）
```

注意：`Edges()` 返回的是 `random_set`（有 `contains()`），但 `.vec()` 返回 `std::vector`（没有 `contains()`，要用 `std::find`）。

# 实现

## 核心：QEM 算法原理

QEM（Quadric Error Metrics）由 Garland & Heckbert 1997 提出。核心思想：

1. 每个顶点维护一个 4×4 对称矩阵 `K`（quadric），编码“该顶点到所有相邻面平面的距离误差”
2. 边 `(v0, v1)` 折叠到新顶点 `v` 时，误差 = `v^T · (K0 + K1) · v`
3. 选误差最小的边优先折叠，直到达到目标面数

面平面的 quadric：对三角形 `(p0, p1, p2)`，法线 `n`，平面方程 `n·x + d = 0`：

```text
K = p · p^T    其中 p = (n.x, n.y, n.z, d)
```

顶点的 quadric = 所有相邻面 quadric 之和。

最优折叠位置：最小化 `v^T · K · v`（约束 `v.w = 1`），解线性方程组 `A · v = b`，其中 `A` 是 `K` 的左上 3×3，`b = -K[0:3, 3]`。

## 实现 1：Quadric 数据结构

```cpp
struct Quadric {
    Eigen::Matrix4d K;  // 4x4 对称矩阵

    double evaluate(const Eigen::Vector3d& v) const {
        Eigen::Vector4d p(v.x(), v.y(), v.z(), 1.0);
        return p.transpose() * K * p;
    }

    static Quadric FromPlane(Eigen::Vector3d p0, Vector3d p1, Vector3d p2) {
        Quadric q;
        Vector3d n = ((p1-p0).cross(p2-p0)).normalized();
        double d = -n.dot(p0);
        Vector4d p(n.x(), n.y(), n.z(), d);
        q.K = p * p.transpose();
        return q;
    }
};
```

顶点扩展：

```cpp
class V : public TVertex<Traits> {
    Vector3d pos, normal;
    Vector2d uv;
    Quadric quadric;           // 位置 quadric（所有模式）
    Matrix3d normalQuadric;    // 法线 quadric（PositionNormal+）
    Matrix2d uvQuadric;        // UV quadric（PositionNormalUV）
};
```

边扩展：

```cpp
struct EdgeCost {
    double cost;
    Vector3d optimalPos, optimalNormal;
    Vector2d optimalUV;
};
class E : public TEdge<Traits> {
    EdgeCost costData;
    bool isInHeap;  // 优先队列有效性标记
};
```

## 实现 2：DoSimplification 主流程

```cpp
bool DoSimplification(SimplificationMode mode, int targetFaceCount) {
    // 1. 初始化每个顶点的 quadric
    InitVertexQuadrics(mode);

    // 2. 初始化所有边的代价，入优先队列（最小堆）
    std::priority_queue<pair<double, E*>, ..., greater<>> pq;
    for (E* e : heMesh.Edges()) {
        ComputeEdgeCost(e, mode);
        e->isInHeap = true;
        pq.push({e->costData.cost, e});
    }

    // 3. 迭代折叠最小代价边
    while (面数 > target && !pq.empty()) {
        auto [cost, e] = pq.top(); pq.pop();
        // 跳过 stale 条目（已被标记无效或代价已变）
        if (!e->isInHeap) continue;
        if (fabs(e->costData.cost - cost) > 1e-6) continue;
        if (!heMesh.IsCollapsable(e)) continue;

        // 收集受影响边（v0/v1 的相邻边），标记 stale
        // 调用 CollapseEdge，新顶点用 optimalPos/Normal/UV
        // 重新计算受影响边的代价，入队
    }
}
```

关键：`isInHeap` 标记解决 stale entry 问题。折叠后旧边的代价会变化，队列里还存着旧代价，通过比较 `e->costData.cost` 与弹出值判断是否 stale。

## 实现 3：InitVertexQuadrics

```cpp
void InitVertexQuadrics(SimplificationMode mode) {
    for (V* v : Vertices()) { v->quadric = {}; v->normalQuadric = Zero; v->uvQuadric = Zero; }

    for (P* p : Polygons()) {
        // 通过 AdjHalfEdges 取三角形三个顶点
        auto hes = p->AdjHalfEdges();
        V *v0 = hes[0]->Origin(), *v1 = hes[1]->Origin(), *v2 = hes[2]->Origin();

        Quadric faceQ = Quadric::FromPlane(v0->pos, v1->pos, v2->pos);
        v0->quadric += faceQ; v1->quadric += faceQ; v2->quadric += faceQ;

        if (mode >= PositionNormal) {
            // 法线 quadric：边长加权，惩罚法线偏差
            AddNormalQuadric(v0, v1, ...); AddNormalQuadric(v1, v2, ...); ...
        }
        if (mode >= PositionNormalUV) {
            // UV quadric：边长加权，惩罚 UV 偏差
            AddUVQuadric(v0, v1, ...); ...
        }
    }
}
```

注意：Polygon 没有 `AdjVertices()`，要通过 `AdjHalfEdges()` 遍历半边再取 `Origin()`。

## 实现 4：ComputeEdgeCost

```cpp
void ComputeEdgeCost(E* e, SimplificationMode mode) {
    V* v0 = e->HalfEdge()->Origin();
    V* v1 = e->HalfEdge()->Pair()->Origin();

    Matrix4d K = v0->quadric.K + v1->quadric.K;

    // 解 A·v = b 求最优位置（A = K 左上3x3）
    Vector3d optPos;
    if (!SolveOptimalPosition(K, optPos)) {
        optPos = (v0->pos + v1->pos) * 0.5;  // 奇异时退化为中点
    }

    // 钳制到边线段上，避免数值漂移
    Vector3d dir = v1->pos - v0->pos;
    double t = clamp((optPos - v0->pos).dot(dir.normalized()), 0, 1);
    optPos = v0->pos + t * dir;

    // 位置代价
    double posCost = v0->quadric.evaluate(optPos) + v1->quadric.evaluate(optPos);

    // 属性插值
    Vector3d optNormal = (v0->normal + v1->normal).normalized();
    Vector2d optUV = (v0->uv + v1->uv) * 0.5;

    // 法线/UV 偏差代价（加权）
    double normalCost = ...; normalCost *= 100.0;  // 强权重保持外观
    double uvCost = ...;     uvCost *= 50.0;

    e->costData.cost = posCost + normalCost + uvCost;
    e->costData.optimalPos = optPos;
    // ...
}
```

法线/UV 代价的大权重（100/50）是经验值，确保外观保持模式不会为了省位置误差而破坏法线/UV 连续性。

## 实现 5：三种模式差异

| 模式 | quadric | 代价组成 | 用途 |
|------|---------|----------|------|
| Position | 4x4 K | 仅位置 | Task 1，几何简化 |
| PositionNormal | + 3x3 normalQ | 位置 + 法线×100 | Task 2，保持着色外观 |
| PositionNormalUV | + 2x2 uvQ | 位置 + 法线×100 + UV×50 | Task 3，保持纹理映射 |

`mesh_reduction.cpp` 的三个函数对应调用三种模式：

```cpp
MeshReduction::Reduction(...)                     → Position
MeshReduction::ReductionWithAppearancePresentation(...) → PositionNormal
MeshReduction::ReductionWithUVMap(...)             → PositionNormalUV
```

# 测试

## 编译测试

```powershell
$env:HTTPS_PROXY='http://127.0.0.1:7890'
cmake -S homework/homework3 -B homework/homework3/build -DHW3_OUTPUT_TO_MAIN_BIN=ON
cmake --build homework/homework3/build --config Release
```

成功输出：

```text
GAMES106-HW3.exe -> build\bin\Release\GAMES106-HW3.exe (6.7MB)
```

## 运行测试

```powershell
.\build\bin\Release\GAMES106-HW3.exe
```

操作流程：

1. Load Scene → 勾选 Triangulate → 载入 `debug-model/` 下的 OBJ（如 bunny.obj）
2. Scene Info 查看原始面数
3. Mesh Reduction → 选 Config → 拖 Ratio（如 0.5）→ 点 Reduction
4. 观察简化后网格：面数减半，外形基本保持
5. Color Config 切换 Texture/Mesh/Submesh 查看简化效果

预期：

- Position 模式：几何形状保持，但法线/纹理可能扭曲
- PositionNormal：着色更平滑，高光连续性更好
- PositionNormalUV：纹理映射不滑移，贴图对齐更好

如果 Ratio 太小（如 0.05）网格会严重失真，这是 QEM 的极限。

# 相关知识

## QEM 的最优位置求解

最小化 `E(v) = v^T K v`（`v = (x,y,z,1)`）等价于对 `x,y,z` 求偏导为零：

```text
∂E/∂x = 0   ∂E/∂y = 0   ∂E/∂z = 0
```

得到 `A · [x,y,z]^T = b`，其中 `A = K[0:3, 0:3]`，`b = -K[0:3, 3]`。如果 `A` 可逆直接解；奇异时退化为中点或端点。这就是 `SolveOptimalPosition` 做的事。

## 半边结构的边折叠

`CollapseEdge(e)` 是半边结构最复杂的操作之一：

- 删除边 `e` 的两个半边
- 合并 `v0, v1` 为新顶点 `v`
- 如果 `e` 两侧是三角形（degree=3），删除这两个三角形，并把对边合并
- 更新所有指向 `v0/v1` 的半边的 Origin

UHEMesh 的 `IsCollapsable` 检查拓扑合法性（避免产生非流形），必须先调用。

## stale entry 问题

优先队列不支持高效更新。折叠一条边后，相邻边的代价会变，但旧代价还在队列里。解决方案：

1. 弹出时检查 `isInHeap` 标记（折叠时置 false）
2. 检查代价是否匹配（`fabs(cost - e->costData.cost) > eps` 则 stale）
3. 不匹配就跳过，继续弹下一个

这是惰性删除法，比每次更新都重排队列高效。

## 为什么不能集成进主项目

主项目 `external/imgui/imgui.h` 是较老版本（没有 `BackendRendererUserData`、`FramebufferScale` 等成员），而 libigl v2.4.0 FetchContent 拉的 imgui backends 是新版，API 不兼容。集成会导致 imgui 编译失败。所以 HM3 保持独立构建，仅通过 `RUNTIME_OUTPUT_DIRECTORY` 把 exe 输出到主项目 `build/bin/`。

# 后记

HM3 是整个 GAMES106 里唯一不涉及 Vulkan 的作业，纯粹考察几何处理基础。QEM 算法本身不复杂（一个 4×4 矩阵 + 优先队列），但半边结构的边折叠操作容易出错：拓扑合法性检查、stale entry 处理、属性插值是三个主要坑。

法线/UV 保持模式没有标准答案，作业要求里只说“保持外观”，具体权重和 quadric 形式可以自己设计。我用的是边长加权的法线/UV quadric + 大权重（100/50），简单但有效。更精确的做法是把法线也当成 4D 齐次坐标做完整 quadric（Garland 1999 的扩展），但实现复杂度高很多。

调试时用 `debug-model/` 里的小模型（bunny、cube 等）先验证算法正确性，再用大模型测性能。Ratio 从 0.5 开始观察，逐步降低看失真临界点。
