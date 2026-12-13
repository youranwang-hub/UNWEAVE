# 五人分工与修改边界

角色沿用团队安排，真实姓名及GitHub账号由组长在Issue中填写。以下仅约定技术职责与交付边界。


| 角色 | 主责 | 默认可修改范围 | 交付及验收 |
|---|---|---|---|
| 组长 | 前期全部开发、实验室、视觉规范、集成审查、主汇报 | application/algorithm_lab.*、rendering/algorithm_lab_view.*、theme.h、visual_style.h、prototype.*、scene_viewport.h、audio.h；公共头/CMake/storage/规格由组长协调 | 实验室与真实引擎一致；两主题/窗口矩阵；公共接口审查；集成45项及冒烟；主讲与合并记录 |
| 开发成员一 | 主线升级、生成优化、局部UI交互、次汇报 | algorithms/generator.cpp、composite_generator.cpp；data/levels/*.json；经认领的game_ui.cpp局部区块；tests/algorithm_tests.cpp生成相关、search_tests.cpp复合生成相关 | 固定种子实际JSON与真实回放；同版本可复现；100种子成功率/耗时/失败原因；UI无资源与存档回归 |
| 开发成员二 | 难度升级、评价及可解性验证、第三汇报 | topology.cpp内DifficultyEvaluator::evaluate区块；application/quality.cpp筛选区块；tests/algorithm_tests.cpp难度断言、tests/system_tests.cpp质量/主线验证区块；难度分析文档 | 指标与手工小图一致；保留简单教学；真实验证目标标签；给出难度对比数据，不以失败/超时冒充无解 |
| 测试成员一 | 功能/算法正确性、PPT | tests中新认领的测试文件与现有测试断言区块；TEST_PLAN、Bug Issues、汇报素材 | 可复现自动测试、边界/异常用例、完整结果记录；PPT中数据有来源 |
| 测试成员二 | 体验测试、Bug整理、PPT、演示素材 | Bug Issues、TEST_PLAN人工记录、PRESENTATION_GUIDE、经确认的docs素材子目录 | 三模式/双主题/DPI/输入/听感矩阵；Bug优先级及复测；无隐私的真实演示视频/截图 |

默认范围不是操作系统权限。跨表修改先Issue说明并取得负责人认可；测试成员发现生产代码问题先复现，修复另认领。任何成员都可审查，但不可用“自己负责”跳过PR。

## 高冲突文件与串行规则

| 文件 | 冲突原因 | 规则 |
|---|---|---|
| game_ui.cpp | 组长视觉与成员一交互都需接线 | Issue指定屏幕/函数区块，一次只开一个修改该文件的可合并PR；不全文件重排 |
| topology.cpp/.h | 评价与构图/拓扑共处一个文件 | 成员二只认领evaluate区块；sort/build/公共结构由组长负责；拆文件须先接口PR |
| quality.cpp | 过滤与showcase导出同文件 | 成员二筛选；成员一若改导出先预约；展示数据不与主线同时批量覆盖 |
| generator.h / solver.h / model.h / movement.h / trace.h | 多消费者公共契约 | 组长汇总，至少生成和评价负责人审查；先合接口再并行实现 |
| storage.cpp/.h、data/levels | 格式、目标与进度兼容 | JSON/schema/编号由组长审批；成员一交付数据，成员二验证，不各改一份评分目标 |
| tests/algorithm_tests.cpp、search_tests.cpp、system_tests.cpp、CMakeLists | 多人加测试、改注册 | Issue分配断言区块；新文件以独立PR交组长注册；不删测试绕过失败 |
| glyphs.txt、README、PROJECT_SPEC/DEVELOPMENT_PLAN | UI文字与统一入口 | 新字随UI PR更新；README集成时同步；规格变更单独讨论 |

成员二升级关卡难度时提交“参数/目标建议+测量报告”，由成员一落地指定JSON，避免同图双写。组长做全局主题，成员一做按钮流程/交互逻辑，不私建第二套主题。

## 公共接口约定（开发前确认，当前代码不变）

1. 模型ID正且不保证连续；path头→尾；反向用状态位；整数网格为规则真相。
2. `simulate`只读、`extract`真实验证后整组提交；UI/生成/实验室复用同一引擎。
3. `GenerationResult`失败不发布level；ordinary-v1纯参考ID与reference_actions、composite-v1参考操作含义保持兼容。改随机选取顺序/输出须提出生成器版本方案，不能用相同版本冒充新复现结果。
4. 评价新增指标以明确单位和适用条件扩展；不要把最长链应用到有环/存在独立约束的图。保留可选最优证明及TIMEOUT语义。
5. 异步传不可变副本+revision，主线程接收结果；渲染资源只在图形线程创建/释放。
6. 撤销不退提示、失误、累计撤销；视觉参数不影响碰撞；搜索事件不等于解操作。
7. JSON保持版本及旧设置默认值；更改关卡编号/资源/评分目标先定义旧进度兼容，再改数据。

## 首批任务认领建议（均未自动执行）

- T01组长：列实验室大状态、暂停/重置及图分页体验问题，验收对照lab_tests与真实事件。
- T02成员一：提出第二章关卡升级样本与生成候选比较；先少量，不一次覆盖全部25关。
- T03成员二：对同一批固定种子做难度指标与真实解对比，提出可量化门槛。
- T04测试一：基于TEST_PLAN补异常/回归矩阵，报告现有空白，不重复实现算法。
- T05测试二：录制三模式、双主题与资源操作，准备Bug台账及演示路线。


### V2新增模块边界

组长维护sandbox_session.h、sandbox_workspace.*、ui_components.h以及algorithm_lab.*的前端适配接口，公共theme.h、visual_style.h和CMake修改由组长集成。生成与难度成员继续维护既有算法模块，不能将工作台布局逻辑加入核心层。测试成员维护sandbox_tests.cpp与V2截图/交互证据。data/levels主线内容仍归原负责人，本次重构不修改。
