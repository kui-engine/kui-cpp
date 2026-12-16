# KUI API — Native GL canvas

API 巡览：宿主用自己的 OpenGL 往 `<canvas>` 里画——原生 GL 画布的 C ABI 导出（`kui_glcanvas_*`，第 21 节，共 11 个）与它在 C++ Wrapper / Go / Rust
里的门面，按冻结导出逐个调用，读回像素自检。已有的 `examples/native/webgl/` 是页面里的 WebGL（脚本驱动、浏览器语义）；本巡览是另一条路——
**宿主程序**拿到画布的 GL 帧缓冲，直接调自己的 GL 函数，没有脚本。

- **演示的 API**：一块 320×240 的画布，宿主在里面画一个旋转的三角形（GLSL 1.30 的 `attribute` / `varying` 写法，三个顶点三种颜色，4 倍多重采样）。
  Frame callback（`set_draw_callback`、`request_frame`、`set_continuous`）：KUI 在每个要出的帧调一次回调，GL 上下文已当前、画布帧缓冲已绑好、
  状态是文档化的默认值；连续模式每帧一次，`request_frame` 只出一帧；
  Begin / end（`begin`、`end`）：在回调之外立刻画一帧，`Next background` 用它清一次底色；
  Context（`get`、`get_info`、`get_proc_address`、`set_event_callback`、`is_supported`、`release`）：取上下文并要 4 倍多重采样，读 GL 版本 / 渲染器 / 最大纹理 /
  实际采样数，全部 GL 函数经 `get_proc_address` 取（不链接任何 GL 头文件或库），Resized / Lost / Restored 事件。读回像素与改位图尺寸用的是 Canvas 2D 一节
  已有的 `kui_canvas_read_pixels` / `kui_canvas_set_backing_size` / `kui_canvas_get_backing_size`。
- **怎么运行与操作**：页面加载后宿主立刻（不等第一帧）取上下文、建着色器和顶点缓冲，在 begin / end 之间画 0° 并读回画布逐点核对，之后开事件循环，
  用定时器分阶段核对：`request_frame` 恰好出一帧、连续模式每帧回调、第一次回调里的 GL 状态（帧缓冲绑定、视口、`glGetError`、回调里再 `begin` 被拒）、
  改位图尺寸（Resized 事件、新尺寸、重画后画面对得上）。每个期望值按三角形的几何（旋转、纵横比、重心坐标插值）手算，不拿同一份输出和自己比。
  `#tour-result` 最后是 `PASS n/n`，并留在连续旋转的状态。按钮：Pause / Resume（连续模式开关）、Step 15°、Reset angle（都只出一帧）、Next colours
  （换顶点颜色）、Next background (begin / end)、Toggle backing size（位图 320×240 与 160×120 互换，被拉伸进同一个 CSS 盒子）；读数 `#gl-out`
  （状态、角度、颜色、底色、位图尺寸）、`draws=`（回调计数）、`events:`（lost / restored / resized 计数）与 GL 信息。右上角主题按钮切明暗（画布内容不随主题变）。
- **看哪里**：页头同一行的 `#tour-result` 与 GL 状态、左边的画布与读数、右边的按钮与 GL 信息、页底 Self-check log（`#tour-log`）。全部排在 1100×780 窗口的第一屏。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include
  `../../native/common/tour_runtime.h`，原生 C++ `kui_api_canvas_gl` 与 C++ Wrapper `kui_cpp_api_canvas_gl` 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/canvas_gl/`；用例 `tests/example_ports/cases/kui_api_canvas_gl.json`
  （五路同一份，按钮点击加像素步骤：期望色由三角形的几何手算）。
- **已知差异**：
  - **Windows（WGL）与 Linux（X11 / GLX）+ 真 GPU 渲染器有原生 GL 画布**（macOS 暂不实现；CPU 光栅渲染器、`KUI_FORCE_CPU=1` 与软件 GL——GDI Generic、
    Mesa llvmpipe 等——也没有）：这些环境里 `is_supported` 为 0、取上下文得 `KUI_ERR_NOT_SUPPORTED` 且画布不被锁定。页面写「not supported」，12 条 GL 检查记 skip
    （不计入 n），只核对「不支持」的契约本身（`glcanvas.support`、`glcanvas.unsupported_not_locked`），仍以 `PASS n/n` 收尾。
    诊断开关 `KUI_GL_CANVAS_ALLOW_SOFTWARE_GL=1`（只用于测试 / 诊断，见 `options.md`）放行软件 GL：Linux CI / 虚拟机的 Xvfb 只有 Mesa llvmpipe，用例因此带着它
    启动，Linux 组与 Windows 组一样核对真实画面；macOS 组核对「不支持」。五种语言期望相同。
  - `glcanvas.proc_address` 里「不存在的函数名」：Windows 上必须取不到；Linux（GLX）的 `glXGetProcAddress` 对任何名字都可能给出非空的分派入口
    （glvnd / Mesa 就是这样，`kui_c.h` 第 21 节写明），取到与取不到都算对。
  - 原生 C++ skip 1 条：`glcanvas.not_a_canvas`（对非画布元素取上下文应得 `KUI_ERR_INVALID_ARG`）是 C ABI 的约定，原生 C++ 的 `createNativeGL()` 只在
    `HTMLCanvasElement` 上有，所以只在 Wrapper / C / Go / Rust 核，PASS 总数因此不同（原生 12/12，其余 13/13）。
  - 读回像素的排布：C / Go / Rust 直接取 `kui_canvas_read_pixels` 的 RGBA8 非预乘、顶行在前；原生 C++ 与 Wrapper 的 `NativeGLCanvas::readPixels` 是 RGBA8 预乘、底行在前
    （GL 的排布），宿主翻一下行。画布不透明，预乘与非预乘一致。
  - Wrapper 的回调里 `beginFrame` 被拒返回 false，不抛异常；回调里抛出的异常在 C 边界被吞掉；Go 与 Rust 经 cgo / `extern "system" fn` 调 GL 函数地址，Go 用 cgo 里的小 C 包装函数
    （cgo 不能直接调函数指针），Rust 把地址 `transmute` 成带签名的函数指针。
  - 着色器要的是 GL 2.1 + FBO 之上的任何驱动：KUI 给的是兼容上下文，所以 `#version 130` 与 `attribute` / `varying` / `gl_FragColor` 的写法可用；核心模式的 `in` / `out` 写法不在这个契约里。
