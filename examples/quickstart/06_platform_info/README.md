# KUI Quick Start — Platform Info

不开窗口，向平台层查询操作系统名与版本、显示器数量、主显示器的尺寸与缩放，写进页面并逐行打印。

- **怎么运行**：直接运行程序（不需要参数、不开窗口），它在可执行文件旁的 `assets/quickstart/06_platform_info/page.html` 找页面，跑完退出：成功 0，某个调用失败（或一台显示器都没有）1，找不到页面 2。
- **看哪里**：标准输出依次是 `page loaded`、`OS: <名称> <版本>`、`Monitors: <数量>`、`Primary monitor: <宽> x <高>, scale <缩放>`，最后一行 `PASS`。数值随机器而变：尺寸是主显示器在虚拟屏幕坐标里的大小（逻辑像素），缩放是它的 DPI 缩放比例。五种语言（原生 C++、C++ Wrapper、C、Go、Rust）打印的格式相同，同一份用例 `tests/example_ports/cases/kui_quickstart_06_platform_info.json` 核对五路（只核对格式与「至少一台显示器」，不写死某台机器的数值）。
- **页面**：`page.html` 是四个数值格子（`#os`、`#monitors`、`#primary`、`#scale`），程序写入之前显示 `?`；引用共享样式 `../../_shared/kui-example.css`，明暗两套主题。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>` 的 `kui::Platform`），原生 C++ SDK 与 C++ Wrapper 同源编译、写法相同；显示器信息来自平台层，所以先 `Platform::init()`。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/06_platform_info/`，进各 SDK 包时分别在 `examples/quickstart/06_platform_info/main.c`、`examples/06_platform_info/main.go`、`examples/quickstart_06_platform_info.rs`。
- **程序名**：原生 `kui_quickstart_06_platform_info`、Wrapper `kui_cpp_quickstart_06_platform_info`、C `kui_c_example_06_platform_info`、Go `kui_go_06_platform_info`、Rust `kui_rust_quickstart_06_platform_info`。替代旧的 C `platform_services_demo.c`、Go / Rust `platform_services`（Rust 旧版只有 OS 名与版本）。
