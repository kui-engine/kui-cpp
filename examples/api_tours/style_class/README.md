# KUI API — style & class

API 巡览：类、行内样式、计算样式、文档样式表与样式配置、动画状态这组公开 API，按 C ABI 冻结导出逐个调用并自检。

- **演示的 API**：五个面板——
  Class list（`class_list_add` / `remove` / `toggle` / `contains`、`get_class_name` / `set_class_name`、`get_id`）；
  Inline style（`set/get_style_property`、`style_property_is_important`、`get_style_property_count / name`、`get/set_style_text`、
  `remove_style_property`）；Computed style（`get_computed_style_value`）；Stylesheets & profile（`add_stylesheet`、
  `clear_stylesheets`、`get_style_profile`）；Animation state（`get_animation_state`、`get_animation_counts`）。
  面板上的 API 名是 C ABI 的写法，C++ / Go / Rust 用各自的拼法调同一组调用。
- **怎么运行与操作**：打开后宿主把每个调用跑一遍、按文档核对；动画状态要等帧跑起来才看得到，那几条在 400 ms 的定时器里核对，
  之后 `#tour-result` 变成 `PASS 30/30`（五路检查相同）。面板按钮手动重复这些调用：
  Toggle accent / Add big / Remove big / Reset className 改卡片的类；Set color + !important bg、Replace style text、
  Remove background、List properties 改读行内样式；Read computed、Toggle wide 读计算值；Add host sheet 加一张宿主样式表
  （探针变绿），Clear sheets + restore page 清掉全部作者样式表后按 `<head>` 顺序把页面自己的两张表（`<link>` 引入的共享样式、
  `<style>`）加回去，页面与主题色恢复原样，Style profile 读样式配置；Toggle animation、Toggle bar width、Read state 看动画与过渡。
  右上角主题按钮切明暗。
- **看哪里**：页头下的 `#tour-result`（判定）、各面板的读数行、页底 Self-check log（`#tour-log`，一条检查一行）。
  演示块用固定的浅色样张，宿主读回的颜色与主题无关。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include
  `../../native/common/tour_runtime.h`，原生 C++ `kui_api_style_class` 与 C++ Wrapper `kui_cpp_api_style_class` 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/style_class/`；用例 `tests/example_ports/cases/kui_api_style_class.json`
  （五路同一份）。
- **已知差异**：原生 C++ 没有 skip 的检查，两边检查完全相同；行内样式的读法（`inlineStyleValue`）与清空作者样式表
  （`clearStylesheets`）的差异由 `tour_runtime.h` 抹平。正在运行的 CSS 动画随样式表清掉而取消、恢复后重新开始
  （以前在这一步 0xC0000005，用例保留这一步作回归）。
