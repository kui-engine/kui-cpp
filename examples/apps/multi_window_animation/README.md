# Multi Window Animation

一个进程、三个窗口、一个 `Platform::run()` 事件循环，三个窗口里的动画各跑各的，关掉任何一个窗口三个一起关。

- **怎么操作**：三个窗口在主显示器工作区里居中并排。窗口 1（transitions）：悬停卡片或点「Next card」看 transition（背景色、边框色、位移），「Fill / Empty」让进度条 2 秒过渡到满宽 / 回到 0；
  窗口 2（keyframes）：六个 `@keyframes` 动画，「Pause / Play」切 `animation-play-state`；窗口 3（composited）：多重 transform 的轨道、`box-shadow` 呼吸、宽度动画的柱条、变色色带，同样能暂停。
  每个窗口的「Focus next」把焦点交给下一个窗口，「Close all」发关闭请求（与标题栏的关闭按钮同一条路），右上角切这个窗口自己的明暗主题。
- **看哪里**：每个窗口工具条上是这个窗口自己的序号、尺寸、位置（窗口自己的 `resize` / `move` 事件里重读）；暂停一个窗口的动画，另外两个窗口照常在动。
- **一张页面三种视图**：三个窗口载入同一张 `page.html`，宿主给根元素设 `data-view`（`transitions` / `keyframes` / `composited`），样式表只显示对应的一节。
- **文件**：`page.html` 是各语言共用的页面（共享样式 `../../_shared/kui-example.css`），`main.cpp` 是 C++ 母版；C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/multi_window_animation/`，
  第一个窗口来自共享运行时，第二、三个窗口由入口自己建；C++ Wrapper 与母版同源编译。DevTools 测试开关：第 N 个窗口在 `KUI_EXAMPLE_DEVTOOLS_PORT + N - 1` 上。
- **与 `native/multiwindow/` 的区别**：那四个示例讲窗口之间的关系（两个独立窗口、父子与模态、窗口间传消息、窗口定位）；这里讲多个窗口同时跑动画、共用一个事件循环。
