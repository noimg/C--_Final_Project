# Card Simulator 基座（Twenty-One 示例）

这是一个 C++11 / Win32 桌面卡牌模拟器基座。当前示例是 21 点（Twenty-One），以后可以在 `ICardGame` 接口上增加其他卡牌游戏，窗口不需要重写。

## 构建与运行

要求：Windows、MinGW g++（支持 C++11）。在项目根目录执行：

```bat
build.bat
build\CardSimulator.exe
test.bat
```

GUI 操作：

- **New round**：开始新局。
- **Hit**：给玩家发一张牌；爆牌后本次操作结束。
- **Stand**：庄家自动补牌至 17，并结算胜负。
- **Save / Load**：将当前局保存到/恢复自 `blackjack.save`。

牌面使用 `AS`（黑桃 A）、`10H`（红桃 10）这样的短标签。绿色牌桌同时显示双方牌、分数、状态和按钮可用状态。

## 设计与职责

| 类 | 职责 | 协作 |
|---|---|---|
| `Card` | 保存点数和花色，生成牌面文本 | 被 `Deck` 和游戏状态使用 |
| `Deck` | 创建 52 张牌、洗牌、发牌 | 向 `BlackjackGame` 提供牌 |
| `ICardGame` | 通用桌面宿主契约：状态、动作、持久化 | `BlackjackGame` 实现 |
| `BlackjackGame` | 21 点规则、分数、状态转换、存档 | 使用 `Deck`，由 Win32 窗口调用 |
| `main.cpp` | Win32 GUI 绘制与按钮事件 | 只依赖 `ICardGame` |

对象由窗口中的 `std::unique_ptr<ICardGame>` 持有；游戏结束后仍保留牌面，直到新局或窗口退出。所有拒绝操作先检查状态，失败时不修改游戏状态。

## 测试结果

`test.bat` 编译并执行 7 个测试：初始化发牌、A 的边界计分、软牌转 1、结束后 Hit 被拒绝且状态不变、保存、重启后加载、损坏存档被拒绝且状态不变。当前结果：**7/7 passed**。

## AI / 外部来源记录

实现期间使用 Codex AI 生成初始类结构、Win32 绘制骨架和测试草稿；随后通过 `test.bat` 的 7 项测试和 GUI 编译检查逐项复核并修正存档读取顺序。未复制外部代码或在线依赖。
