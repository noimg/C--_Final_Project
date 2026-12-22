# 桌游工坊（Tabletop Game Workshop）

用 C++11 和 Win32 开发的 Windows 离线桌游。三张牌桌各自保留进度，切换后可继续上一局。

![游戏选择界面](docs/select.png)

| 玩法 | 核心规则 |
| --- | --- |
| [21 点](docs/blackjack.png) | 要牌或停牌，尽量比庄家更接近 21 点且不爆牌。A 算 1 或 11 点。 |
| [王牌争夺](docs/trump.png) | 每人八张牌，优先跟同花色，缺门可出王牌。前七轮各 1 分，末轮 2 分，总分高者胜。 |
| [塔罗指引](docs/tarot3-future.png) | 抽一张牌，或按「过去、现在、未来」翻开三张牌，查看正逆位和关键词。 |

## 快速开始

在 64 位 Windows 10/11 上，从 [GitHub Releases](https://github.com/noimg/C--_Final_Project/releases/latest) 下载最新版 [CardWorkshop.exe](https://github.com/noimg/C--_Final_Project/releases/latest/download/CardWorkshop.exe)，双击即可运行。

点击「开始游戏」选择牌桌。扑克玩法点击「开始发牌」，塔罗玩法选择抽牌数量后点击翻牌。

- 点击顶部标签切换牌桌，按 `F1` 查看规则。大厅的「历史记录」可查看本局操作和扑克战绩。
- 按 `Ctrl+S` 覆盖保存所有牌桌到 `workshop.sav`，按 `Ctrl+O` 读档。**退出时不会自动保存。**

从源码编译时，安装 MinGW-w64 并将其 `bin` 目录加入 `PATH`，在项目根目录用 PowerShell 运行以下命令。

```powershell
.\build.bat
.\CardWorkshop.exe
```

## 项目结构

`App` 处理窗口消息，`Workshop` 管理牌桌和存档。每张牌桌的 `Session` 用 `std::unique_ptr<Game>` 独占当前游戏，通过虚函数 `act()` 执行操作、`view()` 获取界面数据。

```mermaid
classDiagram
    direction TB
    App *-- Workshop
    Workshop *-- "1..*" Session
    Session *-- Game
    class Game {
        <<abstract>>
        +act(int code) bool
        +view() View
    }
    Game <|-- PokerGame
    Game <|-- TarotGame
    PokerGame <|-- Blackjack
    PokerGame <|-- Trump

    class Deck~CardT~
    PokerGame *-- Deck : PokerCard
    TarotGame *-- Deck : TarotCard
    Deck ..> PokerCard
    Deck ..> TarotCard
    PokerCard --|> Card
    TarotCard --|> Card
    class Card {
        <<abstract>>
        +typeKey() string
        +name() Text
    }

    Stage ..> App
    Paint <|-- Stage
    Stage <|-- MenuScene
    Stage <|-- Scene
    Stage <|-- TarotScene
```

空心三角指向基类，实心菱形标在拥有对象的一端，虚线表示使用关系。例如，`Blackjack` 和 `Trump` 继承 `PokerGame`，各自持有一副 `Deck<PokerCard>`。塔罗使用同一模板创建 `Deck<TarotCard>`。

## 测试与演示

- `.\test.bat` 检查规则、读档和界面，详见[测试记录](docs/TESTS.md)。
- `.\CardWorkshop.exe --demo` 以固定起手牌进入 21 点，使用独立存档 `workshop.sav.demo`。
- `.\debug.bat` 可拖动、翻转和旋转卡牌，详见[动画设置与调试](docs/CONTROLS.md)。

[项目分工](docs/SOURCES.md) · [演讲 PPT](docs/Demo.pptx)
