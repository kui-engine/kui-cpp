# KUI Quick Start — Window

开一扇窗口加载页面，点按钮改 DOM，用定时器驱动界面，切明暗主题，进事件循环；可选在给定秒数后自己退出。

- **怎么运行**：直接运行打开窗口，关窗口退出；命令行给一个秒数（例如 `kui_quickstart_02_window 1`）就在这么多秒后自己退出（无人值守、CI 用）。页面在可执行文件旁的 `assets/quickstart/02_window/page.html`，找不到时退出码 2。
- **怎么操作**：「Click me」计数加一，状态行写点了几次；「Start timer」每 250 毫秒走一格、走满 3 格自己停（再点从 0 重来）；右上角按钮切明暗主题。
- **看哪里**：大号数字是计数，`Timer ticks` 一行是定时器走到第几格。标准输出：`window opened: 800x600`、给了秒数时 `auto quit after N s`、退出前 `event loop returned 0`。
- **测试开关**：设了环境变量 `KUI_EXAMPLE_DEVTOOLS_PORT=<端口>` 就在这个端口起 DevTools（`scripts/verify_example_ports.py` 用它点按钮、读回 DOM），平时不设、什么也不做。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>`），原生 C++ SDK 与 C++ Wrapper 同源编译、写法完全相同。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/02_window/`，进各 SDK 包时分别在 `examples/quickstart/02_window/main.c`、`examples/02_window/main.go`、`examples/quickstart_02_window.rs`；同一份用例 `tests/example_ports/cases/kui_quickstart_02_window.json` 核对五路。
- **程序名**：原生 `kui_quickstart_02_window`、Wrapper `kui_cpp_quickstart_02_window`、C `kui_c_example_02_window`、Go `kui_go_02_window`、Rust `kui_rust_quickstart_02_window`。C++ Wrapper 包的解包验收与示例包冒烟运行的就是 `kui_cpp_quickstart_02_window 1`（原来的 `kui_cpp_demo` 已退役）。
