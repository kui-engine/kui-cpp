# Virtual List Example

两个虚拟化组件撑大数据量：VirtualList（十万行）与 ListView（五万项单选列表），DOM 里始终只有视口附近的几十行。

- **怎么操作**：滚动左边的列表；「+1000 start / middle / end」「−1000 middle」批量增删；Index 框填行号点 Go，或点「Jump to 50,000」「Top」。右下 ListView 点一项选中（禁用项点不动），
  点列表后用 ↑ / ↓ 移动选中（跳过禁用项）、Enter「打开」，Clear 清掉选中；右上按钮切明暗主题。
- **看哪里**：右上「VirtualList state」是宿主读回的组件状态与真实 DOM：总行数、渲染区间、DOM 里的行数、回收池、总高度、滚动位置、建表耗时、最近一次增删（耗时随机器变，只作参考）；
  ListView 下面是当前选中项。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版）；C / Go / Rust 入口在 `examples/{c,go,rust}/apps/virtual_list_example/`，C++ Wrapper 与母版同源编译。
- **与 `native/advanced/05_virtual_list` 的分工**：那边是一万行的焦点 / 键盘 / 激活模型；这里是规模、批量增删的滚动补偿与耗时、ListView。
- **说明**：ListView 组件自己不处理键盘，↑ / ↓ / Enter 由宿主接；跳到最后一屏里的行时宿主改用 `scrollToBottom`（`scrollToIndex` 在最后一屏会让视口顶上空一行，见工作日志）。
