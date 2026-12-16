# KUI API — geometry, scroll & focus

API 巡览：盒子几何、滚动、锚定定位、文字测量、焦点与指针捕获；启动时逐个调用，把读回的数字和页面 CSS（以及彼此）核对，页面顶部 `#tour-result` 显示 PASS n/n。

- **演示的 API**（页面六个面板，API 名按 C ABI 写）：
  - Box metrics：`get_bounding_rect` · `get_client_metrics` · `get_offset_metrics`（红框 padding 10、border 4，外框是它的 offset parent）；
  - Scrolling：`get_scroll_metrics` · `set_scroll_position` · `scroll_by` · `scroll_into_view` · `start_momentum_scroll`（120px 高的滚动框里一块 600×400）；
  - Anchored placement：`position_relative_to`（placement、offset、flip、clamp；黄色 fixed 弹出块贴着紫色锚点）；
  - Text measurement：`measure_text`（字号 / 字重 → 宽度、ascent、descent、行高，与布局同一套排版）；
  - Focus：`focus` · `blur` · `has_focus`（按钮、输入框、带 tabindex 的 div 能聚焦，普通 div 不能）；
  - Pointer capture：`set_pointer_capture` · `has_pointer_capture` · `release_pointer_capture`（持有鼠标时框变绿）。
- **怎么运行与操作**：窗口 1100×780。打开后宿主跑完自检（共 34 条，原生与 Wrapper 相同），`#tour-result` 变成「PASS n/n」。面板按钮在看得见的盒子上手动重复：
  Show metrics / Toggle padding；Scroll by +40 / Scroll right +50 / To the end / To top；Below (start) / Right (center) / Left (end)；
  Smaller / Larger / Toggle bold；Focus input / Focus div / Focus plain / Focus + blur input；Capture / Release / State。右上角按钮切明暗主题。
- **看哪里**：`#tour-result`；各面板读数框（如 `#geo-out` 的「rect 236x76 | client 6,6 224x64 | offset 18,18」）；最下面的 Self-check log（`#tour-log`）。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include `../../native/common/tour_runtime.h`，原生 C++ 与 C++ Wrapper 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/geometry_focus/`；用例 `tests/example_ports/cases/kui_api_geometry_focus.json`（五路同一份）。
- **已知差异**：
  - 原生 C++ 没有 skip，两边检查完全相同。差异由 `tour_runtime.h` 抹平：指针捕获检查注入的鼠标（Wrapper 经 `Document::dispatchMouse`，原生经文档的 EventDispatcher，
    都是真实输入的派发路径）、文字测量（两边同一组渲染后端调用）、行内样式读法；`startMomentumScroll` 失败时 Wrapper 抛 `kui::Error`、原生不抛。
  - 注入坐标与定位都按视口算，所以滚动框、定位锚点与「somewhere else」放在 1100×780 首屏；滚动框限宽 480px（必须比 600 宽的内容窄，夹紧检查才成立）。
  - 自检的 `scroll.scroll_into_view` 用 `scrollIntoView(true)`，按规范连根滚动一起滚，巡览开局页面是滚过的状态。
  - `pos.flip` 用「viewport margin = 锚点 y」让上方放不下、期望翻到下方，下方放不放得下实际依赖前一条 `scrollIntoView(true)` 把整页滚上去；
    五种语言同改留给后续，见 T-DEBT-API-TOUR-GEOMETRY-POS-FLIP-DEPENDS-ON-REVEAL-PAGE-SCROLL。
