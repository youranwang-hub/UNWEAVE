# 实际架构与接口

## 构建依赖

```mermaid
flowchart TD
  Entry[src/main.cpp / run_game] --> View[unweave_rendering]
  View --> Ray[raylib 5.5 / OpenGL / audio]
  View --> App[unweave_application]
  App --> Core[unweave_core]
  App --> Json[nlohmann json 3.11.3 私有包含]
  Core --> Model[core/model]
  Core --> Engine[engine/movement]
  Core --> Algo[algorithms/topology solver generator trace]
  Tests[CTest 自定义测试程序] --> Core
  Tests --> App
  GTests[可选几何与表现测试] --> View
```

此处是CMake实际目标关系，不是规划中的额外systems/ui/基础设施目录。存储实际在application/storage；渲染通过GameController只读状态工作。Core无raylib、JSON依赖；application无raylib；rendering依赖raylib及Windows imm32。关闭游戏目标后仍会配置JSON应用依赖。

## 数据与不变量

| 类型/文件 | 实际职责与约定 |
|---|---|
| Point3D、Direction / model.h | 整数坐标、六轴；direction_between(head,body)从相邻身体指向头 |
| ArrowDefinition | 正ID；path头在前，长度≥2、曼哈顿相邻、无重复格；几何不随反向修改 |
| ArrowState | removed/reversed两位动态状态，顺序与definitions一致；ID不是数组下标 |
| RuleConfig、Exit、LevelDefinition | 资源预算、边界单元+向外方向、静态地图 |
| SpatialGrid | vector<int>连续占用，0空、正ID；index=x+y*w+z*w*h；查询O(1)，按ID删除/查找存在扫描 |
| GameState | 独立定义快照、占用、动态状态与剩余资源；consistent重建核对 |
| SimulationResult | 成败/原因/阻挡/位置/步数/整组移除ID/成员deque逐帧轨迹；失败步不计入成功轨迹 |
| SolverAction、SearchState | Extract/Reverse操作；uint64消除/方向掩码，已消除方向位归零 |
| ControllerSnapshot | 当前保留动作序列、期望状态、累计计数、时间、目标、暂停 |
| LevelRecord | 实际关卡、生成参数/版本/种子、参考操作、评分目标与最优证明标记 |

`GameState::remove_arrow`是底层数据操作，不做完整运动判定；正式玩家操作必须经引擎/控制器。`GameState::undo_reverse`是旧的连续反向撤销接口，不等于完整玩家撤销系统。

## 运动与提交

```mermaid
sequenceDiagram
  participant UI as 界面
  participant C as GameController
  participant M as MovementEngine
  participant A as AnimationManager
  UI->>C: request_extract(id)
  C->>M: simulate(只读状态)
  M-->>C: SimulationResult
  C->>A: start(result)
  loop 连续帧
    UI->>C: update(dt,speed)
    C->>A: update
  end
  C->>M: 成功动画结束后extract重新验证
  M-->>C: 整组原子提交或失败
```

simulate用临时deque沿固定头方向推进，先算所有成员新身体/同时释放尾部；检查自体、外体、锁、出口、共生目标碰撞和运动线段交换/交叉，包括界外。所有身体出界才完成。extract先simulate，再在副本上移除整组，最后赋回；失败保持状态。轨迹占用约O(步数×总长度)，共生线段冲突含成员身体对的两两检查，不能将整个模拟宣称为O(1)。

## 依赖图、生成与搜索

- DependencyGraph::build：节点为活动箭头或共生超级节点；A→B表示先去掉A才能去掉B。物理分析暂时忽略锁，在副本中反复模拟/去阻挡收集全部依赖；锁另加Logical边。自碰撞/闭合边界/组冲突进入constraints，不能假装普通物理边。
- 邻接表和入度对同节点对只计一次，edges仍区分Physical/Logical标签。sort用queue执行Kahn，排序部分O(V+E)，最长链仅DAG有效；构图反复模拟不包含在该复杂度中。
- TopologicalSolver::solve检查constraints、环、真实verify_solution回放；Solver::solve在活动可反向箭头存在时转StateSearchSolver，否则走拓扑。
- 0-1 BFS：deque+unordered_map保存最小距离与前驱；抽离权0进队首，反向权1进队尾。状态展开复用真实运动和资源规则，同状态较少反向代价支配较贵路径。找到解后replay_solution再次验证。
- SearchLimits默认16箭头、100000节点、2000ms；掩码硬上限64，限制返回TIMEOUT，穷尽预算内状态才UNSOLVABLE。最少反向仅在证明成功时提供；单次模拟不能硬中断。
- generate：mt19937、显式取模映射与回溯随机游走，候选加入后真实验证可抽离；逆插入顺序为见证，再次完整回放。ordinary-v1不保证均匀分布或任意工具链浮点配置完全一致。
- generate_composite：普通构造后注入共生、钥匙、反向、合法出口；composite-v1见证是合法解，未必最优；搜索超时有有效见证时仍可成功，但不得标理论最优。
- DifficultyEvaluator::evaluate位于topology.cpp，统计实际体积/箭头数/填充率/均长/转折/边数/最长链/初始可抽离比例。generate_quality位于application，min_length≥5才加经验质量过滤：均长≥5.5、均转折≥2.5、边数≥整数除法arrow_count/2、可抽离比例≤0.65、至少一半跨三轴。它不是搜索算法，也不自动换种子重试。

## 应用与表现关键入口

| 接口 | 调用注意 |
|---|---|
| GameController::request_extract/update | 请求反馈不代表成功抽离；提交在动画结束，busy/paused期间互斥 |
| reverse/undo/stars | 栈用vector<GameState>快照+动作vector；undo返还反向但保留累计提示/失误/撤销；星级基于完成状态 |
| request_hint/accept_hint | 前者同步测试接口，界面用后台Solver+revision交给后者；成功下一步才扣提示 |
| snapshot/restore | 重放动作构造历史并核对状态；不能直接信任JSON中的资源/状态 |
| inspection | 为实验室展示已观察的分支状态，不允许替代正式操作提交 |
| BackgroundJob::start/poll/cancel | 一次一个future，非阻塞poll；cancel只丢弃结果；工作捕获副本，不捕获UI可变对象 |
| AlgorithmLab::load/analyze/generate | load(GameState)捕获当前剩余状态；分析在后台执行，结果回到该基准；step_event与step_solution分离。generate为保留的底层追踪/回归接口，当前UI统一从参数页创建空间 |
| TraceScope / AlgorithmTrace | 线程局部可选观察，最多2048事件、队列前32项；只限展示存储，不截停求解 |
| SceneViewport::draw/ray/fitted | RenderTexture与投影/拾取同逻辑尺寸；负纹理高度翻转；resize重建；关闭GL前release |
| SceneRenderer / ArrowRenderer | 管道、轮廓、标记、透明和粒子；视觉不改整数占用 |
| CameraController / MousePicker | yaw/pitch/distance/target，限俯仰；局部射线按几何命中距离排序 |
| theme.h / visual_style.h | 双主题、中文字体、公共按钮与几何材质参数；不能把raylib类型传入Core |
| AudioDirector | 六类原创柔和合成cue、MP3钢琴Music流与独立音量、启动淡入；署名见data/audio/CREDITS.md；资源在音频上下文关闭前释放 |
| SaveStore | JSON版本1、4MB读取限制、临时替换和备份恢复；数据/设置/进度/当前关卡分开 |

实验室SearchRelax/Pop是探索分支；不应将相邻事件解释为一个玩家合法解。解操作回放才按真实解连续执行并提交。原始几何、逻辑状态、动画路径、离屏视口四种坐标/状态不要混用。

## 配置、结果与错误边界补充

`GenerationConfig`默认4³、目标填充0.35、长度2–6、转折概率0.5、500候选尝试、1000路径邻居检查；界面预设和质量筛选可覆盖这些值，不能把API默认当成正式关卡配置。`CompositeConfig`默认各1个反向/锁/共生对、限制出口、反向预算3、32次注入尝试，并持有SearchLimits。`SpecialMechanismConfig`为显式指定ID/锁/组/出口的配置接口。

`GenerationResult`状态为Success/InvalidConfig/AttemptLimit/VerificationFailure，带参数、种子、版本、耗时、尝试/拒绝/回溯统计、可选实际level、reference_solution/reference_actions、可选minimum_reversals及optimality_proven。修改调用方必须同时检查状态和level，不能只读取遗留参考数组。`SolveResult`包含状态、可选最少反向、操作、访问/展开/峰值队列、耗时与used_topology；`HintResult`另有status/action/consumed。

`Settings`保存dark/xray、窗口尺寸、动画速度和两种音量；`Progress`固定25项历史最高星级，unlocked检查前一关已通关，record只接受已解锁关卡的1–3星且取最大值；`SavedSession`组合LevelRecord、ControllerSnapshot和campaign标记。新增字段或关卡数量会影响存储、菜单及测试，不能单方面修改。

几何校验主要抛invalid_argument/out_of_range/length_error；模拟用SimulationFailure表达规则失败；求解/生成用状态枚举区分失败与未知。不要在UI吞掉所有错误后显示成功。保存恢复会验证资源范围、几何、参考解与动作/状态一致性，损坏回退不等于保证恢复最后一帧。


### 解构实验室合并更新

主菜单业务入口改为主线与解构实验室。生成成功后由 Overview 承接同一个 LevelRecord，Playing 保留挑战控制器；AlgorithmLab::load(const GameState&) 捕获剩余状态作为分析与回放基准。回放副本不回写挑战，返回工作台前的挑战或空间概览；报告指标来自 DifficultyEvaluator 与真实 SolveResult。工作台不再提供独立换图入口，创造下一个空间统一返回参数页。


## V2工作台架构

当前生产入口为Home → Campaign / Sandbox；旧Infinite、Overview、Lab分支仅保留给既有冒烟兼容，不作为首页导航路径。SandboxWorkspace拥有持续CameraController、SceneViewport与SceneRenderer，右栏按配置、挑战、分析、报告状态呈现；分栏比例由帧时间插值，拾取使用当帧同一个视口矩形和投影。视口使用2倍离屏分辨率改善边缘，不改变逻辑坐标。

SandboxSession（application/sandbox_session.h）无raylib依赖，拥有LevelRecord、挑战GameController、AlgorithmLab和生成/提示异步任务。epoch标记关卡身份，revision标记挑战变化。分析入口在来源变化时bind(GameController&)，实验室的game()与挑战引用同一控制器。手动抽离、反向、解操作回放直接使用共享控制器，历史、资源及保存均连续；仅算法事件分支保留私有观察副本，不提交玩家动作。玩家暂停意图独立于配置/分析导致的临时挂起。生成仅在成功且任务来源有效时原子替换关卡，失败、取消与过期结果保留现有空间。

AlgorithmLab::analyze_topology是应用适配接口，调用真实TopologicalSolver并收集事件，将验证成功的顺序转为抽离操作。固定方向拓扑失败只解释为当前方向未完成，UI提示继续状态搜索，不据此宣称反向预算内全局无解。

ui_components.h提供Theme Tokens、主/次/文字/图标按钮、分段标签、滑块、开关、步进器、状态与提示面板。theme.h管理双主题与字体；visual_style.h管理管道与配色。字体改为随包OFL静态子集：Space Grotesk品牌、Noto Sans SC正文/半粗标题、JetBrains Mono数字；不再依赖系统微软雅黑与Segoe UI。line_icons.h以统一线网格绘制图标，ui_components.h统一按钮、危险操作、Tooltip和焦点反馈；旧页面控件也委托该组件。

Windows主窗口采用原生像素，避免raylib 5.5在高DPI窗口调整后的旧screenScale。截图直接读取实际framebuffer，不使用该版本会重复乘DPI的TakeScreenshot，也不裁切或重绘截图。


### UI/UX审查增量

`rendering/graph_layout.h`仅对真实依赖图作SCC缩合、分层与重心排序，用于节点位置和方向环表示，不参与游戏求解；零入度与可抽离分开，图中的就绪由真实运动模拟确认。`AlgorithmLab::seek`通过现有事件/解操作接口重建分析副本，每帧推进至多4步；暂停和模式退出可停止定位，共享模式只允许算法事件定位；解操作仅向前执行，避免时间轴隐式回退真实进度。搜索事件显示预算使用来源剩余资源减事件代价。SpaceStatus明确区分示例、验证中、已验证、失败和取消。两画布记录鼠标手势起点，避免跨区拖动接管。


窗口适配新增display_scale.h：逻辑坐标基准1280×800，按窗口短轴适配比例统一缩放；所有UI输入经display::mouse/mouse_delta映射，scissor转换到物理像素。Canvas用物理分辨率FBO绘制，SceneViewport结束自己的离屏渲染后必须调用restore_target恢复UI目标与Camera2D缩放。不要在启用缩放的UI中混用raylib原始窗口/鼠标坐标；原始GetRenderWidth/Height仍用于实际帧缓冲导出。

WorkspaceLayout以逻辑坐标集中管理Sandbox四种模式的分栏比例和最小宽度；SandboxWorkspace负责拖动捕获与缓动。ui::pointer_captured是该帧的鼠标独占标志，覆盖控件点击/焦点触发和Tooltip，ui::frame每帧清除。拖动期间pointer_owner=4，与场景(1)、面板(2)、图画布(3)隔离；比率只在当前工作台实例内保留，不写入存档。
