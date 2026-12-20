# 桌游工坊（Tabletop Game Workshop）

桌游工坊是一款基于 C++11 和 Win32 的 Windows 离线桌游模拟器，提供 21 点、王牌争夺和塔罗指引三种玩法。每张牌桌独立保留进度，切换回来就能继续上一局。

![桌游工坊的游戏选择界面](docs/select.png)

## 三种玩法

| 玩法 | 规则简介 |
| --- | --- |
| [21 点](docs/blackjack.png) | 选择要牌或停牌，在不超过 21 点的前提下尽量比庄家更接近 21 点。A 可算作 1 点或 11 点。 |
| [王牌争夺](docs/trump.png) | 你和电脑各持八张牌。跟牌时必须跟同花色，缺门时可用王牌压过其他花色。前七轮各 1 分，末轮 2 分，总分高者获胜。 |
| [塔罗指引](docs/tarot3-future.png) | 从 22 张大阿卡纳中抽取单张牌，或按「过去、现在、未来」依次翻开三张牌，查看每张牌的正逆位和对应关键词。 |

所有牌面和牌背均由 GDI+ 绘制，无需额外的图片资源。可查看[完整塔罗牌面预览](docs/tarot-preview.png)。

## 快速开始

在 64 位 Windows 10/11 上，双击 `CardWorkshop.exe`，点击「开始游戏」并选择玩法。

如需从源码编译，请先安装 MinGW-w64（含 g++），将其 `bin` 目录加入 `PATH`，然后在项目根目录打开 PowerShell，依次运行以下命令。

```powershell
.\build.bat
.\CardWorkshop.exe
```

- **切换牌桌**　点击顶部标签切换玩法，按 `F1` 查看当前规则。
- **查看记录**　从大厅进入「历史记录」，可查看各桌的本局操作。两款扑克游戏还会统计胜平负和胜率，塔罗指引则展示当前牌面。
- **保存与读档**　按 `Ctrl+S` 将所有牌桌的进度和战绩保存到程序目录下的 `workshop.sav`，按 `Ctrl+O` 读档。每次保存都会覆盖旧档，**退出时不会自动保存**。

## 项目结构

| 核心类 | 职责 |
| --- | --- |
| `Card`、`PokerCard`、`TarotCard`、`Deck<CardT>` | 定义卡牌接口和两种牌型。牌堆模板按值保存卡牌，负责洗牌与抽牌。 |
| `Game`、`PokerGame`、`Blackjack`、`Trump`、`TarotGame` | `Game` 定义操作和牌桌视图接口。两种扑克玩法通过 `PokerGame` 共用牌堆和手牌管理，`TarotGame` 独立处理牌阵和正逆位。 |
| `Session`、`Workshop` | 每个 `Session` 通过 `unique_ptr` 独占一局游戏，记录有效操作和战绩。`Workshop` 持有所有牌桌的 `Session`，统一管理切换和存档。 |
| `App`、`Stage`、`Paint` | `App` 持有 `Workshop` 并处理窗口消息，`Stage` 管理界面交互区域，`Paint` 绘制文字与卡牌。 |

## 测试与演示

- 运行 `.\test.bat` 检查游戏规则、跨进程读档、界面和塔罗牌面。测试截图与示例存档生成在 `build` 目录，详见[测试记录](docs/TESTS.md)。
- 运行 `.\CardWorkshop.exe --demo` 以固定起手牌进入 21 点。演示模式使用独立存档 `workshop.sav.demo`，重新发牌时会洗牌。
- 运行 `.\debug.bat` 后，可右键翻转、旋转或预览 Move 移动来检查动画，操作仅影响显示。目前的 Move 是单张牌的通用缓动预览，发牌阶段与开始发牌按钮尚未加入。
- 翻牌假光在 35% / 50% / 65% 三阶段的调整前后对比见[翻牌假光调整记录](docs/FLIP.md)。

[项目需求](requirements.md) · [英文架构演示稿及讲者备注](docs/Demo.pptx) · [AI 使用与来源记录](docs/SOURCES.md)
