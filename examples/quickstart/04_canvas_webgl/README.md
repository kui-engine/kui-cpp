# KUI Quick Start — Canvas & WebGL

开一扇窗口加载页面，Lua 脚本引擎绑到窗口的文档，由 Lua 从两块 `<canvas>` 取 2d 与 webgl 上下文各画一笔；宿主可以随时再调用脚本里定义的函数重画。

- **怎么运行**：直接运行打开窗口，关窗口退出；命令行给一个秒数（例如 `kui_quickstart_04_canvas_webgl 1`）就在这么多秒后自己退出。页面在可执行文件旁的 `assets/quickstart/04_canvas_webgl/page.html`，找不到时退出码 2；两个上下文有一个没取到退出码 1。
- **为什么开窗**：画布要渲染后端（WebGL 上下文建在窗口的 GL 设备上）。单独创建、不属于任何窗口的文档没有渲染后端，`getContext('webgl')` 在那里返回 nil，所以这个快速示例开窗。
- **怎么操作**：「Change colors」让宿主再调一次脚本里的 `paint(fill, r, g, b)`，在两组颜色之间切换；右上角按钮切明暗主题（画布内容是程序画的，不随主题变）。
- **看哪里**：左边 2d 画布里是一个填充矩形，右边 webgl 画布整块是清屏色；两个标题后面的 `yes` 是脚本写进页面的「上下文已取到」。WebGL 的一帧画在 `gl:beginFrame()` / `gl:endFrame()` 之间，`endFrame` 把这一帧交给画布显示。标准输出：`Canvas 2D context: yes`、`WebGL context: yes`、给了秒数时 `auto quit after N s`、退出前 `event loop returned 0`。
- **测试开关**：设了环境变量 `KUI_EXAMPLE_DEVTOOLS_PORT=<端口>` 就在这个端口起 DevTools（`scripts/verify_example_ports.py` 用它点按钮、读回 DOM 与像素），平时不设、什么也不做。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>` 与 `<kui/script/script_engine.h>`），原生 C++ SDK 与 C++ Wrapper 同源编译、写法完全相同。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/04_canvas_webgl/`，进各 SDK 包时分别在 `examples/quickstart/04_canvas_webgl/main.c`、`examples/04_canvas_webgl/main.go`、`examples/quickstart_04_canvas_webgl.rs`；同一份用例 `tests/example_ports/cases/kui_quickstart_04_canvas_webgl.json` 核对五路（含像素断言）。
- **程序名**：原生 `kui_quickstart_04_canvas_webgl`、Wrapper `kui_cpp_quickstart_04_canvas_webgl`、C `kui_c_example_04_canvas_webgl`、Go `kui_go_04_canvas_webgl`、Rust `kui_rust_quickstart_04_canvas_webgl`。替代旧的 C `canvas_webgl_demo.c`、Go / Rust `lua_canvas_webgl`（Go / Rust 旧版只画了 2d、没碰 WebGL）。
