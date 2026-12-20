# 桌游工坊（Tabletop Game Workshop）

Windows 离线桌面桌游模拟器，采用 C++11、Win32 和 GDI+。目前包含 21 点、王牌争夺和塔罗指引（单张指引）三款游戏，各自保留牌局、操作记录与战绩；牌桌共用一套窗口界面。

**直接玩**　把压缩包解压到可写目录，双击 CardWorkshop.exe。普通启动先进入主界面，可选择「开始游戏」「历史记录」或「退出游戏」；课堂复现请双击 demo.bat，它会跳过主界面直接进入固定起手的 21 点牌桌，起手与 [演示稿](docs/Demo.pptx) 一致。

![21 点牌桌](docs/blackjack.png)

> [V1](V1) 是旧版本，可以先忽略。

![主界面](docs/menu.png)

## 主界面与历史记录

- 主界面的「开始游戏」和「历史记录」进入同一个“选择游戏”页面，页面由 `catalog()` 中的玩法自动生成；目前有 21 点、王牌争夺、塔罗指引三项，以后登记新玩法会自动出现对应卡片。
- 从「开始游戏」选择游戏会进入该游戏牌桌；从「历史记录」选择游戏会打开该游戏独立的记录页。
- 记录页只读取当前游戏的 `Session`：扑克牌桌显示累计胜、平、负、胜率和本局最近 8 条操作记录；塔罗指引不设胜负，改为显示当前牌面与本局记录。累计战绩随手动存档保存，当前对局的操作记录在重新发牌后重新开始。
- 牌桌右上角的「大厅」可返回主界面；主界面和中间页可按 Esc 逐层返回，退出前会弹确认框。牌桌顶部标签仍可直接切换三张牌桌。

![选择游戏](docs/select.png)

![历史记录](docs/history.png)

## 编译和复测

环境为 64 位 Windows 10/11，安装中文字体及 MinGW-w64 g++，将其 bin 目录加入 PATH。本次复测使用 g++ 16.1.0 x86_64。无需联网，无需 Qt 或独立图片资源。重新编译前先关闭正在运行的同名程序。在项目根目录的 PowerShell 运行以下命令。

~~~powershell
g++ --version
.\build.bat
.\test.bat
.\visual-test.bat
.\tarot-preview.bat
.\CardWorkshop.exe
~~~

build.bat 编译 src 下三个 cpp 文件，启用 -std=c++11 和静态链接 C++ 运行库。测试会在 build 下生成临时文件，测试明细见 [测试记录](docs/TESTS.md)。tarot-preview.bat 会在 build 下生成塔罗牌面预览 `tarot-preview.png` 与单卡 `tarot-star.png`。源文件使用 UTF-8。

## 塔罗指引 · 单张指引

22 张大阿卡纳与一张牌背全部由 GDI+ 程序化绘制，已经作为第三款游戏接入目录和牌桌。选择「开始游戏 → 塔罗指引」后：点击「抽取一张」发出背面牌，点击「翻开」查看牌名、英文名、正位或逆位及关键词，点击「再抽一张」重新洗牌；尚未翻开时点「重新抽取」会先确认。抽牌时正逆位由独立的种子随机流决定：逆位会把整张牌面旋转 180°，并显示该牌的逆位关键词。首版只支持单张牌阵，不计胜负。

![塔罗指引牌桌](docs/tarot-guidance.png)

运行 `.\tarot-preview.bat` 仍可重新生成全部 22 张牌面的对照图；牌面、逆位旋转、牌背和悬停/置灰接口都在 `Paint` 中。

![塔罗牌面预览](docs/tarot-preview.png)

![星星单卡](docs/tarot-star.png)

## 六步演示

1. 启动 demo.bat。21 点牌桌上玩家拿到红桃 6、方块 A，庄家明牌为红桃 2。
2. 点击「停牌」。庄家补至 26 点爆牌，右侧胜场变为 1。正常游玩也可多次要牌，A 自动按 1 或 11 计算。起手任一方为 21 点即结算，双方同点平局。无下注、分牌或保险。
3. 切到「王牌争夺」，点击最左边的黑桃 8。电脑跟红桃 2，玩家得 1 分。点「下一轮」后由上一轮赢家先出。
4. 点击「保存」或按 Ctrl+S。所有牌桌写入同一个存档。再出一张牌，观察分数和记录变化。
5. 关闭窗口，再次启动 demo.bat，点击「读档」或按 Ctrl+O 并确认。核对手牌、轮次和其他牌桌战绩。
6. 打完八轮，查看总分，点「再来一局」。中途重新发牌需确认，放弃未完局不计入战绩。滚轮可翻阅当前牌局记录，F1 打开规则，Esc 关闭对话框。

![王牌争夺](docs/trump.png)

王牌争夺使用 52 张牌。翻出一张指示牌决定王牌花色，双方各持八张。必须跟首张牌的花色，缺门才能任出，暗色牌不可选。同花色按 A、K、Q、J、10 至 2 降序比较。异花时，只有王牌能压过首张牌。前七轮各 1 分，末轮 2 分，总分高者胜。电脑优先用代价最低的牌赢下当前轮，否则保留王牌和大牌。

## 存档和演示数据

正常模式用程序旁的 workshop.sav，演示模式用 workshop.sav.demo。每种模式各有一个手动存档位置，保存会覆盖该模式旧档，退出不会自动保存。演示模式只固定首次发牌，重新发牌仍会洗牌。docs/example.sav 是相同的初始局备份，复现时直接用 demo.bat 即可。所有牌局均为模拟数据。

存档按顺序记录格式版本、选中桌、各桌规则标识、种子、历史战绩、已接受的动作和校验值。当前格式为 `WORKSHOP-2`；读取时也接受 `WORKSHOP-1`，在验证旧文件完整后恢复原两张扑克牌桌，并为新增的塔罗指引补一个空牌桌。发牌使用固定的 Fisher–Yates 算法与 mt19937。读取时在临时对象内完整重放并核对编码，成功后才替换当前对象。校验用于检测意外损坏。保存先写临时文件，成功关闭后再替换原文件。

## 类职责与生命周期

| 类或接口 | 文件 | 职责与所有权 |
|---|---|---|
| `Card`、`PokerCard`、`TarotCard`、`Deck<CardT>` | src/table.h、table.cpp | `Card` 是抽象卡牌接口，定义虚析构、`typeKey` 和 `name`。`PokerCard` 负责标准 52 张牌的编号、花色、点数、比大小点数和显示名；`TarotCard` 负责 0–21 号大阿卡纳的中英文名、关键词与边界校验，并提供 `majorPack()`。`Deck` 是通用类模板，按值保存传入的牌表、用种子洗牌、抽牌移除末项，空堆抛出异常。 |
| Game、PokerGame | src/table.h | Game 保存日志及结果，提供虚析构、act 和 view。PokerGame 是标准扑克玩法的中间基类，持有 Deck<PokerCard> 与双方 PokerHand，并提供 hands 辅助函数。 |
| Blackjack、Trump | src/games.cpp | 都派生自 PokerGame，构造时完成发牌，处理合法动作、电脑策略、结算和公开视图。两者共用 PokerGame 的牌堆、手牌与胜负记录逻辑。 |
| TarotGame | src/games.cpp | 派生自 Game，用 Deck<TarotCard> 洗 22 张大阿卡纳，并用 seed 派生的独立随机流决定正逆位；处理 TarotDraw、TarotReveal 的抽取→翻开状态转换，翻开后结果记为 Completed，不计入胜平负统计。 |
| Rules、catalog | src/games.cpp | 静态规则目录在首次调用时创建，保存玩法标识、名称、英文名、一句话简介、徽记、规则说明和构造函数指针。 |
| Session | src/table.cpp | 通过 unique_ptr 独占 Game。重新发牌时销毁旧局，保留累计战绩。只记录成功操作。 |
| Workshop | src/table.cpp | 按值拥有各玩法的 Session。管理选桌和整个存档，随应用退出销毁。 |
| App、Stage、Scene、TarotScene、MenuScene、Paint | src/gui.cpp、paint.h | App 在窗口消息循环期间存活，拥有 Workshop 并保存当前页面状态。Stage 提供命中区域、按钮、共用顶栏和弹窗；MenuScene 绘制主界面、共用游戏选择页与分游戏历史页，Scene 绘制扑克牌桌，TarotScene 绘制单张指引牌桌。每次重绘临时创建场景，Paint 封装文字与牌面绘制。UI 层的 `CardVisual`（牌种、编号、正反、逆位）和 `CardPose`（中心、缩放、热区/遮罩）交给唯一入口 `drawCard()`，由它统一处理阴影、正逆位旋转和遮罩，再按 `CardKind` 分派到 `pokerFace()`、`pokerBack()`、`tarotFace()`、`tarotBack()`；`Card`、`PokerCard`、`TarotCard` 业务类不依赖 GDI+。 |

## 扩展新玩法

当前已有两种牌桌界面：Scene（标准扑克牌）和 TarotScene（单张塔罗指引）。新增玩法需要修改 C++ 并重新编译；若桌面结构明显不同，需要扩展 View 与 Scene。

1. 在 src/games.cpp 内派生 Game，构造函数接受 uint32_t seed。标准扑克玩法可派生 PokerGame 并复用其 `Deck<PokerCard>`、player、cpu 和 hands 辅助函数；其他牌种派生 Game 后自行定义牌堆和手牌类型，可参考 TarotGame。新玩法只从自己的牌堆发牌，电脑的选择需可重放。
2. 实现 bool act(int code)。先验证阶段、手牌归属和规则，失败立即返回 false。成功后再移牌、更新日志和结果。沿用 PokerGame 的玩法用 0 至 51 表示手牌编号；塔罗指引使用 55/56，新操作可在 Move 或独立枚举中登记未占用编号。
3. 实现 View view() const。扑克牌填写 top、bottom、分数、状态与 buttons；塔罗通过 `View::tarot` 中的 `TarotPlacementView` 返回牌位、是否翻开与逆位。场景根据牌位类型选择 Scene 或 TarotScene；新增第三种桌面结构时，增加对应场景。
4. 在 catalog() 加入唯一标识、名称、英文名、一句话简介、徽记、规则和 create<新类>。共用游戏选择页和历史记录页会按目录自动增加对应条目。为新规则添加初始化、非法操作、完整对局和恢复测试。规则或目录发生不兼容变化时递增存档版本并按需实现旧档迁移。

## 课程材料

[需求原文](requirements.md) · [演示稿及讲者备注](docs/Demo.pptx) · [测试结果](docs/TESTS.md) · [AI 与来源记录](docs/SOURCES.md)

按课程要求由 2 至 3 人组队，单人完成需向教师申请批准并联系助教。提交前按实际情况补齐成员分工和核验记录。每人另交一页个人贡献，包含本人手写的实现伪代码及同伴评审贡献。
