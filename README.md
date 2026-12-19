<div align="center">

# UNWEAVE · 解构空间

**在交错之中，寻找秩序**<br>
<sub>THE ART OF UNRAVELING</sub>

一款三维空间解谜游戏。旋转立方体，找出能沿弯折路径退出的箭头。<br>
*A 3D puzzle about tracing paths, untangling dependencies and finding a way out.*

<img src="docs/assets/badges/cpp.svg" alt="C++17"> <img src="docs/assets/badges/raylib.svg" alt="raylib 5.5"> <img src="docs/assets/badges/build.svg" alt="Windows x64 Release 本地构建"> <img src="docs/assets/badges/tests.svg" alt="本地 CTest 47 项通过">

[预览](#preview) · [玩法](#gameplay) · [亮点](#highlights) · [实验室](#lab) · [五项算法](#algorithms) · [架构](#architecture) · [运行](#start) · [分工](#team)

<img src="docs/assets/gifs/extract.gif" width="900" alt="自由挑战实机录制。箭头沿原路径退出，空间解析侧栏随之从八个节点更新为七个节点。">

<sub>自由挑战 · 种子 126　/　[查看静态画面](docs/assets/screenshots/spatial.png)</sub>

</div>

<a id="preview"></a>
## 项目预览 · Preview

| 首页 | 主线闯关 · 第 19 关 |
| --- | --- |
| ![首页和三维预览](docs/assets/screenshots/home.png) | ![空间边界的指定出口与操作区](docs/assets/screenshots/play.png) |
| **自由解构 · 空间生成** | **自定义箭头 · 分层绘制** |
| ![尺寸、填充率、转折倾向和种子](docs/images/sandbox.png) | ![在三维坐标系中编辑箭头](docs/images/editor.png) |
| **空间解析 · 浅色** | **算法实验室 · 深色，开发者模式** |
| ![剩余箭头与物理依赖](docs/assets/screenshots/spatial.png) | ![拓扑排序与事件回放控件](docs/assets/screenshots/lab.png) |

<a id="gameplay"></a>
## 玩法与模式 · Gameplay

**目标是清空整个空间。** 一根箭头由一串相邻的格子组成。抽离时，头部沿当前朝向直走，后面的每一节依次跟进前一节留下的位置。直到尾部也离开边界，这一步才算成功。中途碰撞会回弹，不能先抽出一半给另一根让路。

![主线第一关实机旋转视角，观察投影重叠的三根箭头](docs/assets/gifs/orbit.gif)

**主线闯关**有 5 章 25 关。前五关先练习辨认空间遮挡，第 6 关引入反向，第 11 关开始出现共生组，最后一章组合四种约束。通关得到一星，达到本关的反向和失误目标、全程不用提示与撤销，各可再得一星。

| 机制 | 规则示意 | 对解题顺序的影响 |
| --- | --- | --- |
| [反向箭头](data/levels/6.json) | `尾 ──▶ 头` → `头 ◀── 尾` | 仅带反向能力的箭头能交换首尾，消耗一次反向。身体仍占原来的格子，新头可能从另一面离开。 |
| [条件锁定](data/levels/19.json) | `14 ⇢ 13` | 第 19 关的 13 号需要先移除 14 号。若有多把钥匙，必须全部移除，前方空着也不能提前走。 |
| [共生箭头](data/levels/11.json) | `选 A → A 与 B 同步移动` | 一次操作带动整组。两根各自看起来都能走，若同步移动时迎面相撞，整组仍会失败。 |
| [限制出口](data/levels/16.json) | `边界格 + 朝外方向 → 出口` | 即使路径畅通，穿过错误的面也会失败。先看出口，再决定是否值得反向。 |

**自由解构**可以调节三轴尺寸、目标填充率、转折倾向、长度和特殊规则。生成成功后记录界面显示的实际种子，配合同一版本和参数复现局面。候选未通过验证时程序会尝试后续种子，失败会保留原空间。

也可以打开 **自定义箭头编辑**，先定头部，再沿相邻格逐段画到尾部。验证并保存后即可试玩。这样可以专门搭一个只有两三根箭头的局面，观察一次反向如何改变阻挡关系。

<a id="highlights"></a>
## 设计亮点 · Highlights

- **空间感与规则分开处理。** 屏幕上交叉的两段箭头可能处在不同深度。旋转和透视帮助观察，体素坐标决定碰撞。玩家也可以在编辑器里逐层构造这种遮挡。
- **让阻挡原因可见。** 钥匙、共生、方向和出口会一起影响抽离。点选节点能区分物理阻挡和解锁条件，侧栏随操作刷新，收起后仍在原局面。
- **让生成结果可验证。** 生成器为新局面保留参考解，再用玩家操作所用的运动引擎回放。编辑器也用回放校验手绘关卡。

<a id="lab"></a>
## 从空间解析到算法实验室 · Algorithm Lab

![第 19 关深色视图，选中 13 号，14 号以虚线指向它](docs/images/campaign.png)

**先读图。** 主线和自由挑战都可以从右侧边缘展开「空间解析」。单击三维箭头定位图中节点，点节点也能在场景中找到对应箭头。实线表示物理阻挡，虚线表示钥匙条件，方向都是 **前置 → 依赖方**。上图中先移除 14 号才能解锁 13 号，而 13 号又挡住了 1 号。

**再看执行过程。** [构建游戏](#start)后，使用以下参数启动，进入「自由解构」，在同一空间内切换「自由挑战 / 算法实验室」。默认启动只在游戏中提供轻量的空间解析侧栏。

```powershell
.\build-game\Release\unweave_game.exe --developer
```

| 选项卡 | 可以观察什么 |
| --- | --- |
| 依赖分析 | 选择节点或边看阻挡原因，展开数据结构高级详情，核对坐标、双端队列、占用数组切片和邻接表。 |
| 拓扑排序 | 保持方向不变，观察零入度队列如何初始化、哪个节点被取出，以及后继入度如何变化。 |
| 状态搜索 | 允许在预算内反向，对照移除掩码、方向掩码、队列和累计代价，追踪一个更省反向的状态怎样入队。 |

**算法过程只用于观察。** 它支持单步、连续播放和拖动定位。求解器从真实局面取快照，事件在私有副本中重建，左侧保留挑战局面。相邻搜索事件可能来自不同分支，不能当成一串合法操作。

切到「解操作 · 同步」后，播放会真的抽离或反向，消耗相应资源。回到自由挑战会保留这些变化，共享模式下不能拖动解操作时间轴回退。详见 [会话绑定](src/application/sandbox_session.h) 和 [事件回放](src/application/algorithm_lab.cpp)。

<a id="algorithms"></a>
## 数据建模与五项实现 · Core Algorithms

[数据结构选择](docs/ALGORITHMS.md)从一个具体问题出发。玩家反向时，整根箭头仍占据原来的格子，所以只需切换方向标记。模拟时才按当前方向把路径装入双端队列。撤销需要恢复完整局面，搜索去重则只需比较移除和方向两组位。

设计这套规则时，最重要的区分是 **当前能走、整局有解、反向次数最少**。这三个结论需要不同的证据。

| 实现 | 关键选择 | 能回答的问题 |
| --- | --- | --- |
| [01　存储与运动](docs/ALGORITHMS.md#motion) | 固定路径用 `vector`，模拟身体用 `deque` | 一条折线怎样沿自己的路径退出？ |
| [02　占用与碰撞](docs/ALGORITHMS.md#collision) | 一维数组索引三维体素，动态检查移动线段 | 旧尾格何时可用？两根箭头会不会迎面穿过？ |
| [03　有向依赖图](docs/ALGORITHMS.md#graph) | 共生组收缩为节点，分开记录物理边与逻辑边 | 移走眼前的阻挡后，后面还有谁？ |
| [04　自动求解](docs/ALGORITHMS.md#solver) | 固定方向用 Kahn 排序，可反向时用 0–1 BFS | 能否清空？最少需要反向几次？ |
| [05　可解关卡生成](docs/ALGORITHMS.md#generation) | 逆序构造参考解，加入特殊规则后重新回放 | 怎样证明生成结果至少有一条可执行解？ |

例如，若 A 和 B 互相阻挡，固定方向下的图就有环。反向可能改变其中一条边，所以这个环只能说明**当前方向**有问题。搜索将抽离记为 0、反向记为 1，优先探索反向代价更低的局面。达到搜索限制时保留「尚未确定」的结果。

[阅读五项实现的推导、源码片段与复杂度边界 →](docs/ALGORITHMS.md)

<a id="architecture"></a>
## 系统架构 · Architecture

```mermaid
flowchart TD
    Main["main.cpp"] --> UI["raylib · 场景、拾取与 UI"]
    UI --> Play["GameController · 操作与动画"]
    UI --> Box["SandboxSession · 生成与挑战"]
    UI --> Save["SaveStore · JSON 存档"]
    Box --> Play
    Box --> Lab["AlgorithmLab · 事件与回放"]
    Box --> Gen["生成与质量筛选"]
    Lab --> Solve["拓扑排序 / 0–1 BFS"]
    Play --> Solve
    Gen --> Solve
    Gen --> Move["MovementEngine · 逐格模拟"]
    Play --> Move
    Solve --> Move
    Move --> State["GameState · 箭头与占用网格"]
    Save -->|校验并恢复| Play
```

- **渲染与交互**　[场景视口](src/rendering/scene_viewport.h)把鼠标位置转换为三维射线。拾取结果用于交互，能否移动由整数网格判定。浅色与深色共用同一局面和[主题配置](src/rendering/theme.h)。
- **操作与撤销**　[控制器](src/application/game_controller.cpp)保存操作前的状态快照。撤销一次反向会退回反向次数，同时消耗一次撤销。已使用的提示不会随快照恢复。后台提示返回时还要核对局面版本，只有可执行的建议才扣次数。
- **存档与恢复**　[存储层](src/application/storage.cpp)在程序旁的 `saves/` 写入 JSON，使用临时文件和备份。恢复对局时重放动作，校验结果与保存的箭头状态是否一致。

<a id="start"></a>
## 快速开始 · Getting Started

本地验证环境为 **Windows x64、Visual Studio 2022、Release**。顶部徽章记录这次本地构建与 CTest 结果，不随提交自动更新。其他平台尚未验证。

安装 Git、CMake ≥ 3.20 和 Visual Studio 2022 或 Build Tools，勾选「使用 C++ 的桌面开发」及 Windows SDK。图形界面需要 OpenGL 3.3 驱动。首次配置会下载并校验 nlohmann/json 3.11.3 和 raylib 5.5。

在 Developer PowerShell 中执行以下命令。克隆需要仓库读取权限。

```powershell
git clone https://github.com/youranwang-hub/UNWEAVE.git
cd UNWEAVE
cmake -S . -B build-game -G "Visual Studio 17 2022" -A x64 -DUNWEAVE_BUILD_GAME=ON -DBUILD_TESTING=ON
cmake --build build-game --config Release --parallel 2
ctest --test-dir build-game -C Release --output-on-failure
.\build-game\Release\unweave_game.exe
```

构建后也可双击根目录的 `启动游戏.bat`。脚本只启动已有的 Release 程序。音乐、字体及关卡随 `data/` 一起复制，移动程序时请保留这个目录。

<details>
<summary><b>键鼠操作</b></summary>

| 场景 | 操作 |
| --- | --- |
| 三维视角 | 右键拖动旋转，中键拖动平移，滚轮缩放，F 重置视角 |
| 遮挡较多时 | X 切换透视，开启后 Tab 在光标射线命中的箭头间轮换 |
| 普通挑战 | 左键抽离，右键单击反向。H 请求提示，Ctrl + Z 撤销，Esc 暂停或继续 |
| 自由挑战 | 已选中箭头时，空格尝试抽离，R 尝试反向 |
| 空间解析或实验室 | 三维场景单击选中、双击抽离。图中单击节点，滚轮缩放，中键拖动平移 |
| 自定义编辑 | 左键点格，再次点击尾端或 Enter 完成。Backspace 回退，右键单击删除整根，Page Up / Page Down 切换高度层 |

</details>

<details>
<summary><b>项目目录与常见构建问题</b></summary>

```text
UNWEAVE/
├── CMakeLists.txt
├── 启动游戏.bat
├── src/
│   ├── main.cpp
│   ├── core/          坐标、网格、关卡定义与状态
│   ├── engine/        运动模拟与碰撞判定
│   ├── algorithms/    建图、求解、生成与事件记录
│   ├── application/   会话、编辑器、后台任务与存档
│   └── rendering/     场景、界面、音频与主题
├── data/              levels、showcases、fonts、audio
├── tests/             CTest 注册的测试程序源码
├── scripts/           字体准备脚本
└── docs/              技术说明与展示素材
```

- **找不到 CMake 或生成器**　检查 VS 的 C++ 工作负载和 CMake 工具。更换生成器或架构时请用新的构建目录。
- **只生成了测试程序**　游戏选项默认关闭。重新配置时显式传入 `-DUNWEAVE_BUILD_GAME=ON`。
- **依赖下载失败**　可在配置命令末尾追加 `-DUNWEAVE_JSON_HEADER="D:/deps/json.hpp"` 和 `-DFETCHCONTENT_SOURCE_DIR_RAYLIB="D:/deps/raylib-5.5"`。按本机路径替换，分别指向单头文件和解压后的源码根目录。使用本地 raylib 源码时需自行核对版本。
- **更新关卡后仍看到旧内容**　资源在链接后复制。仅改动数据时可运行 `cmake -E copy_directory data build-game/Release/data`。

</details>

<a id="team"></a>
## 团队与个人贡献 · Contributors

UNWEAVE 是我们五人合作的数据结构实训结课项目。我担任组长，负责前期构思、初版 Demo、自由解构模块、核心算法、UI 设计和项目整合。

- **构思与原型**　我把平面箭头消除的玩法扩展到三维，用初版 Demo 验证视角旋转、空间遮挡和蛇形抽离的交互。
- **核心算法**　我实现了三维箭头的运动模拟、空间占用与碰撞检测、有向依赖图构建和自动求解。玩家操作、提示和解法回放共用同一套运动规则。
- **自由解构与 UI**　我把空间配置、自定义编辑和自由挑战串在同一套界面里。为了让玩家先观察阻挡关系再行动，展开空间解析后，单击选中，双击抽离。
- **项目整合**　我负责将主线、自由解构和算法模块接入同一套游戏流程，统一界面和操作方式。

其他成员负责主线关卡升级与交互优化、关卡难度调整与随机生成、功能测试及答辩演示文稿制作。

背景音乐《Gymnopédie No. 1》由 Erik Satie 作曲、Kevin MacLeod 编曲并演奏，采用 CC BY 4.0 授权。参见[音频署名](data/audio/CREDITS.md)和[字体来源与许可](data/fonts/README.md)。
