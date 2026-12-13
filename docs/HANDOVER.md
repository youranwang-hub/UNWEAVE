# 开发交接与现状（2026-12-07）

## 第一天接手

先读[README](../README.md)完成环境、字体、Release配置/编译和45项测试；进入主线首关，再在解构实验室参数页选择习作3。再按[任务表](TASK_ASSIGNMENT.md)找到自己的目录，读[架构](ARCHITECTURE.md)，按[CONTRIBUTING](../CONTRIBUTING.md)认领Issue、创建个人分支。团队远程已建立，成员从 GitHub clone，不要另建不相关历史。

成功接手的检查单：能说明完整抽离与尾部释放规则；能找到模拟/提交/动画三个位置；能运行测试、保存复现种子；知道不能改哪些文件；能提交一个小PR并说明验收结果。

## 实际状态

| 范围 | 状态 | 证据/边界 |
|---|---|---|
| 模型、运动、四特殊机制 | 已实现 | model/movement及model/movement/special测试；渲染不是判定依据 |
| 依赖图、拓扑、0-1 BFS | 已实现且有上限 | solver/topology；TIMEOUT不等于无解 |
| 逆向构造与复合生成 | 已实现 | generator/composite_generator及100种子回归；不保证每个参数/种子生成成功 |
| 主线 | 已实现基础内容 | 25份实际JSON；仍为早期教学密度，升级是后续团队任务 |
| 解构实验室空间创造与质量筛选 | 已实现、待调优 | quality.cpp；长路径门槛为经验阈值，失败需换种子，无自动持续挑优 |
| 难度评价 | 部分完成 | 有真实指标和最少反向证明；四档UI预设不是经过用户研究标定的难度模型 |
| 实验室 | 已实现、待优化 | 真实事件回放/解操作分离；2048事件、队列前32项、图18节点分页；底层生成追踪仅记录候选尝试/接受，不记录每次邻居扩展；当前工作台不提供独立换图/生成过程入口，创建统一返回参数页 |
| 资源、三星、撤销、存档 | 已实现 | controller/storage/system测试；撤销用状态快照栈，非手写std::stack |
| 中文UI/双主题/管道/音频 | 已实现且有部署限制 | rendering；随包OFL字体、对象级透明排序；钢琴音乐与合成提示音 |
| 最终性能优化/全新机器交付/完整人工矩阵 | 未完成 | 阶段10待确认；不能称已完成最终交付 |
| Git团队基线 | 本轮准备 | 承接远程初始化提交，标签v0.8.0-baseline；实际分支以远程refs为准，CI/保护规则仍待组长设置 |

## 代码追踪入口

`main.cpp → view::run_game`是正式入口；绝大部分屏幕、输入、异步任务接线在`rendering/game_ui.cpp`。`run_prototype`是保留的旧原型回归入口，不是另一个正式游戏。

一次抽离：鼠标局部射线→MousePicker::hits→GameController::request_extract→MovementEngine::simulate→AnimationManager→GameController::update→MovementEngine::extract重新验证并原子提交。失败仅回弹与增加失误。提示后台持有状态副本与revision，过期结果不扣费；不要直接在绘制循环运行大搜索。

关卡：`data/levels/1..25.json`与`showcases/1..3.json`包含实际路径、参数、种子、生成器版本和参考操作；不是仅保存一个种子。不要把本机`saves/session.json`放进关卡库。

存档：exe旁`saves`，版本1，临时文件替换与`.bak`恢复；加载回放动作校验状态。新增音量字段有默认值。`GameController::inspection`为实验室检查状态，不可拿来绕过正式玩家操作验证。

## 已知问题与技术债

| 优先级 | 事项/位置 | 接手建议 |
|---|---|---|
| 已解决 / 维护项 | 视觉精修已移除固定系统字体依赖，随包提供OFL字体子集 | 修改UI文案时运行scripts/prepare_fonts.py更新字符子集，并保留字体许可证；新机器仍需实际启动验收 |
| P1 | game_ui.cpp混合页面/异步接线/冒烟逻辑且较长 | 组长与成员一以小PR处理，禁止同时大规模重排；先保持接口和现有功能 |
| P1 | 生成质量、UI预设、主线导出参数分散于quality.cpp/game_ui.cpp/storage.cpp | 接口PR约定后再改；实际成功率、耗时、依赖密度一起记录，不能只追填充率 |
| P1 | 快照撤销、全轨迹与trace拷贝有内存成本 | 测量再优化，保留资源不恢复约定及真实轨迹 |
| P1 | cancel丢弃结果，不能中断正在运行的核心运算；退出可能等待 | 不宣称硬实时；测最长等待，取消不能发布旧结果 |
| P1 | 主线改数据可能与用户最高星级/顺序解锁语义不一致 | 定义关卡版本与兼容策略后由组长批准；不默默重导出25关覆盖 |
| P2 | 对象级透明排序、无逐片段正确排序、无阴影贴图 | 可记录极端视角缺陷；不擅自改变碰撞几何修饰视觉 |
| P2 | Windows图形入口使用imm32，尚未验证非Windows发行 | 当前承诺Windows；核心无图形构建可独立验证 |
| P2 | Shader字符串内嵌、主题全局变量/DrawText宏、部分UI坐标固定，文件格式不统一 | 逐步整理；不要用全库格式化制造冲突 |
| P2 | AlgorithmLab未来异常/大数据/模式混用流程还需更多体验测试 | 事件回放不等于解路径；检查暂停、重置、生成后重分析 |
| 待人工 | 持续右/中键拖拽、听感、各种DPI、全新机器首次下载 | 历史自动化不替代手工验收；记录设备/驱动/操作视频 |

以上为已知限制或审查风险，非全部都已复现为Bug；复现后按TEST_PLAN建立Issue。

## 仓库与移交检查

本轮源码/数据/原文档候选79文件、约439449字节（写入新文档前统计），无>1MB候选文件；缓存不算入源码。启发式扫描未命中凭据赋值或私钥头。绝对路径命中：CMake中的HTTPS依赖URL不是个人路径；旧README含个人CMake路径已改为通用配置；当时theme.h中的Windows字体路径已在Visual Polish中移除，当前随包字体见data/fonts/README.md。未删除缓存、源码、数据或历史提交。

PROJECT_SPEC与DEVELOPMENT_PLAN保留不改，其“阶段09验收”是需求和计划，不能自动证明所有设备视觉已验收。首次文档梳理时重跑现有Release回归45/45，4.32秒；本次基线发布准备另已重新编译Release、通过45项回归与真实图形音频冒烟。未执行干净机器安装验证，详细结果见TEST_PLAN。

## 需组长确认

- 四位成员真实姓名、GitHub账号、仓库所有者、私有仓库名与访问权限。
- 提交署名/贡献记录、合并策略及学校对STL/raylib/程序合成素材的要求。
- 合法字体部署方案、离线依赖获取位置及用于演示的Windows/DPI/音频设备。
- 后续阶段授权、关卡编号兼容、难度验收目标与项目时间安排。
- 是否启用CI和main保护；项目许可证/对外分发范围。本轮不替团队选择许可证。

## 团队仓库接手补充

仓库：https://github.com/youranwang-hub/UNWEAVE.git 。初始远程提交46eb339予以保留；基线标签v0.8.0-baseline冻结交接版本，四个feature方向分支作为任务起点。不要在各成员机器重新初始化仓库或各自建立不相关历史。克隆和个人Issue分支操作按README/CONTRIBUTING执行。基线提交不包含本地构建、下载缓存、用户存档。


### 解构实验室合并更新

主菜单业务入口改为主线与解构实验室。生成成功后由 Overview 承接同一个 LevelRecord，Playing 保留挑战控制器；AlgorithmLab::load(const GameState&) 捕获剩余状态作为分析与回放基准。回放副本不回写挑战，返回工作台前的挑战或空间概览；报告指标来自 DifficultyEvaluator 与真实 SolveResult。工作台不再提供独立换图入口，创造下一个空间统一返回参数页。


### 音频与分发

背景音乐改用免费署名授权的钢琴 MP3，源文件与署名文件位于 `data/audio/`，由现有 CMake 资源复制流程部署。必须连同 `CREDITS.md` 分发；不得把该第三方录音描述为原创。设置页展示作者、许可并提供来源链接。提示音仍为原创程序合成，但已降低音量、柔化谐波。音乐使用 Music 流，加载失败会显示状态并保留提示音，不回退到旧低频环境音。


## V2接手入口

当前首页自由模式入口为“自由解构 SANDBOX”。优先读src/application/sandbox_session.h（真实会话与分析隔离）、src/rendering/sandbox_workspace.*（持续场景与右栏）、ui_components.h（控件），再读algorithm_lab.*（真实事件与解回放）。不要在工作台另建一套生成或搜索算法。不要修改data/levels来配合截图或演示。

运行 --v2-smoke 会使用smoke-saves并保存10张实际帧缓冲截图到exe旁v2-captures；--v2-inspect为使用相同隔离存档的可见交互验收窗口。正常启动使用saves。V2实际验收和已知差异见design/V2_VALIDATION.md。旧AlgorithmLabView仍承担既有--lab-smoke兼容回归，生产工作台使用SandboxWorkspace，不要把旧页面当作新前端入口继续扩展。


### UI/UX精修接手

先读design/UX_REVIEW.md查看最终截图及未测事项。图布局入口为rendering/graph_layout.h，禁止把显示分层当作核心求解结果；时间轴为AlgorithmLab::seek，恢复分析副本并复用真实引擎，避免另写演示算法。最终本机审查构建在build-ux-review，原路径因窗口占用未成功重新链接；原窗口退出后可正常重建build-game，未改一键脚本或迁移个人存档。
