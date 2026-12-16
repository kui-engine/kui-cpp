# KUI Quick Start — 3D Extension

不开窗口，从一个目录加载 DOM 元素扩展，确认 3D 扩展提供的 `<kui-3d-view>` 已经可用，把结果写进页面并逐行打印。

- **怎么运行**：直接运行程序（不开窗口），扩展目录默认是程序所在目录（各 SDK 包把 `kui_ext_3d` 与它要的 `procedural_pbr.filamat` 放在程序旁）；命令行第一个参数可以换成别的目录（例如 `kui_quickstart_09_extension_3d assets`，那里没有扩展）。页面在可执行文件旁的 `assets/quickstart/09_extension_3d/page.html`。退出码：`<kui-3d-view>` 可用 0，没有 1，找不到页面 2。
- **看哪里**：标准输出依次是 `page loaded`、`extension directory`（默认时写 `(program directory)`，给了参数时原样写参数）、`extensions loaded`（载入了几个扩展，随目录里有几个扩展而变）、`kui-3d-view available`，可用时最后一行 `PASS`。五种语言（原生 C++、C++ Wrapper、C、Go、Rust）打印的每一行都相同，同一份用例 `tests/example_ports/cases/kui_quickstart_09_extension_3d.json` 核对五路（默认目录一次、没有扩展的目录一次）。
- **页面**：`page.html` 是写结果的地方（`#dir`、`#count`、`#view` 三行），引用共享样式 `../../_shared/kui-example.css`，明暗两套主题。要先加载扩展再加载页面：页面里出现的扩展标签在解析时就由扩展创建。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>` 与扩展管理器的公开头 `<kui/extension/extension_manager.h>`），原生 C++ SDK 与 C++ Wrapper 同源编译、写法相同。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/09_extension_3d/`，进各 SDK 包时分别在 `examples/quickstart/09_extension_3d/main.c`、`examples/09_extension_3d/main.go`、`examples/quickstart_09_extension_3d.rs`。
- **程序名**：原生 `kui_quickstart_09_extension_3d`、Wrapper `kui_cpp_quickstart_09_extension_3d`、C `kui_c_example_09_extension_3d`、Go `kui_go_09_extension_3d`、Rust `kui_rust_quickstart_09_extension_3d`。
