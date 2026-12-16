# KUI Quick Start — DevTools

开一扇窗口加载页面，启动内建的 DevTools 服务，把端口与调试地址打印出来、写进页面，然后进事件循环；可选在给定秒数后自己退出。

- **怎么运行**：直接运行打开窗口，关窗口退出；命令行给一个秒数（例如 `kui_quickstart_11_devtools 1`）就在这么多秒后自己退出（无人值守、CI 用）。页面在可执行文件旁的 `assets/quickstart/11_devtools/page.html`，找不到时退出码 2；DevTools 服务起不来时退出码 1。
- **DevTools 端口**：设了环境变量 `KUI_EXAMPLE_DEVTOOLS_PORT=<端口>` 就用它（`scripts/verify_example_ports.py` 经这个端口连进来点按钮、读回 DOM），没设就传 0，由引擎从 9229 起找第一个空闲端口。调试地址形如 `http://localhost:<端口>?token=<访问令牌>`，在浏览器里打开就能调试这个窗口（也可以用 KUI DevTools MCP 连）。
- **怎么操作**：「Ping」计数加一（给连进来的工具点，证明页面活着、事件循环在跑）；右上角按钮切明暗主题。
- **看哪里**：页面上的状态标签（`Running on port <端口>`）与地址一行。标准输出：`window opened: 800x600`、`devtools started on port <端口>`、`devtools url: <地址>`、给了秒数时 `auto quit after N s`、退出前 `event loop returned 0`。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>`），原生 C++ SDK 与 C++ Wrapper 同源编译、写法完全相同。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/11_devtools/`，进各 SDK 包时分别在 `examples/quickstart/11_devtools/main.c`、`examples/11_devtools/main.go`、`examples/quickstart_11_devtools.rs`；同一份用例 `tests/example_ports/cases/kui_quickstart_11_devtools.json` 核对五路。C 版注意：`kui_window_start_devtools` 的最后一个参数 `out_started` 必须给（不能传 `NULL`）。
- **程序名**：原生 `kui_quickstart_11_devtools`、Wrapper `kui_cpp_quickstart_11_devtools`、C `kui_c_example_11_devtools`、Go `kui_go_11_devtools`、Rust `kui_rust_quickstart_11_devtools`。
