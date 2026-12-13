# UNWEAVE · 解构空间

三维蛇形空间解谜课程设计。通过观察空间阻挡，按合法顺序抽离箭头，结合反向、钥匙、共生和出口约束完成解构。

**交接基线：2026-12-07。** 当前具有阶段00–09的实现，阶段10全面测试与最终交付尚未完成。“约80%”是团队工作量估计，不是测试覆盖率或全部需求完成率。

## 新成员阅读顺序

1. 本文：环境、构建、运行。
2. [HANDOVER](docs/HANDOVER.md)：现状、风险、接手步骤。
3. [TASK_ASSIGNMENT](docs/TASK_ASSIGNMENT.md)：自己的可修改范围与验收。
4. [ARCHITECTURE](docs/ARCHITECTURE.md)、[CONTRIBUTING](CONTRIBUTING.md)、[TEST_PLAN](docs/TEST_PLAN.md)。
5. [PRESENTATION_GUIDE](docs/PRESENTATION_GUIDE.md)：汇报与演示。

[PROJECT_SPEC.md](PROJECT_SPEC.md)是统一需求依据，[DEVELOPMENT_PLAN.md](DEVELOPMENT_PLAN.md)是阶段执行计划；计划中的要求不等于代码已实现。当前事实及限制以交接文档的状态表为准，有冲突先提Issue确认，不自行改玩法。

## 当前功能

- 主线5章25关，顺序解锁、最高星级记录、有限反向/提示/撤销、暂停、重开、继续存档。
- 解构实验室 · 空间创造：四档预设、自定义参数、种子输入/复制、真实可解性验证及质量筛选。高质量候选可能生成失败，允许换种子。
- 三个展示关卡：主菜单“习作1/2/3”，种子105、112、126。
- 解构实验室 · 算法分析：基于同一空间及当前剩余状态展示真实拓扑/0-1 BFS事件、依赖图联动、deque、占用数组、解操作回放与解构报告；不回写自由挑战进度。
- 连续管道动画、双主题、特殊机制标记、粒子、免费署名授权钢琴音乐、原创柔和提示音及独立音量。

**仍有边界**：中文字体未随仓库提供；透明排序为对象级；无阴影贴图；搜索有规模/时间限制；后台取消不是强制终止；全新机器的端到端安装尚需团队确认。详见HANDOVER。

## 技术与目录

C++17、STL、CMake≥3.20、CTest；图形raylib **5.5**，应用序列化nlohmann/json **3.11.3**。不使用第三方解谜器/物理引擎；测试是自定义可执行程序+CTest，未引入Catch2。

| 路径 | 职责 |
|---|---|
| `src/core`、`src/engine`、`src/algorithms` | 独立领域数据、运动、依赖图、生成、求解 |
| `src/application` | 控制器、撤销、存储、质量筛选、实验室调度 |
| `src/rendering` | 界面、摄像机、拾取、GLSL、主题、音频 |
| `data/levels`、`data/showcases` | 必须保留的25+3份实际关卡JSON |
| `data/fonts/glyphs.txt` | 必须保留的中文字符集合，不是字体文件 |
| `tests` | 全部回归程序 |
| `docs` | 团队交接、架构、分工、测试、汇报 |

`build/`、`build-game/`均是本地输出，不提交。游戏CMake选项默认OFF。

## Windows首次构建（PowerShell）

安装Visual Studio 2022或Build Tools，勾选“使用C++的桌面开发”、MSVC、Windows SDK、CMake工具；另需Git。推荐在 **Developer PowerShell for VS 2022** 运行。若普通终端找不到cmake，使用自己的CMake安装路径或VS开发终端，不照抄他人的磁盘路径。

```powershell
git --version
cmake --version
# cd到克隆后的项目根目录；后续命令均在此目录运行
cmake -S . -B build-game -G "Visual Studio 17 2022" -A x64 -DUNWEAVE_BUILD_GAME=ON -DBUILD_TESTING=ON
cmake --build build-game --config Release --parallel 2
ctest --test-dir build-game -C Release --output-on-failure
.\build-game\Release\unweave_game.exe
```

首次配置需要访问固定版本依赖下载地址，随后可复用缓存。图形运行需要OpenGL 3.3驱动；音频设备不可用时游戏保持可用，音频冒烟可能失败。

**中文字体前置条件**：默认使用Windows已安装的`C:/Windows/Fonts/msyh.ttc`；项目不分发微软雅黑。若无此字体，先在`data/fonts/NotoSansSC.ttf`提供自己有合法使用权的兼容字体及授权说明，再构建。缺失两种来源可能启动失败；目前没有自动下载或完整字体回退。

构建后`data`会复制到exe旁。仅更新JSON/字符集合时，若目标未触发重新链接，手动同步：

```powershell
cmake -E copy_directory data build-game/Release/data
```

双击根目录`启动游戏.bat`可运行**已经构建**的Release；脚本不会安装依赖或编译。exe为`<项目根目录>\build-game\Release\unweave_game.exe`。

### 离线与无图形构建

CMake会验证JSON头SHA-256：`9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6`；raylib标签压缩包SHA-256：`00e8a7c85f7a5221e56ee8e4e1c6642b773eae73d29379a91c8ac5149e803f42`。

离线需先准备经核验的同版本JSON头和raylib解压源码，再配置（替换变量为自己的路径，不提交到CMakeLists）：

```powershell
$jsonHeader = (Resolve-Path '<本机json.hpp文件>').Path
$raylibSource = (Resolve-Path '<本机raylib-5.5源码目录>').Path
cmake -S . -B build-game -G "Visual Studio 17 2022" -A x64 -DUNWEAVE_BUILD_GAME=ON "-DUNWEAVE_JSON_HEADER=$jsonHeader" "-DFETCHCONTENT_SOURCE_DIR_RAYLIB=$raylibSource"
```

源码覆盖方式跳过raylib压缩包下载，提供者应自行核验来源。依赖许可证随依赖分发保留；不要上传整个本地下载缓存。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DUNWEAVE_BUILD_GAME=OFF
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
```

无图形仍配置应用层，所以首次也需要JSON头；`unweave_core`自身不引用JSON/raylib。Debug把上述配置名改为Debug；切换生成器应换构建目录。

### 常见故障

- LNK1104/1168无法写exe：关闭正在运行的游戏后再编译。
- 下载/哈希失败：检查网络或按离线方式准备原版本，不删除哈希校验。
- MSBuild无输出：使用正常VS开发终端；本机曾在代理受限环境遇到子进程阻塞，并非已证明源码错误。可诊断性使用`cmake --build build-game --config Release --parallel 2 -- /nr:false`。
- 缺主线/字体：检查exe旁`data`和系统字体，勿只复制exe；不要清空自己的存档来解决构建问题。
- 修改窗口后模型异常：记录窗口尺寸、DPI和截图，按TEST_PLAN反馈。

## 操作与存档

| 操作 | 功能 |
|---|---|
| 左键 / R | 抽离 / 切换反向后点击箭头 |
| 右键拖动 / 中键拖动 / 滚轮 | 旋转 / 平移 / 缩放 |
| F / X / Tab | 默认视角 / 透视 / 在射线命中候选间循环选择 |
| H / Ctrl+Z / Esc | 提示 / 撤销 / 暂停 |

失败抽离计失误，不消耗操作资源；撤销成功反向会返还反向次数，但消耗撤销；提示、失误、累计撤销不被撤销恢复。三星为完成、达到反向与失误目标、未用提示/撤销三个条件；未经最优证明的目标仅称挑战目标。

存档在exe旁`saves/`，JSON版本1；包含当前实际地图和历史操作。备份恢复可能回退到上一稳定状态。备份个人存档再做损坏测试，不把存档作为团队关卡提交。

## 验证与协作

本次模式合并与音频优化已执行 Release 构建、45/45 CTest、统一实验室图形冒烟、原实验室冒烟及音频表现冒烟。验证基于当前 Windows 开发环境，尚未做干净机器安装与人工完整点击验收；不能把自动化结果当作每台新机器已通过。

```powershell
.\build-game\Release\unweave_game.exe --smoke
.\build-game\Release\unweave_game.exe --lab-smoke
.\build-game\Release\unweave_game.exe --unified-smoke
.\build-game\Release\unweave_game.exe --presentation-smoke
```

冒烟创建真实图形/音频环境，使用独立测试存档目录，不是普通无窗口CTest。完整矩阵见[TEST_PLAN](docs/TEST_PLAN.md)。团队仓库为 https://github.com/youranwang-hub/UNWEAVE.git ，交接基准标签为`v0.8.0-baseline`。克隆、分支与PR流程见[CONTRIBUTING](CONTRIBUTING.md)。该标签保留团队协作前版本，当前 main 在其后继续演进。

## 获取团队基线

```powershell
git clone https://github.com/youranwang-hub/UNWEAVE.git
cd UNWEAVE
git fetch origin --tags
git show --no-patch v0.8.0-baseline
git switch -c feat/<issue-id>-<topic> origin/feature/level-generator
```

最后一行须替换个人分支名，并按自己的任务选择algorithm-lab、ui-polish、campaign或level-generator方向。修改后执行测试、提交并推送自己的分支，创建PR；不要直接改写main或移动基线标签。


### 解构实验室统一流程

进入「解构实验室」配置参数并生成，经过真实引擎验证后查看空间概览，选择自由挑战或算法分析。挑战右侧可随时分析当前剩余空间（动画或后台任务结束后可用）。工作台中的算法过程和解操作在副本上回放；返回继续原挑战，资源与撤销记录不受分析影响。「解构报告」提供剩余空间指标及实际求解统计，返回概览可创造下一个空间。


### 背景音乐

钢琴曲《Gymnopedie No. 1》，Erik Satie 作曲、Kevin MacLeod 编配与演奏（incompetech.com），按 CC BY 4.0 使用。来源、授权链接及播放处理说明见 [音乐署名](data/audio/CREDITS.md)。设置中可分别调节背景音乐与提示音。
