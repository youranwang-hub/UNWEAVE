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
- 自由解构支持配置空间、编辑自定义箭头、复制种子和验证可解性。
- 主线与自由挑战共用「空间解析」侧栏。依赖图跟随当前局面更新，收起后恢复原信息区。
- 连续管道动画、双主题、特殊机制标记、粒子、免费署名授权钢琴音乐、原创柔和提示音及独立音量。

**仍有边界**：透明排序为对象级；无阴影贴图；搜索有规模/时间限制；后台取消不是强制终止；全新机器的端到端安装尚需团队确认。详见HANDOVER。

## 技术与目录

C++17、STL、CMake≥3.20、CTest；图形raylib **5.5**，应用序列化nlohmann/json **3.11.3**。不使用第三方解谜器/物理引擎；测试是自定义可执行程序+CTest，未引入Catch2。

| 路径 | 职责 |
|---|---|
| `src/core`、`src/engine`、`src/algorithms` | 独立领域数据、运动、依赖图、生成、求解 |
| `src/application` | 控制器、撤销、存储、质量筛选、实验室调度 |
| `src/rendering` | 界面、摄像机、拾取、GLSL、主题、音频 |
| `data/levels`、`data/showcases` | 必须保留的25+3份实际关卡JSON |
| `data/fonts/` | 随包字体、OFL许可证、来源校验清单及中文字符集合 |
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

**字体资源**：随仓库提供开放许可字体静态子集，无需安装系统字体。品牌使用Space Grotesk衍生字库，中文使用Noto Sans SC（与思源黑体同源）的400/600真实字重，算法数字使用JetBrains Mono衍生字库；字体、来源和OFL许可证须随exe旁的data目录一同保留。详见[data/fonts/README.md](data/fonts/README.md)。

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
- 缺主线/字体：检查exe旁`data`中的主线与随包字体，勿只复制exe；不要清空自己的存档来解决构建问题。
- 修改窗口后模型异常：记录窗口尺寸、DPI和截图，按TEST_PLAN反馈。

## 操作与存档

| 操作 | 功能 |
|---|---|
| 左键单击 / 右键单击箭头 | 抽离 / 反向（仅支持反向的箭头） |
| 右键拖动 / 中键拖动 / 滚轮 | 旋转 / 平移 / 缩放 |
| F / X / Tab | 默认视角 / 透视 / 在射线命中候选间循环选择 |
| H / Ctrl+Z / Esc | 提示 / 撤销 / 暂停 |

失败抽离计失误，不消耗操作资源；撤销成功反向会返还反向次数，但消耗撤销；提示、失误、累计撤销不被撤销恢复。三星为完成、达到反向与失误目标、未用提示/撤销三个条件；未经最优证明的目标仅称挑战目标。

存档在exe旁`saves/`，JSON版本1；包含当前实际地图和历史操作。备份恢复可能回退到上一稳定状态。备份个人存档再做损坏测试，不把存档作为团队关卡提交。

## 验证与协作

本次模式合并与音频优化已执行 Release 构建、46/46 CTest（新增会话隔离测试）、V2工作台及既有统一实验室图形冒烟、原实验室冒烟及音频表现冒烟。验证基于当前 Windows 开发环境，尚未做干净机器安装与人工完整点击验收；不能把自动化结果当作每台新机器已通过。

```powershell
.\build-game\Release\unweave_game.exe --smoke
.\build-game\Release\unweave_game.exe --lab-smoke
.\build-game\Release\unweave_game.exe --unified-smoke
.\build-game\Release\unweave_game.exe --v2-smoke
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


### V2.0 自由解构工作台

首页只保留「主线闯关 CAMPAIGN」与「自由解构 SANDBOX」两个业务入口；玩法和设置位于顶部。主线继续游戏位于章节选择，自由空间首次进入时按存档恢复。

自由解构左侧显示三维空间，右侧提供空间配置和挑战操作。生成失败或取消时保留原空间。替换未完成的挑战前会要求确认。

### 空间解析

主线关卡和自由挑战开始后，点击屏幕右边缘的图标或向左拖出解析面板。拖动中间分隔条调整宽度，拖回右边缘或再次点击图标即可收起。开合面板保留镜头和游戏进度。

| 操作 | 解析收起时 | 解析展开时 |
| --- | --- | --- |
| 左键单击三维箭头 | 尝试抽离 | 选中箭头并查看前置和后继 |
| 左键双击同一三维箭头 | 按普通单击处理 | 尝试抽离 |
| 右键单击箭头 | 尝试反向 | 尝试反向并更新依赖图 |
| 点击图中节点 | — | 定位对应箭头，不执行移动 |

实线表示物理阻挡，虚线表示钥匙条件，连线从前置指向依赖它的箭头。共生组共用节点。图内滚轮缩放，中键拖动平移。主线不标记就绪节点和方向环，自由挑战额外显示这两种标记。查看依赖图不求解，使用提示仍消耗提示次数。

### 开发者入口

运行 `.\build-game\Release\unweave_game.exe --developer`，进入自由解构可查看原算法实验室。拓扑排序、0-1 BFS、事件回放、双端队列、占用数组、邻接表与解构报告保留在此。观察算法事件不走步，手动操作和解操作回放会改变当前挑战的资源、历史和进度。

实际截图、原型对照、测试范围与限制见 [V2验收记录](docs/design/V2_VALIDATION.md)。Windows窗口使用原生像素坐标，避免raylib 5.5高DPI初始缩放在窗口调整后造成绘制与输入不一致。

### 背景音乐

钢琴曲《Gymnopedie No. 1》，Erik Satie 作曲、Kevin MacLeod 编配与演奏（incompetech.com），按 CC BY 4.0 使用。来源、授权链接及播放处理说明见 [音乐署名](data/audio/CREDITS.md)。设置中可分别调节背景音乐与提示音。


### UI/UX专项审查

本轮继续精修入口层级、控件反馈、柔和材质、真实依赖分层与方向环、依赖原因、算法时间轴和步骤说明。最终四状态双主题截图、实测范围及限制见 [UI/UX审查记录](docs/design/UX_REVIEW.md)。因原可执行文件被运行窗口占用，本机最终验收产物暂在 `build-ux-review/Release/`；原一键脚本仍使用 `build-game/Release/`。正常重建原目标后即可更新原路径，未修改存档格式或移动个人存档。

## V2视觉精修

保持当前页面架构与字号缩放，统一八色哑光箭头、线性图标播放器、按钮层级及随包OFL字体。实际优化前后截图、公共组件、材质参数、回归结果与限制见[Visual Polish验证记录](docs/design/visual-polish/README.md)。

## 选择性迁移：新版25关与箭头编辑

主线25份JSON取自队友包的`data/levels/main/1–25.json`，部署仍使用B的`data/levels/1–25.json`。不迁移70槽布局、进度重置、步数/碰撞失败、新机关、表面玩法或Web项目。已有存档不删除；继续旧会话时仍使用该会话保存的原关卡。

自由解构 → 空间配置 → 自定义箭头编辑。可在当前Z层的网格或左侧三维场景点击放置头部，再选择相邻格延伸；切换Z层可跨层连接。支持完成箭头、回退、删除、调整立方体尺寸、清空草稿、验证保存、读取及试玩。保存位置为exe旁`saves/design.json`；验证失败不发布，编辑不改变原挑战，替换未完成挑战前确认。请滚动右栏查看下方保存和试玩按钮。

ArrowEditor基于队友LevelEditorModel的路径编辑规则适配，只使用B已有类型及算法，未引入语义颜色或机关工具。新增中文子集沿用原字体及字号。回归检查保留逐路径种子匹配；新版部分关卡是生成结果前缀，允许生成箭头数大于实际关卡。主线测试采用30秒求解上限逐关验证，运行时默认搜索限制保持不变，复杂关卡的提示仍可能达到搜索限制。

Release构建、46项CTest、编辑器保存/隔离图形冒烟、V2工作台图形冒烟和主线图形冒烟通过。编辑器实际截图位于`build-game/Release/editor-smoke.png`（构建产物，不提交）。本次未执行Git提交或推送。

编辑器操作简化：默认仅展示Z高度层、画箭头/点选删除、完成和回退。左侧显示XYZ坐标轴与刻度、当前Z平面、合法相邻格及悬停坐标。Enter完成，Backspace退一步，PageUp/PageDown切层，F恢复视角；验证保存和试玩固定在底部。尺寸、精确坐标及读取收进“更多选项”。坐标轴仅在编辑模式显示，不改变游戏渲染与碰撞。Release、46项回归及编辑器/V2图形冒烟通过，实际截图见build-game/Release/editor-smoke.png。

编辑器采用Z向上的显示约定：X=宽、Y=深、Z=高，输入与悬停坐标通过EditorCoordinates映射到引擎(X,Z,Y)。XYZ轴使用红X、绿Y、蓝Z；引擎、关卡JSON、存档及算法实验室仍保留原Y向上坐标，不转换既有数据。

编辑器已移除右栏俯视切片，绘制/删除直接在左侧三维场景完成；保留Z高度切换、XYZ刻度、合法相邻格与悬停坐标提示。精确坐标输入仍作为更多选项保留。

编辑器进一步收敛：右侧仅保留边长、当前高度Z、撤销。左图点击相邻格绘制，再点草稿尾端完成；右键单击已完成箭头删除，拖动旋转。画布下方图标依次提供相机、透视、完成、验证保存、试玩、读取、清空和返回（悬停查看说明）。修改边长及清空设计须确认。精确坐标面板和绘制/删除模式切换已移除。

自由挑战开始后，左键单击左侧箭头即可请求真实抽离，并保留选中详情；空格及右侧抽离按钮仍可用。配置和空间解析中单击仅选中，编辑模式仍用于绘制。暂停、后台提示/生成、抽离动画期间不会触发新的单击抽离；拖动或在面板按下后移入场景不会误触。

自由解构工作台精修：顶部空间编号标签、统一模式容器、三维画布细边框和场景工具栏分组。中间分隔线可左右拖动，带悬停高亮和左右缩放光标；左栏至少460逻辑像素，右栏至少400（实验室560）。配置、挑战、实验室、编辑四种状态在本次运行期间分别记住比例，窗口大小变化时按比例适配。拖动捕获输入，避免触发抽离、编辑或图操作；实际窗口验证了长距离双向拖动、最小宽度、参数未误改与配置/实验室切换后的比例保留。

自由解构侧栏采用局部启用的轻量玻璃风格：透色表面、细高光描边、轻阴影与浮起的分段标签；挑战进度使用环形仪表，资源分组和操作按钮统一呈现。保留浅深主题、原有字号、输入命中和可拖动分栏；不使用实时背景模糊，不改变游戏规则。

所有步进器的数值在加减按钮之间居中。自由挑战的操作区固定在右栏底部，抽离、反向、提示、撤销、暂停和重置无需滚动即可访问；上方详情与操作记录独立滚动。控件裁切允许半个逻辑像素的浮点误差，避免拖动分栏后右列文字误隐藏。

自由解构创建空间时会自动挑选候选：最多16个连续种子，候选之间检查8秒软时间预算及取消信号。每个候选仍使用原生成器、质量过滤和真实引擎验证，不降低标准，不修改用户设置。界面与存档记录最终实际种子；复制该种子可复现空间。未找到候选时保留原空间，显示可操作的调整建议，并提供“换个种子再创建”。单次底层生成不能中途打断，取消后结果不会发布。该流程仅用于自由解构，不改变主线关卡或原始单种子生成接口。

主线游玩界面同步使用轻量玻璃表面：三项居中资源、带箭头身份色的属性分组、真实抽离状态提示和关卡种子复制区。底部统一工具栏提供提示、撤销、相机复位、透视、操作说明和重置；反向改为右键单击箭头，右键拖动仍旋转。`--campaign-ui-smoke` 使用隔离存档，对第19关输出1280×800、1100×760、1600×900、1920×1080的浅深主题实际截图至可执行文件旁的`campaign-ui-captures`。

主线与自由挑战支持右键单击同一箭头反向，拖动达到5个逻辑像素后不触发反向（拖出再移回也不触发）；跨控件按下、移出画布、失焦或组合按键会取消单击。编辑器右键单击仍删除箭头，算法事件分支仅用于观察；实际操作与挑战共享。工具栏去除按钮内快捷键和冗余常驻说明；规则操作使用文字按钮，相机工具使用图标，快捷键通过悬停提示查看。

算法工作台按模式提供明确操作：依赖分析仅刷新真实依赖图，拓扑排序生成不反向的抽离顺序，状态搜索寻找最少反向解法。切换算法标签不会自动计算，且清除上一模式结果，保留当前共享进度。搜索规模按真实求解器的原始箭头总数判断，超限禁用搜索并说明原因，依赖图和拓扑仍可使用。仅有可回放事件或解操作时显示播放器，计算未开始时不展示全零搜索统计。`--lab-clarity-smoke`额外保存真实大空间超限状态的浅深主题截图。

开发者模式下，自由挑战与算法实验室共享同一个GameController：挑战2步后进入实验室看到当前状态，再抽离3步，返回挑战保留5步。真实操作沿用预算、计时、失误与撤销历史，存档保存共享进度；清除分析结果或切换算法模式不会回退地图。算法事件仅观察搜索分支，解操作单步/播放才提交真实动作；共享解操作禁止时间轴倒退，可回到挑战使用正常撤销。`--shared-space-smoke`实际运行并截图验证2+3=5的跨模式流程。
