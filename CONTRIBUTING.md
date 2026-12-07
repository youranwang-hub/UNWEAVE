# 五人协作约定

## 仓库与基线

团队仓库：https://github.com/youranwang-hub/UNWEAVE.git 。团队协作基准标签为`v0.8.0-baseline`；标签名称是交接版本标识，当前CMake项目版本仍为0.1.0，不为打标签修改游戏代码。

本次准备前，本地尚无Git仓库。远程main存在初始化提交`46eb339`，仅有简短README；采用承接该提交再添加项目的方式，保留原始历史，后续按普通快进推送。实际发布状态应使用`git ls-remote --heads --tags origin`核对。

不要对克隆的项目再次运行git init。组长统一管理main，其他成员clone并创建任务分支。四个团队工作方向分支：`feature/algorithm-lab`、`feature/ui-polish`、`feature/campaign`、`feature/level-generator`；它们是任务起点，不建议多人直接共推同一个分支。成员从对应分支再创建个人Issue分支，PR统一向main或与组长明确约定的目标提交。

需求遵循PROJECT_SPEC，阶段顺序遵循DEVELOPMENT_PLAN；技术职责见[分工表](docs/TASK_ASSIGNMENT.md)。未授权的功能迭代不随基线发布自动启动。

建议组长在GitHub确认仓库可见性、成员邀请和main保护：经PR合并、至少1名其他成员审查、禁止强推。CI和服务端保护尚未由本项目配置，不能假定已经生效。使用个人凭据管理器或SSH，不在URL/文件中嵌入token。

## 每人日常流程

GitHub认领Issue，写明目标、负责人、修改文件、接口影响、验收与截图需求。一个Issue一个主分支，建议小批量PR；仓库内禁止多人共用同一个本地工作目录。

```powershell
git clone https://github.com/youranwang-hub/UNWEAVE.git
cd UNWEAVE
git switch main
git pull --ff-only
git switch -c feat/<issue-id>-<short-topic>
# 编码、运行相关测试和完整回归
git diff --check
git status --short
git add <本次修改的具体文件>
git diff --cached
git commit -m "feat(generator): improve spatial candidate selection"
git push -u origin feat/<issue-id>-<short-topic>
```

然后在GitHub从该分支向main创建PR，并链接Issue。测试/文档分别使用`test/...`、`docs/...`，修复用`fix/...`。提交格式`type(scope): 描述`，type可用feat/fix/test/docs/refactor/chore；scope写generator/lab/ui/storage等。禁止通过无意义格式化夸大贡献。

## PR与审查

PR正文必须有：问题与最终行为、修改范围、是否改接口/JSON/生成器版本、执行命令与真实结果、界面前后截图或算法数据、风险和回退方式、关联Issue。未执行的检查写“未执行+原因”，不勾选通过。

- 组长整合；开发成员交叉审查算法与接口；测试成员复现并记录验收。
- 生成器、难度、求解器的跨模块PR需受影响负责人共同确认；需求/技术栈改变先讨论。
- 合并前完整CTest通过；图形/音频修改还需本机冒烟与人工检查。数据更新须验证实际JSON、参考解和目标标签。
- UI新中文需更新`data/fonts/glyphs.txt`，并检查浅/深色及至少1100×760、1280×800、1600×900。
- 新测试/源码目标由组长合入CMake，避免并发改同一foreach列表。

建议组长按仓库策略统一使用Squash merge；PR与Issue保留每人的实际贡献证据。不默认建立长期develop分支，避免五人小团队维护双主线。

## 更新分支与解决冲突

```powershell
git fetch origin
git switch <自己的任务分支>
git merge origin/main
# 逐个解决冲突，阅读两边意图，勿全选ours/theirs
git add <解决后的文件>
git commit
# 再运行回归并普通push
git push
```

工作区不干净时先提交自己的完整工作或妥善保存，勿覆盖队友改动。共享分支不rebase历史；不使用`push --force`、`reset --hard`清理别人工作。已合入问题优先通过新PR和`git revert <commit>`回退，先由组长确认影响。删除本地/远程分支在PR合并后按团队规则操作，本轮未代为执行。

## 忽略与安全检查

`.gitignore`排除构建、运行存档、IDE缓存与常见凭据；它不隐藏已被跟踪的文件。初始化后可核对：

```powershell
git check-ignore -v build-game/Release/unweave_game.exe build/downloads/nlohmann/json.hpp saves/session.json
git check-ignore data/levels/1.json src/core/model.h  # 应无输出
git status --ignored --short
git ls-files
```

若误提交秘密：立即告知组长、撤销/轮换凭据；不要认为删除最新文件就能清除历史。历史清理需单独确认，不由普通PR强推。不要把token写进远程URL、脚本、截图或Bug附件。初始扫描仅为启发式文本扫描，不是安全认证。
