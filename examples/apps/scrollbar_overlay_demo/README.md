# Scrollbar Overlay Demo

滚动条占不占版面（KUI 的 `-kui-scrollbar-overlay`、flex 列的 `overflow:auto`、`scrollbar-gutter`），以及程序里怎么滚动（`scrollTo`、`scroll-behavior: smooth`、动量甩动）。

- **怎么操作**：左上「Switch to auto / overlay」切第三个盒子的滚动条模式；右边 Top / Bottom、在 Row 框里填 1～30 再点 Go、勾掉 Smooth 看立即到位、拖滑块改甩动速度再点 Fling。
- **看哪里**：每个盒子下面是宿主读回的 `clientWidth` 与滚动条占掉的宽度（overlay 是 0，其余预留 8 px）；每一行最右 10 px 是琥珀色内容边界——overlay 时滚动条盖在它上面，auto 时它整段左移。
  滚动区下面是 `scrollTop`、最大滚动量与首个可见行。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版）；C / Go / Rust 入口在 `examples/{c,go,rust}/apps/scrollbar_overlay_demo/`，C++ Wrapper 与母版同源编译。
- **已知差异**：滚动条宽 8 px，不跟浏览器对齐（Chrome 经典滚动条 15～17 px）；`-kui-scrollbar-overlay` 是 KUI 私有属性。甩动期间宿主开一个 16 ms 定时器刷新读数，
  它同时让窗口持续出帧——引擎的动量滚动自己不会让窗口一直出帧（见工作日志的登记）。
