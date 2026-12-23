# 牌堆 `Deck<CardT>` 与可选查看/检索规则

`Deck<CardT>` 位于 `src/table.h`，只管理牌序、确定性随机和牌堆级可见性；不处理牌位、逆位或渲染。

> **历史编号说明**：提交 `1685a38`（以及合并提交 `61b4e72`、原分支 `feat/issue-5-deck`）中的 `#5`，是开发过程中误把“牌堆与检索”功能设计登记为 GitHub Issue 产生的编号，**不是真实缺陷编号**。牌堆/检索属于功能设计跟进；GitHub 上有效的问题记录是 `#3`（渲染与窗口尺寸问题）和 `#4`（调试拖拽层序）。阅读提交历史时请以本说明为准。

## 基本接口

- 内部顺序：`pack_.front()` 为底部，`pack_.back()` 为顶部（下一张抽出的牌）。
- `draw()`：取走并返回顶部牌；空牌堆抛出 `std::out_of_range`。
- `peek(depth = 0)` / `top(count)`：只读查看顶部第 depth 张或前 count 张。
- `putOnTop(card)` / `putOnBottom(card)`：把牌放回顶部/底部。
- `find(pred)`：从顶到底找第一张满足条件的牌，返回距顶部的偏移（0 为顶），找不到返回 -1；不改变顺序。
- `takeAt(offset)`：取走指定偏移的牌，越界抛出 `std::out_of_range`；`takeFirst(pred, card)` 组合 `find` 与 `takeAt`。
- `shuffle()`：用牌堆内部保存的 `std::mt19937` 状态重新做 Fisher–Yates + 拒绝采样；构造时已执行第一次洗牌。相同种子和操作序列可复现。
- `orderedSnapshot()`：按顶到底复制一份牌序，仅供调试或明确授予顺序查看权的规则。
- `unorderedSnapshot()`：按牌名排序的规范内容视图，不暴露牌堆顺序；可用自定义比较器重载。
- `faceUp()` / `flip()` / `setFaceUp()`：牌堆级翻面标志，用于整叠可见性；不移动、不替换牌，也不改变塔罗的逆位语义。

## 可选规则

`DeckRuleOptions` 全部默认关闭（`allowUnorderedView`、`allowSearch`、`allowOrderedView`、`shuffleAfterSearch=true`、`shuffleOnSearchMiss=false`、`consumeActionOnMiss=false`），所以现有三款游戏默认行为和种子牌序不变。

- `visibleDeckCards(deck, options)`：开启 `allowOrderedView` 时返回顺序视图；否则开启 `allowUnorderedView` 时返回无序内容；否则返回空。
- `searchDeck(deck, options, predicate, found, log)`：只有 `allowUnorderedView && allowSearch` 同时开启才生效，否则返回 `NotAllowed`，不查看也不改动牌堆。
  - 找到：取走该牌（写入 `found`），默认洗剩余牌（`shuffleAfterSearch`），返回 `Found`，`actionConsumed=true`，可由调用方写入动作日志。
  - 未找到：不取牌，返回 `NotFound`；是否消耗行动（`consumeActionOnMiss`）、是否洗牌（`shuffleOnSearchMiss`）由规则决定。
  - 可用/不可用按钮只应由公开条件（手中是否有检索牌、回合阶段、行动数等）决定，不要根据牌堆里是否真有目标牌来禁用按钮，否则泄露隐藏信息。
  - 真正接入某个游戏时，检索动作及随后洗牌应进入 `Session::moves` / 日志，以便回放。

## 测试

`tests/check.cpp` 的用例 18 覆盖：顺序/顶部查看、只读检索、`takeAt` 越界、放回、确定性与重复洗牌、翻面不改牌序、默认规则拒绝访问、无序/顺序视图、检索成功与未找到的各分支、洗牌状态可复现以及扑克和塔罗两种牌堆。
