# KUI Quick Start — DOM Basics

不开窗口，把页面加载进文档，查元素、读写文本 / 属性 / 内联样式、监听与派发事件，逐行打印看到的结果。

- **怎么运行**：直接运行程序（不需要参数、不开窗口），它在可执行文件旁的 `assets/quickstart/01_dom_basics/page.html` 找页面，跑完退出：成功 0，某个调用失败 1，找不到页面 2。
- **看哪里**：标准输出逐行列出每一步读到的值（`#title text`、`#title class`、改完之后的文本与属性、内联样式、监听器被调了几次），最后一行 `PASS`。五种语言（原生 C++、C++ Wrapper、C、Go、Rust）打印的每一行都相同，同一份用例 `tests/example_ports/cases/kui_quickstart_01_dom_basics.json` 核对五路。
- **页面**：`page.html` 只是被读写的对象（标题 `#title`、一段文字 `#message`、按钮 `#action`），引用共享样式 `../../_shared/kui-example.css`，明暗两套主题。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>`），原生 C++ SDK 与 C++ Wrapper 同源编译；两边有两处写法不同，在文件里用 `KUI_CPP_WRAPPER` 分开：读回行内样式（Wrapper 的 `getPropertyValue` 给字符串，原生给 `CSSValue`、`serialize()` 成文本）；派发一个合成事件（Wrapper `Element::dispatchEvent`，原生走文档的 `EventDispatcher::dispatchSyntheticEvent`）。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/01_dom_basics/`，进各 SDK 包时分别在 `examples/quickstart/01_dom_basics/main.c`、`examples/01_dom_basics/main.go`、`examples/quickstart_01_dom_basics.rs`。
- **程序名**：原生 `kui_quickstart_01_dom_basics`、Wrapper `kui_cpp_quickstart_01_dom_basics`、C `kui_c_example_01_dom_basics`、Go `kui_go_01_dom_basics`、Rust `kui_rust_quickstart_01_dom_basics`。
