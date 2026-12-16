# KUI API — custom paint

API 巡览：宿主往自定义元素里画——`define_custom_element_ex` 注册带 paint 回调的元素与 `kui_paint_*` 绘制调用，
按 C ABI 冻结导出逐个调用并自检。

- **演示的 API**：六个画布面板（每个是 300×120 白底的自定义元素），说明集中在页面下方「What each pane draws」——
  Shapes（`fill_rect`、`fill_rounded_rect`、`stroke_rect`、`stroke_rounded_rect`、`get_info`）；
  Text & decoration lines（`draw_text`、`draw_decoration_line`、`invalidate_rect`）；Pixels & images（`draw_pixels`、`draw_image`）；
  Clipping（`clip_rect`、`clip_rounded_rect`、`save`、`restore`）；Transforms（`save`、`translate`、`rotate`、`scale`、`restore`）；
  Opacity（`set_opacity`，嵌套 save / restore）。
- **怎么运行与操作**：页面加载前宿主定义 6 个自定义元素；帧跑过之后核对回调跑了、拿到的尺寸等于元素尺寸、每个调用都成功，
  再请求整元素重画与只重画一块并核对回调又来了，`#tour-result` 最后是 `PASS n/n`。按钮改参数后重画：Next fill colour、
  Next line style、Toggle line colour、Rotate pixels、Toggle clipping、Toggle rotation、Next opacity；页头的 Paint counts
  读出 6 个面板的回调次数、Shapes 内容盒尺寸与设备像素比。右上角主题按钮切明暗（画布颜色不随主题变）。
- **看哪里**：页头同一行的 `#tour-result` 与 Paint counts 读数、六块画布、页底 Self-check log（`#tour-log`）。
  引擎只给进入视口的元素调 paint 回调，所以六块画布连同按钮都排在 1100×780 窗口的第一屏。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include
  `../../native/common/tour_runtime.h`，原生 C++ `kui_api_paint` 与 C++ Wrapper `kui_cpp_api_paint` 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/paint/`；用例 `tests/example_ports/cases/kui_api_paint.json`
  （五路同一份，35 个像素步骤按元素内固定比例取色）。
- **已知差异**：
  - 原生 C++ skip 1 条：`paint_restore.unbalanced`——「没有 save 的 restore 应得 `KUI_ERR_INVALID_ARG`」是 C ABI 按回调计 save 的约定，
    原生没有按回调的 save 计数（原生的 DisplayList 就是页面的列表，多一次 restore 会弹掉画家自己的状态），只在 Wrapper / C / Go / Rust 核，
    所以原生的 PASS 总数比其它四路少 1（6/6 对 7/7）。
  - 重画请求经 `tour_runtime.h` 的 `requestRepaint` / `invalidateRect` 抹平（Wrapper 是 Element 的方法，原生走 markNeedsPaint / 渲染器）；
    绘制调用失败时 Wrapper 抛 `kui::Error`（每个调用单独包一层、只记账不中断），原生调用不会失败；同名元素第二次定义两边都返回 false。
  - 自定义 paint 里的 `set_opacity` 在后端多压一层、restore 只按 save 配对，回调结束后多出的层没被弹掉，之后画的内容带着该元素的
    平移 / 裁剪（T-BUG-CUSTOM-PAINT-SET-OPACITY-LEAKS-LAYER）。页面用 `paint-alpha { position: relative; z-index: 1 }` 让透明度面板
    自成层叠上下文、最后画来绕开，修好后删掉这条。
  - 调试时经 DevTools `Page.scrollTo` 滚过文档末尾后截图下半截白、上半截是旧帧，尚未深查（T-BUG-DEVTOOLS-SCROLLTO-OVERSCROLL-STALE-FRAME）。
