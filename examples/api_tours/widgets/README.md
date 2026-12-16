# KUI API — native widgets

API 巡览：原生控件 ListView、TreeView、VirtualList——宿主把它们挂进页面容器，每个选择 / 展开 / 滚动 / 数据方法调一次并核对读回的状态，页面顶部 `#tour-result` 显示 PASS n/n。

- **演示的 API**（页面三个面板，API 名按 C ABI 写）：
  - ListView（两个 200 行、行高 30 的列表，左单选右多选）：`select` · `deselect` · `select_range` · `clear_selection` · `is_selected` · `get_selected` ·
    `get_focused_index` · `set_item_count` · `refresh` · `scroll_to_index` / top / bottom · `get_state`；
  - TreeView（12 个节点、多选、行高 26）：`expand_all` · `collapse_all` · `collapse` · `toggle` · `select` · `toggle_select` · `select_range` · `select_all` ·
    `clear_selection` · `is_selected` · `get_selected(_index)` · `get_node(_child)` · `get_node_count` · `set_node` · `refresh` · `scroll_to_node` · `get_visible_row_count`；
  - VirtualList（1000 行、行高 24，只渲染可见行；焦点行琥珀色，插入的行写「New n」）：`set_focused_index` · `move_focus` · `insert_items` · `remove_items` ·
    `set_total_items` · `refresh` · `scroll_to_index` / top / bottom · `get_state`。
  - 页面底部隐藏的 `#scratch` 里另建一棵单选树，核对单选、`set_node` 与 setup 之后加的节点要 refresh 才出现。
- **怎么运行与操作**：窗口 1100×780。打开后宿主跑完自检（共 44 条），`#tour-result` 变成「PASS n/n」。点列表行或按钮操作：
  ListView 的 select(2) / select(4) / select_range(6,9) / deselect(2) / clear / scroll_to_index(100) / top / bottom / set_item_count / refresh；
  TreeView 的 expand_all / collapse_all / toggle(src) / collapse(core) / select(core) / toggle_select(docs) / select_range(main.c) / select_all / clear /
  scroll_to_node(README) / set_node(README)；VirtualList 的 set_focused_index(10) / move_focus(-1) / move_focus(+1) / insert_items(0,3) / remove_items(0,3) /
  scroll_to_index(500) / top / bottom / set_total_items / refresh。右上角按钮切明暗主题。
- **看哪里**：`#tour-result`；各面板读数区（选中集、焦点、渲染行范围、节点与可见行数、最近一个事件）；最下面的 Self-check log（`#tour-log`）。
  行色由宿主的控件配置给、两套主题一样：列表选中行 `#2563eb`、树选中行 `#16a34a`、虚拟列表焦点行 `#f59e0b`，用例按这些颜色做像素抽查（10 个像素步）。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include `../../native/common/tour_runtime.h`，原生 C++ 与 C++ Wrapper 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/widgets/`；用例 `tests/example_ports/cases/kui_api_widgets.json`（五路同一份）。
- **已知差异**：
  - 原生 C++ 侧 skip 一条：`tree.get_node-missing`（原生 `TreeView::node()` 不检查下标；Wrapper 报 `KUI_ERR_NOT_FOUND`），用例不断言；原生 `tree.get_node_child` 改核子节点个数。
    相关登记 T-DEBT-NATIVE-CPP-API-NO-STATUS-CODES。
  - `TreeView::setNode` 是 Wrapper 的；原生改 `node()` 返回的可写引用（text / icon / disabled），与 C ABI `kui_tree_view_set_node` 同语义。
    ListView 的渲染范围 Wrapper 直接读，原生在它的 `virtualList()` 上读。
  - 原生单选 TreeView 的 `selectedIndices()` 是空集（只记多选集合），C ABI 的 `kui_tree_view_get_selected` 自己按单选取 `selectedIndex` 补齐，
    所以 Wrapper / C / Go / Rust 不受影响；`main.cpp` 的 `tree_selected()` 在原生侧对单选树按 C ABI 同样的规则读，修好后删掉这个分支。
    见 T-BUG-NATIVE-TREEVIEW-SINGLE-SELECT-SELECTED-INDICES-EMPTY。
  - 三个控件容器高度固定、宽度随面板，按钮都在 1100×780 首屏（像素检查截视口，点按钮不能让页面滚走）。
