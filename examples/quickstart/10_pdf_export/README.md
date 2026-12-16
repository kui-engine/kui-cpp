# KUI Quick Start — PDF Export

开一扇窗口加载页面，把这张页面导出成 PDF（写到系统临时目录），结果写进页面，进事件循环；可选在给定秒数后自己退出。

- **怎么运行**：直接运行打开窗口，一启动就导出一次，关窗口退出；命令行给一个秒数（例如 `kui_quickstart_10_pdf_export 1`）就在这么多秒后自己退出（无人值守、CI 用）。页面在可执行文件旁的 `assets/quickstart/10_pdf_export/page.html`，找不到时退出码 2；第一次导出失败退出码 1。
- **导出到哪**：系统临时目录下的 `kui-quickstart-pdf-export.pdf`（A4、带大纲；每次导出覆盖同一个文件，不往程序目录写东西）。完整路径与文件大小显示在页面右边的卡片里。
- **PDF 里有什么**：页面的 `@media print` 规则决定——页头、按钮与结果卡在导出时隐藏，只留左边的报告。
- **为什么开窗**：导出要用文档的渲染后端（排版的字体度量与 PDF 输出）。原生 C++ 里只有窗口的文档有，单独 `Document::create()` 的文档导不出（`printToPDF` 返回 `false`）；C ABI（以及 C++ Wrapper、Go、Rust）对单独的文档会临时挂一个无窗口后端，也能导出。五种语言统一开窗，行为一致。
- **怎么操作**：「Export again」再导出一次，状态行写导出了几次；右上角按钮切明暗主题。
- **看哪里**：页面右边的状态、文件与大小。标准输出：`window opened: 800x600`、`pdf written: kui-quickstart-pdf-export.pdf in the temporary directory`、给了秒数时 `auto quit after N s`、退出前 `event loop returned 0`。
- **测试开关**：设了环境变量 `KUI_EXAMPLE_DEVTOOLS_PORT=<端口>` 就在这个端口起 DevTools（`scripts/verify_example_ports.py` 用它点按钮、读回 DOM），平时不设、什么也不做。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>`），原生 C++ SDK 与 C++ Wrapper 同源编译、写法相同（写不出来时原生返回 `false`、Wrapper 抛异常，母版两种都当作没写出）。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/10_pdf_export/`，进各 SDK 包时分别在 `examples/quickstart/10_pdf_export/main.c`、`examples/10_pdf_export/main.go`、`examples/quickstart_10_pdf_export.rs`；同一份用例 `tests/example_ports/cases/kui_quickstart_10_pdf_export.json` 核对五路。
- **程序名**：原生 `kui_quickstart_10_pdf_export`、Wrapper `kui_cpp_quickstart_10_pdf_export`、C `kui_c_example_10_pdf_export`、Go `kui_go_10_pdf_export`、Rust `kui_rust_quickstart_10_pdf_export`。
