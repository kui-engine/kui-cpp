# Frameless Window App

声明式的无边框应用外壳：窗口按普通窗口创建，页面根元素上的 `frameless` / `shadow` / `sizeable` 三个属性在加载时把它变成无边框、带阴影、边缘可缩放的窗口，标题栏、导航、状态栏都由页面自己画。

- **怎么操作**：拖标题栏或状态栏移动窗口，双击标题栏最大化，拖窗口边缘缩放；右上三个按钮最小化 / 最大化·还原 / 关闭；左侧导航切换内容；标题栏中间的搜索框按文字过滤收件箱；状态栏右边切明暗主题。
- **看哪里**：Window 面板是宿主读回的窗口真实状态（无边框、阴影、边缘缩放——页面属性生效的证据——以及状态与尺寸），状态栏写「状态 · 宽 × 高」，最大化按钮的图标与提示跟着状态换。
- **与 `native/frameless/01_basic_frameless` 的区别**：那边是用 `WindowConfig.frameless` 与运行时 API 开关无边框、演示关闭确认；这里宿主不碰窗口样式，只靠页面声明，演示一个完整的应用布局
  （拖拽区与 no-drag 控件混排：标题栏里的搜索框、状态栏里的按钮）。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版）；C / Go / Rust 入口在 `examples/{c,go,rust}/apps/frameless_window/`，C++ Wrapper 与母版同源编译。
  `examples/html_loader/samples/70_frameless_window.html` 是 html_loader 自己的样例，与本示例无关。
- **平台**：Windows 实测；Linux / macOS 的拖拽区、边缘缩放与阴影由各自的平台层实现，未逐项核对。
