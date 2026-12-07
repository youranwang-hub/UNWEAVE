# 测试与缺陷管理

## 当前基线和证据范围

2026-12-07交接文档工作中，使用现有build-game Release二进制重新运行`ctest --test-dir build-game -C Release --output-on-failure`：**45/45通过，4.32秒**。本次未重新编译、未重新运行全部窗口/音频冒烟，也未声称在干净机器验证。

上一阶段历史记录：Release构建成功，图形45/45、无图形43/43；game_system_smoke、lab_graphics_smoke、presentation_smoke返回0；表现冒烟报告audio_ready=1、audio_resources=1、music_blocks=24、cues=14、completed=1。块数受实时调度影响，不应作为固定性能门槛。新成员必须在自己机器重新记录结果。

## 自动测试映射

| 源文件/CTest | 核心覆盖 |
|---|---|
| core_smoke_test / core_smoke | 核心链接、C++17 |
| model_tests / model_*（6组） | 坐标、网格、路径、放置、关卡、状态 |
| movement_tests / movement_*（8组） | 直线/转弯、自撞、尾释放、界外继续、阻挡、顺序与非法机制 |
| algorithm_tests / algorithms_*（5组） | 依赖、约束、生成、100种子批量回放 |
| special_tests / special_*（7组） | 反向、钥匙、共生、冲突、出口、组合、配置 |
| search_tests / search_*（7组） | 最优代价、预算、限制、规范化、机制、提示、100种子复合 |
| controller_tests / controller_transactions | 动画互斥、延迟提交、失败不写状态 |
| system_tests / system_*（7组） | 资源、三星、存档/损坏、25关、异步、展示质量与种子 |
| lab_tests / lab_real_algorithms | 观察前后结果、事件/解回放、生成、限额与独立状态 |
| render_tests / rendering_geometry | 轨道/平移/缩放数学、局部拾取、视口取景、连续弧长 |
| presentation_tests / presentation_audio_theme | 合成PCM有效、主题文字对比度；不证明真实扬声器可听 |

无图形43项，启用游戏额外2项=45；普通CTest不要求弹出实际窗口。新增测试注册至CMake，Release下不能只靠会被优化禁用的assert判成功。

## 执行命令

先按README配置和构建，记录配置/编译退出码，再运行：

```powershell
ctest --test-dir build-game -C Release --output-on-failure
ctest --test-dir build -C Release --output-on-failure
ctest --test-dir build-game -C Release -R 'algorithms_batch|search_composite' -V
.\build-game\Release\unweave_game.exe --smoke
.\build-game\Release\unweave_game.exe --lab-smoke
.\build-game\Release\unweave_game.exe --presentation-smoke
# 旧原型几何/动画回归，非正式新界面
.\build-game\Release\unweave_game.exe --prototype-smoke
```

需要音频的presentation冒烟在无设备环境可能失败，记录原因，不改测试伪装成功。结果日志在构建目录Testing/Temporary；先复制需要的证据再跑下一轮，勿将本地日志误认为永久基准。

## 人工验收矩阵

测试员填设备、系统、GPU/驱动、DPI、音频设备、版本/commit、窗口尺寸和结果；没有操作过填写“未测”。

| 类别 | 必测行为与期望 |
|---|---|
| 首次启动 | 干净clone、首次联网/离线依赖、字体缺失提示、data复制、双击bat |
| 主线 | 首关→下一关→下一章解锁；星级最高值不下降；旧存档继续/重开 |
| 无限 | 四档、合法自定义、非法输入、失败提示、相同版本参数种子复现、通关生成新关卡 |
| 资源 | 成功反向扣费，失败不扣；撤销整组/反向返还正确，提示/失误/累计撤销不退 |
| 提示/失败 | 已确认无解、超时、过期结果、零资源；超时不扣提示，不显示已证明无解 |
| 摄像机 | 右键360°、俯仰边界、中键平移、滚轮、F；动画期间可观察，UI区不误抽离 |
| 视觉 | 浅/深色；1100×760、1280×800、1600×900；100/150/200%DPI；菜单完整、模型可辨、轮廓/标记/粒子、无明显裁剪/闪烁 |
| 透视/拾取 | X、Tab前后候选、旋转缩放后点击、遮挡深处选择；占用和规则不改变 |
| 声音 | 音乐/音效各自静音与恢复，拖动滑块另一值不变，保存重启，六种反馈，无设备场景 |
| 实验室 | 普通/反向/复合、图模型联动、deque步、z切层、拓扑/BFS、过程/解切换、暂停重置、生成后再分析、返回正式游戏不改进度 |
| 存档/退出 | 在独立测试目录模拟截断、版本错误、备份损坏、临时文件残留；不崩溃，提示/默认或有效备份恢复 |

禁止为损坏测试覆盖真实个人`saves`。复制到专用输出目录/备份后操作。自动化持续右/中键拖拽和听感的历史验证不充分，必须真人补测。

## 性能与算法改动验收

固定配置与种子集合，至少普通100种子、复合100种子，报告成功/参数拒绝/尝试耗尽/验证失败/超时的数量、成功率、平均与P95耗时、实际填充/均长/转折/依赖/可抽离比例、搜索节点/峰值队列。每个成功结果真实回放；失败不等于数学无解。难度成员验证目标与证明标签。记录编译器/配置/机器/版本，观察开销与未观察运行分开比较；不把一个高速演示当性能结论。当前没有统一硬件FPS/P95 SLA，团队需先建立基线再定门槛。

必要异常：非法ID/路径/重叠/整数容量、预算不足、组内互撞/界外冲突、非法出口、64位边界、节点/时间限制、连续快速点击、生成中返回、取消后新任务、动作中暂停/退出。已有用例覆盖与新用例空白分别标注，不声称完整穷举。

## Bug Issue模板

```text
标题：[模块][P0/P1/P2] 具体触发与现象
发现人/负责人/状态：新建→已确认→修复中→待复测→关闭（或重开）
commit或源文件基线、Release/Debug、Windows/编译器/GPU/DPI/音频：
模式、关卡编号、生成器版本、种子、全部参数、资源/已执行动作：
最短复现步骤（按1、2、3列出）：
预期：
实际：
复现次数/尝试次数：
日志/截图/视频/最小测试JSON（先去除个人数据）：
影响/临时规避：
回归测试与修复PR：
复测人/日期/实际结果：
```

P0：崩溃、状态损坏、主要流程不可用；P1：规则/资源/解锁错误、关键交互或部署阻断；P2：局部视觉、提示、性能或易用性。测试一侧重正确性与自动用例，测试二侧重体验/证据/复测；修复作者不能独自宣布体验Bug验收。

团队基线发布准备时再次执行Release构建、45项CTest以及--presentation-smoke，均成功；表现冒烟实际报告audio_ready=1、audio_resources=1、cues=14、completed=1。音乐提交块数随机器调度变化，不作为发布常数。此验证不等于干净机器安装已验收。
