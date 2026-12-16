# KUI API — Window

API 巡览：原生窗口——标题、尺寸与位置、窗口事件、状态、窗框形状、光标、原生菜单栏、快捷键、托盘图标与截图；
启动时逐个调用并自检，最后核对窗口完全回到原样，页面顶部 `#tour-result` 显示「PASS n/n (known bugs: 1)」。

- **演示的 API**（页面八个面板，API 名按 C ABI 写）：
  - Title, size and position：`window_get_title` · `set_title` · `get_size` · `resize` · `get_position` · `set_position` · `on_resize` ·
    `add_event_listener` / `remove_event_listener` / `remove_event_listeners`（"resize"）· `get_device_pixel_ratio` · `get_native_handle`；
  - Window state：`window_maximize` · `restore` · `is_maximized` · `minimize` · `is_minimized` · `set_fullscreen` · `is_fullscreen` · `has_focus` · `should_close`；
  - Frame shape：`window_set_frame_radius` · `set_frame_radii` · `get_frame_radii` · `clear_frame_radius` · `set_frameless` · `set_frameless_shadow` · `get_frame_state`；
  - Opacity, z-order, cursor, IME：`window_set_opacity` · `set_always_on_top` · `set_cursor` · `set_cursor_visible` · `set_ime_candidate_pos`；
  - Native menu bar：`window_set_menu_bar` · `menu_set_checked` · `menu_set_enabled` · `clear_menu_bar`；Keyboard shortcuts：`window_bind_shortcut` · `unbind_shortcut` · `unbind_all_shortcuts` · `set_shortcuts_enabled`；
  - Tray icon：`window_tray_is_active` · `tray_is_visible` · `tray_set_icon` · `tray_simulate_event` · `tray_popup_context_menu`；
  - DevTools and screenshot：`window_get_devtools_port` · `get_devtools_state` · `stop_devtools` · `save_screenshot`；
    另有只进自检日志的 `host.*`（立即出一帧、允许 / 禁止输入、渲染像素比、创建隐藏窗口）。
- **怎么运行与操作**：窗口 1100×780。打开后宿主跑完全部调用并把窗口放回原样（托盘图标隐藏创建、可能在通知区闪一下；截图写到临时目录后删掉），`#tour-result` 变成 PASS。
  面板按钮手动重复这些调用：改尺寸 / 标题、最大化 / 全屏往返、圆角与无边框、不透明度 / 置顶 / 光标 / 输入法候选位置、装菜单与改勾选 / 禁用、
  Bind F7 与 Press F7（Windows 向原生窗口发真实按键，其他平台请自己按 F7）、模拟托盘点击、截图与 DevTools 状态。虚线框按钮（Minimize、Pop up menu、
  Stop DevTools）会让渲染停下、弹系统菜单或断开检查器，自检和用例都不按，要人工确认。右上角按钮切明暗主题。
- **看哪里**：`#tour-result` 是判定；各面板下方的读数框（`#geom-out` / `#resize-out`、`#state-out`、`#frame-out`、`#look-out`、`#menu-out`、`#sc-out`、`#tray-out`、`#dt-out`）
  是按钮结果；最下面的 Self-check log（`#tour-log`）每条检查一行，已知缺陷的行记 known。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include `../../native/common/tour_runtime.h`，原生 C++ 与 C++ Wrapper 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/window/`；用例 `tests/example_ports/cases/kui_api_window.json`（五路同一份）。
- **已知差异**：
  - 已知缺陷：注入的 F7（DevTools / C ABI 注入按键，`kui::tour::injectKey` 直达文档的 EventDispatcher）触发不了窗口已绑定的快捷键——只有原生按键路径
    调用 `tryDispatch`；`sc.devtools-key-reaches-shortcut` 记 known（T-BUG-DEVTOOLS-INJECTED-KEYS-BYPASS-WINDOW-SHORTCUT-MANAGER），用例断言这一行是 known。
  - 真实按键只有 Windows 能注入（向原生窗口发 `WM_KEYDOWN` / `WM_KEYUP`）：用例对 `sc.native-key-fires` 按平台写期望（Windows ok、其他平台 skip），「Press F7」的读数同理。
    另外两条平台 skip 原生与 Wrapper 都有：菜单栏占客户区高度只在 Windows 核（`menu.set_menu_bar-client-area`），没有托盘的平台 skip `tray.simulate_event`。
  - 原生 C++ 侧 skip 一条（只在非 Windows）：`host.set_enabled`（窗口能否接受输入只有 Windows 有；Wrapper 在其他平台报 NOT_SUPPORTED，原生没有可问的句柄）。
  - 错误码：Wrapper 失败的 setter 抛 `kui::Error`，原生不报错误码；只靠 INVALID_ARG 才能核的不透明度 -0.1 / 1.5、光标 99 原生侧不调，同名检查只核两边都有的部分（T-DEBT-NATIVE-CPP-API-NO-STATUS-CODES）。
  - 菜单项 id：原生 `MenuItemDef` 没有 id、`Window` 只有 `setMenuBar` 与 `menuBar()`，原生侧照 C ABI 的实现做（记住菜单定义、按 id 改后重新 `setMenuBar`、
    清除是 `menuBar().destroy()`）。C 版的标题小缓冲区检查 C++ / Go / Rust 不做；`state.hide_show` 只有 C++ 有。
