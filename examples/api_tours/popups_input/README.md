# KUI API — popups, toasts & input pickers

API 巡览：宿主驱动文档的浮层——提示条（toast）、tooltip、右键菜单与 `<input>` 的选择器面板；启动时逐个调用、按读回的状态自检，
页面顶部 `#tour-result` 显示 PASS n/n。

- **演示的 API**（页面五个面板，API 名按 C ABI 写）：
  - Toasts：`show_toast` · `get_toast_count` · `dismiss_toast` · `dismiss_all_toasts`（右下角的文档内通知，计数含还在播退场动画的）；
  - Tooltip：`show_tooltip` · `set/get_tooltip_theme` · `set/get_tooltip_delay` · `dismiss_popup`（延迟作用于悬停 `title=""` 的 tooltip）；
  - Context menu：`show_context_menu` · `set/get_default_context_menu_enabled`；
  - Popup layer state：`has_popups` · `has_popup_of_type` · `dismiss_popups_of_type` · `dismiss_popup` · `dismiss_all_popups`；
  - Input pickers：`element_open_input_picker` · `get_input_picker_state` · `get_input_picker_target` · `set_input_picker_month` / `_time` / `_color_hsv` ·
    `commit_input_picker` · `close_input_picker` · `set_input_picker_enabled`（date / time / datetime-local / color 四种输入，外加一个没有面板的 text）。
- **怎么运行与操作**：窗口 1100×780。打开后宿主跑完全部调用，提示条退场动画之后 `#tour-result` 变成「PASS n/n」。面板按钮带可见效果地重复这些调用：
  Show toast / Dismiss last / Dismiss all / Count；Show tooltip、Hide (dismiss_popup)、Toggle theme（默认 / 紫色）、Cycle delay；
  Show menu、在虚线框里右键弹出宿主菜单（Toggle default menu 打开后改弹内置默认菜单），选中一项报出它的 id；
  Show both 同时开 tooltip 与菜单，再按类型（Dismiss tooltips）、按 id（Dismiss menu by id）或全部（Dismiss all）关掉；
  Open date picker / Close picker、Pick 18:45、Pick 2027-01, 22:10、Pick green（打开面板、设值并提交），Toggle enabled 停用 / 启用选择器。右上角按钮切明暗主题。
- **看哪里**：`#tour-result` 是判定；各面板下方的读数框（`#toast-out`、`#tip-out`、`#menu-out`、`#pop-out`、`#pick-out` 与输入框当前值 `#pick-values`）
  是按钮结果；tooltip 画在 Anchor 下方；最下面的 Self-check log（`#tour-log`）每条检查一行。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include `../../native/common/tour_runtime.h`，原生 C++ 与 C++ Wrapper 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/popups_input/`；用例 `tests/example_ports/cases/kui_api_popups_input.json`（五路同一份，含 tooltip 落点与颜色输入框的像素步）。
- **已知差异**：
  - 原生 C++ 侧 skip 两条（用例不断言）：`tooltip.bad_position`（越界位置只有 C ABI 报 `KUI_ERR_INVALID_ARG`，T-DEBT-NATIVE-CPP-API-NO-STATUS-CODES）、
    `menu.no_items`（原生 `PopupManager` 不拒绝空菜单——先关掉已开的菜单、再推一个空菜单；Wrapper 对空列表直接返回 0，C 版得 INVALID_ARG；
    T-BUG-POPUP-MANAGER-ACCEPTS-EMPTY-CONTEXT-MENU）。
  - 越界值：原生 `PopupManager` / `InputPicker` 的 setter 不校验也不报错（tooltip 延迟 -5、圆角 -1、月份 13、24:00、色相 400、弹层类型 9 原样写进去），
    这几次越界调用原生侧不做，同名检查只核两边都有的读回部分；Wrapper 抛 `kui::Error`（`status()` 是 INVALID_ARG）。
  - 打开选择器：`InputPicker::open` 两边都不回状态；要显示状态的地方 Wrapper 调 C ABI `kui_element_open_input_picker`，原生照那条 C ABI 的实现判定
    （不是 `<input>` 为 INVALID_ARG，选择器停用或这种输入没有面板为 NOT_SUPPORTED）。原生 `open` 收 `HTMLInputElement*`，Wrapper 收 `Element*`。
  - 菜单项 id 是项的序号，每项有自己的回调，菜单关掉时回调一起销毁（`menu.release_fn` 数的就是这个）。输入框当前值经 `kui::examples::controlValue` 读。
  - 页面：tooltip 锚点行与右键菜单框放在各自的按钮与输出之前——输出折行不再把锚点下推（宿主先按矩形开弹层、再写输出）。
