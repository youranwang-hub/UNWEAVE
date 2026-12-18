# UNWEAVE · 解构空间

一款用 C++17 和 raylib 编写的三维解谜游戏。旋转立方体，找出能沿自身路径退出的箭头，逐步清空整个空间。

![主线第 19 关，左侧是三维局面，右侧是当前箭头间的依赖关系](docs/images/campaign.png)

上图中，14 号和 13 号之间的虚线表示钥匙条件。即使 13 号前方已经空了，也要先抽走 14 号才能解锁它。实线则表示路径上的物理阻挡。抽走一根箭头或改变方向后，右侧的图会随局面更新。

## 从闯关到自己设计关卡

- **主线闯关**共有 5 章 25 关。除了判断空间遮挡，还要考虑有限次数的反向、钥匙解锁、共生箭头同步移动和指定出口。可以用提示、撤销和重试探索不同顺序，进度和星级保存在本地。
- **自由解构**可以调整空间尺寸、填充率、转折倾向和随机种子，生成新局面。也可以在编辑器里逐格绘制箭头，验证设计后自己试玩。
- **空间解析**从屏幕右侧展开。单击三维箭头或图中节点，可以对照查看前置关系。收起侧栏后，画面恢复为常规的游戏信息。

| 自由解构 · 配置生成参数 | 箭头编辑 · 绘制三维路径 |
| --- | --- |
| ![设置尺寸、填充率和种子](docs/images/sandbox.png) | ![带坐标刻度的三维箭头编辑器](docs/images/editor.png) |

右键拖动旋转视角，中键拖动平移，滚轮缩放。通常左键单击尝试抽离，右键单击可反向的箭头改变方向。展开空间解析后，左键单击选中，双击才尝试抽离。

## 项目背景

这是数据结构实训结课项目。

## 实现笔记

最值得区分的两个问题是「现在能不能动」和「接下来能不能解完」。前者靠逐格模拟，后者需要结合整个局面的依赖关系和剩余反向次数。

| 模块 | 实现思路 |
| --- | --- |
| [箭头运动](src/engine/movement.cpp) | 关卡用有序坐标保存折线路径。模拟时将路径放入 `std::deque`，每步移去尾格、加入新头格，让后续各段沿原路径前进。 |
| [空间占用](src/core/model.cpp) | 将三维坐标映射到一维数组，用箭头编号记录占用者。模拟会检查中途经过的格子，整次抽离合法后才提交状态。 |
| [有向依赖图](src/algorithms/topology.cpp) | 用邻接表和入度记录先后关系。若 A 挡住 B，则连边 A → B。钥匙条件单独标记，便于在图中区分阻挡原因。 |
| [自动求解](src/algorithms/solver.cpp) | 方向固定时用拓扑排序并验证顺序。存在可反向箭头时，用位掩码记录移除和方向状态，执行 0–1 BFS。抽离代价为 0，反向代价为 1，优化目标是反向次数。 |
| [关卡生成](src/algorithms/generator.cpp) | 普通关卡按插入顺序的逆序构造参考解，再用运动规则回放验证。[组合关卡](src/algorithms/composite_generator.cpp)加入特殊约束后重新验证。 |

依赖图只描述当前方向下的关系。反向可能改变阻挡链，所以出现环时，仍有可能通过反向解开。状态搜索受箭头数、节点数和时间预算限制，达到上限时返回 `TIMEOUT`，与确认无解的 `UNSOLVABLE` 分开处理。

## 在 Windows 上构建

使用 Visual Studio 2022 或 Build Tools，安装「使用 C++ 的桌面开发」组件和 CMake 3.20 以上版本。图形界面需要支持 OpenGL 3.3 的驱动。首次配置会联网获取 raylib 5.5 和 nlohmann/json 3.11.3。

在项目根目录打开 Developer PowerShell，执行以下命令。

```powershell
cmake -S . -B build-game -G "Visual Studio 17 2022" -A x64 -DUNWEAVE_BUILD_GAME=ON -DBUILD_TESTING=ON
cmake --build build-game --config Release --parallel 2
.\build-game\Release\unweave_game.exe
```

构建后也可以双击根目录的 `启动游戏.bat`。移动程序时请保留同目录的 `data` 文件夹，里面有实际关卡、字体和音频。

### 测试

```powershell
ctest --test-dir build-game -C Release --output-on-failure
```

[测试用例](tests)覆盖运动与碰撞、特殊约束、求解与生成、存档和主线关卡等。仅调试规则时可以关闭 `UNWEAVE_BUILD_GAME`，避免构建图形界面。

## 资源署名

背景音乐为 Erik Satie 的《Gymnopédie No. 1》，由 Kevin MacLeod 编曲并演奏，采用 CC BY 4.0 授权。详见[音频来源与许可](data/audio/CREDITS.md)及[字体说明](data/fonts/README.md)。
