# 项目分工

| 成员 | 主要工作 |
| --- | --- |
| 贺嘉杰  (Noimg) | 初版架构、两款扑克游戏、桌面界面、测试脚本、README 和架构演示稿。 |
| 林扬阳  (anchoredship) | 塔罗玩法、存档迁移、发牌动画、设置与调试、相关测试和文档核对。 |

## 工具、来源与核验记录

以下按 Git 提交和文件归属整理，成员需核对各自接受的帮助。

|成员|任务或文件|工具或来源|已经执行的核验|
|---|---|---|---|
|贺嘉杰 (Noimg)|设计并实现项目初版架构（v2），定义共用的 `Game` 接口，实现 21 点（`Blackjack`）和王牌争夺（`Trump`）两种玩法及初版桌面界面，涉及 `src/table.h`、`table.cpp`、`games.cpp`、`gui.cpp`、`paint.h`|OpenAI Codex 辅助；C++11 标准库、Win32 API、GDI+；提交 `5f98bfa`|初版在 Windows g++ 下重建并运行测试|
|贺嘉杰 (Noimg)|编写初版测试（`tests/`）、测试脚本 `test.bat` 和 `README.md`，补充编译说明；制作并改版介绍项目架构的英文演讲稿 `docs/Demo.pptx`|OpenAI Codex 辅助；提交 `5f98bfa`、`5617554`、`4b56b0e`|核对提交记录，确认演讲稿随 v2 初版提交，后续在 `4b56b0e` 中改版，同时精简 README 并合并测试脚本|
|林扬阳 (anchoredship)|塔罗玩法与模型扩展：`TarotCard`、`TarotGame` 的单张/三张牌阵、正逆位、`Session` 模式、存档重放与旧档迁移|C++11 标准库、GDI+；提交 `bf77a30`、`6757b48`、`0ddc889`、`0a21374`、`b8893f8`|测试 13、15、16；64 个种子的正逆位与 32 个种子的三张牌阵检查通过|
|林扬阳 (anchoredship)|发牌、动画、设置与调试交互：`src/gui.cpp`、`paint.h`、`games.cpp`、`table.h`、`table.cpp`，及对应 `tests/check.cpp`、`tests/visual.cpp`、`README.md`、`docs/TESTS.md`、`docs/FLIP.md`|C++11 标准库、Win32 API、GDI+；提交 `b483d49`、`10794e7`、`831b84a`、`b4786c2`、`b8893f8`、`c6d081c`、`067c935`|测试 02、12、17；2026-12-21 构建并运行 `.\test.bat`，模型 16 项 + 界面 1 项（01–17）全部通过；界面测试生成 41 张 PNG，塔罗预览另生成 2 张|
|林扬阳 (anchoredship)|文档核对与修订：`docs/SOURCES.md`、`docs/FLIP.md`、`docs/Demo.pptx`；复核 `README.md` 与 `docs/TESTS.md`|DeepSeek Harness 辅助对照 HEAD 源码、讲者备注和测试记录|全部本地 Markdown 链接存在；核对 PPT 的 App→Workshop→Session→Game 所有权链、`WORKSHOP-4` 与 `StartDeal` 流程；测试编号 01–17 与当前文档一致|

本次实现没有复制外部项目源码、下载牌面图片或引入第三方游戏引擎。牌面、背纹和桌布由本项目代码生成。洗牌使用 Fisher–Yates 算法，随机数由标准库 `std::mt19937` 提供；塔罗正逆位由同一种子派生的独立随机序列决定。程序链接 Windows 系统组件和 MinGW-w64 运行库。没有使用真实玩家资料。演示稿封面取自本项目的星星牌图案 `docs/tarot-star.png`。

个人贡献页由各成员按课程要求本人手写伪代码并填写同伴评审，不属于本表可代填的内容。
