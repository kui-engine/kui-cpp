# KUI API — events

API 巡览：宿主眼里的 DOM 事件——传播与取消、监听器管理、事件对象，以及鼠标、键盘、输入和拖放的事件细节；启动时派发合成事件并注入真实输入后自检，页面顶部 `#tour-result` 显示 PASS n/n。

- **演示的 API**（页面六个面板，API 名按 C ABI 写）：
  - Mouse：`mouse_get_button` · `mouse_get_client_xy` · `mouse_get_offset_xy` · `mouse_get_page_xy` · `wheel_get_delta` · `get_related_target`；
  - Keyboard & focus：`key_get_key` · `key_get_code` · `key_get_modifiers` · `key_get_key_code` · `key_get_char_code` · `get_related_target` ·
    `input_get_data` · `input_get_input_type` · `input_get_is_composing`；
  - Drag & drop data：`drag_set/get/clear_data` · `drag_get_type(_count)` · `drag_get_file(_count)` · `drag_set/get_drop_effect` · `drag_set/get_effect_allowed`；
  - Propagation & cancelation：`dispatch_event` · `get_current_target` · `stop_propagation` · `prevent_default` · `get_flags`；
  - Listener management：`add_event_listener(_ex)` · `remove_event_listener` · `remove_event_listeners`；
  - Event object：`get_type` · `get_type_tag` · `get_flags` · `get_related_target`（以及拿错种类的访问器）。
- **怎么运行与操作**：窗口 1100×780。打开后宿主登记监听、派发合成事件，再注入真实鼠标 / 键盘 / 滚轮 / 输入法输入（与操作系统输入同一条分发路径），
  核对冒泡顺序、当前目标、stopPropagation、标志位与 preventDefault、捕获阶段、移除监听、三种坐标、related target、key / code / 修饰键、焦点事件、
  文本框的 InputEvent 和整套拖放数据 API，最后 `#tour-result` 显示「PASS n/n」。之后各面板响应真实输入：单击 / 双击 / 右键鼠标板、在 A / B 两个框之间移动；
  点 key pad 后按键（试 Ctrl / Shift），点第二个框移走焦点，在文本框里输入；把 chip 拖到放置区（或按 Simulate drag 注入同样的鼠标移动，桌面拖进的文件也会列出）；
  Bubbling / Non-bubbling / Stop at middle / Cancel；Add listener / Remove newest / Remove all / Fire "tick"；Inspect synthetic event。右上角按钮切明暗主题。
- **看哪里**：`#tour-result`；各面板读数框（如 `#prop-out` 的「ping: inner,middle,outer | …」、`#drag-seq` 的拖放事件序列、`#probe-out` 的合成事件属性）；
  最下面的 Self-check log（`#tour-log`）。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include `../../native/common/tour_runtime.h`，原生 C++ 与 C++ Wrapper 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/events/`；用例 `tests/example_ports/cases/kui_api_events.json`（五路同一份）。
- **已知差异**：
  - 原生 C++ 侧 skip 一条：`dispatch.detached`——「元素必须挂在文档上才能派发」是 C ABI `kui_element_dispatch_event` 的约定，原生派发器按 DOM 规范照样向游离节点派发；
    用例不单独断言这一行，原生 PASS 比其余四路少 1。
  - 拿错种类的访问器：Wrapper 按监听器参数类型取视图，视图与事件不符时抛 `kui::Error`（`status()` 是 `KUI_ERR_NOT_SUPPORTED`）；原生事件是哪个类就只有哪个类的访问器，
    等价读法是 dynamic_cast 不到那个类——两边都记成 NOT_SUPPORTED，检查相同。
  - related target：Wrapper 在 MouseEvent 视图上（focus / blur 的监听器也取 `MouseEvent&`），原生在 MouseEvent 与 FocusEvent 上；
    DataTransfer：Wrapper 是 `Event::dataTransfer()`（拖放事件之外是 nullptr），原生是 `DragEvent::dataTransfer()`。
  - 注入的坐标要命中视口内的盒子，所以鼠标 / 键盘 / 拖放三个面板排在第一行。
