# 随包字体

游戏直接加载本目录的静态TTF，不需要用户安装字体，也不依赖Windows字体路径。为控制体积，采用三套字体体系；英文正文与中文共用Sans，不额外引入Inter。

| 文件 | 上游 / 实际字重 | 用途 |
| --- | --- | --- |
| UnweaveDisplay-Semibold.ttf | Space Grotesk / 600 | 品牌；分别生成160px与64px图集，避免小标题过度缩小 |
| UnweaveSans-Regular.ttf | Noto Sans SC / 400 | 中文与混排正文、说明 |
| UnweaveSans-Semibold.ttf | Noto Sans SC / 600 | 标题、按钮、选中标签 |
| UnweaveMono-Regular.ttf | JetBrains Mono / 400 | ASCII数字、种子、坐标、搜索掩码 |

Noto Sans SC与思源黑体同源；这里使用可复现的Google Fonts上游TTF。修改后的字体采用UNWEAVE Sans、UNWEAVE Display、UNWEAVE Mono新家族名，保留上游版权信息。不要通过重复绘制模拟粗体。

三套上游均使用SIL Open Font License 1.1。分发时必须保留本目录中的NotoSansSC-OFL.txt、SpaceGrotesk-OFL.txt、JetBrainsMono-OFL.txt。具体版权与许可条款以这些文件为准。

来源的固定提交、下载URL、原始文件SHA-256、输出文件SHA-256与实际字重记录在FONT_SOURCES.json。四个运行时TTF合计约461KiB，原始17MB中文可变字体只保留在被Git忽略的构建缓存中。

## 更新文案后重建

中文采用项目字符子集。新增中文文案后，需要同步字符集合与两种中文字重；没有覆盖所有汉字的自动回退。

1. 使用Python与fonttools开发工具；当前生成版本见FONT_SOURCES.json。普通CMake编译不需要它们。
2. 按FONT_SOURCES.json中的固定URL下载原始字体到build-game/font-sources；保留上游文件名。脚本会核对SHA-256，拒绝来源不一致的输入。
3. 在项目根目录运行`python scripts/prepare_fonts.py`。也可向脚本传入其他字体缓存目录。
4. 脚本收集src、data/levels、data/showcases与既有glyphs中的字符，生成400/600字重与ASCII子集，并更新来源清单。
5. 重新编译Release，确认exe旁data/fonts已更新，检查中英文、图标Tooltip和等宽数字。

字体图集大小与字号在theme.h集中管理；既有1.35字号系数及display_scale.h窗口缩放保持不变。线性功能图标由line_icons.h绘制，不依赖字体符号或Emoji。
