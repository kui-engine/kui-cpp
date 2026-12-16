# KUI API — Canvas 2D

API 巡览：宿主往 `<canvas>` 里画——Canvas 2D 的 C ABI 导出（`kui_canvas2d_*`、`kui_canvas_*`：首期 74 个、二期 19 个）与它在 C++ Wrapper / Go / Rust
里的门面，按冻结导出逐个调用，读回像素自检。已有的 `examples/native/canvas2d/01～05` 是原生 C++ 的单点示例，本巡览是它们之外的「整套调用」。

- **演示的 API**：九个画布面板（每个 200×100 白底），说明集中在页面下方「What each pane draws」——
  Shapes & lines（`fill_rect`、`clear_rect`、`stroke_rect`、`round_rect`、`arc`、`fill`、`stroke`、线型：虚线 / 端点 / 连接）；
  Gradients（线性 / 径向 / 圆锥渐变、`add_color_stop`、`set_fill_gradient`、`set_stroke_gradient`，渐变对象放掉后上下文仍持有一份引用）；
  Text（`set_font`、`fill_text`、`stroke_text`、`measure_text`、对齐与基线、最大宽度压缩）；
  Images & pixels（`image_create_rgba`、`image_load_file`、`draw_image`、`get_image_data`、`put_image_data`）；
  Path batch vs call by call（路径对象 `kui_canvas_path_*` 整批交给引擎、SVG 路径数据，对照逐个 `move_to … close_path`，两半逐字节相同）；
  State & compositing（`save` / `restore`、`translate` / `rotate` / `scale` / `transform` / `set_transform`、合成操作、`global_alpha`、阴影、裁剪）；
  Timer animation（定时器每 33 ms 清掉重画一帧）；Backing size（`kui_canvas_set_backing_size` / `get_backing_size` / `read_pixels`）；
  Patterns, filters & more（二期：离屏画布 `offscreen_create` / `offscreen_to_image` 画 8×8 图块，`pattern_create` 做填充与粗线描边的图案
  （`set_fill_pattern` / `set_stroke_pattern`）；同色两个方块、右边那个经 `set_filter_css`；`draw_element` 把这块画布自己的左上角放大两倍画回来；
  `image_create_encoded` 解码内存里的 BMP；`path_clone` + `path_add_path` 把一个三角形复制后平移追加）。自检另外用
  `is_point_in_path` / `is_point_in_stroke`（当前路径与路径对象两种）、`image_from_element`、`get_state` / `get_state_string` / `get_line_dash`。
- **怎么运行与操作**：页面加载后宿主立刻（不必等第一帧）取 9 个上下文、画、读回像素逐项核对：每个期望值按绘制调用的
  几何与颜色手算，不拿同一份输出和自己比；另外核对错误路径（不是画布元素、NaN / 越界值、写坏的颜色 / 字体 / SVG 数据、解不出来的编码字节、
  不是图源的元素）、文本测量与实际墨迹的位置、批量与逐个路径逐字节一致、`reset` 清位图并重置状态、改位图尺寸清空并重置、离屏画布取快照不清空、
  命中测试的两种填充规则、状态读回、定时器真的在重画。`#tour-result` 最后是 `PASS n/n`。按钮改参数后重画：Next fill colour、Swap linear stops、
  Next alignment、Rotate pixels、Toggle fill rule、Next blend mode、Pause / Resume、Toggle backing size、Next repetition（图案平铺方式）、
  Next filter（右边方块的滤镜，读数里的滤镜串是从上下文读回的）；页头的 Canvas info 读出画布个数、位图尺寸与动画帧数。右上角主题按钮切明暗（画布内容不随主题变）。
- **看哪里**：页头同一行的 `#tour-result` 与 Canvas info 读数、九块画布、页底 Self-check log（`#tour-log`）。前八块画布连同按钮排在 1100×780 窗口的第一屏，
  第九块（Patterns, filters & more）在第三行，往下滚一点就能看到。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include
  `../../native/common/tour_runtime.h`，原生 C++ `kui_api_canvas2d` 与 C++ Wrapper `kui_cpp_api_canvas2d` 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/canvas2d/`；用例 `tests/example_ports/cases/kui_api_canvas2d.json`
  （五路同一份，按钮点击加像素步骤：期望色由页面里画图调用的几何手算）。
- **已知差异**：
  - 原生 C++ skip 3 条，Wrapper skip 1 条：`canvas2d.not_a_canvas`（对非画布元素取上下文应得 `KUI_ERR_INVALID_ARG`）与 `canvas2d.invalid_args`
    （NaN / 越界值被拒）是 C ABI 的约定，原生 C++ 的 `context2D()` 只在 `HTMLCanvasElement` 上有、按 HTML 规范静默忽略这些值，所以只在 Wrapper / C / Go / Rust 核；
    `canvas2d.append_path`（把一批 verb 追加进当前路径）原生 C++ 与 Wrapper 都没有这个调用（它们直接 `fill(CanvasPath2D)`），所以也是 C / Go / Rust 才核。
    各路的 PASS 总数因此不同。
  - 二期的错误路径：C / Go / Rust 核对具体错误码（乱码字节是 `KUI_ERR_PARSE`、`<div>` 当图源是 `KUI_ERR_INVALID_ARG`），C++（原生与 Wrapper）的
    `CanvasImageBitmap::fromEncoded` / `fromElement` 这时返回空指针，核对的是「没有图」。
  - 取上下文与第一次绘制发生在页面加载完成后、事件循环开始之前（不等第一帧）：画布一加载就有位图和上下文，`kui_canvas2d_get` 此时已可用，画出的内容随第一帧上屏。
  - Wrapper 的 `Element::context2D()` 对非画布元素抛 `kui::Error`；`CanvasPath2D` 在本地攒 verb、用到时一次交给引擎；状态 getter（`lineWidth()`、`font()`、
    `filter()` ……）经 C ABI 的状态读回取值；Go / Rust 同样在本地攒路径 verb（逐点调用 cgo / FFI 不划算）。
  - 命中测试一律带显式填充规则（`isPointInPath(x, y, rule)`）：原生 C++ 不带规则的两参数版按当前路径上一次 fill / clip 的规则判断，C ABI 没有这个形态。
  - 文字面板的像素核对只看橙色横条的位置与某个字形笔画「不是白色」，字形抗锯齿的像素值不断言；自检里的文字位置与宽度核对（measure_text 对实际墨迹）留了 2.5～4 px 的容差。
