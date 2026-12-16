# KUI Quick Start — Custom Element

不开窗口，宿主先注册自定义元素 `<x-counter>`，再把页面加载进文档，观察元素接入文档（connected）与被观察属性的变化（attributeChanged）。

- **怎么运行**：直接运行程序（不需要参数、不开窗口），它在可执行文件旁的 `assets/quickstart/05_custom_element/page.html` 找页面，跑完退出：成功 0，某个调用失败或回调次数不对 1，找不到页面 2。
- **看哪里**：标准输出依次是 `page loaded`、回调日志（`connected`、`attributeChanged value = 42`）、`connected=1 attribute_changed=1`，最后一行 `PASS`。宿主还改了一个不在观察名单里的属性 `title`，它不触发回调。五种语言（原生 C++、C++ Wrapper、C、Go、Rust）打印的每一行都相同，同一份用例 `tests/example_ports/cases/kui_quickstart_05_custom_element.json` 核对五路。
- **页面**：`page.html` 里有一个 `<x-counter id="counter">` 和一个日志区 `#log`；程序跑完时元素文字是 `value = 42`，日志区是两条回调。引用共享样式 `../../_shared/kui-example.css`，明暗两套主题。
- **要点**：注册必须在加载页面之前（解析到标签时才按定义创建元素）。回调里只记下发生了什么，改 DOM 放在回调之外。原生 C++ 的 `CustomElementDefinition` 必须带 `factory`（没有时 `CustomElementRegistry::define` 返回 false）；C ABI、Wrapper、Go、Rust 自己装一个默认的。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>` 与 `<kui/component/custom_element.h>`），原生 C++ SDK 与 C++ Wrapper 同源编译、写法相同。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/05_custom_element/`，进各 SDK 包时分别在 `examples/quickstart/05_custom_element/main.c`、`examples/05_custom_element/main.go`、`examples/quickstart_05_custom_element.rs`。
- **程序名**：原生 `kui_quickstart_05_custom_element`、Wrapper `kui_cpp_quickstart_05_custom_element`、C `kui_c_example_05_custom_element`、Go `kui_go_05_custom_element`、Rust `kui_rust_quickstart_05_custom_element`。替代旧的 C `custom_element_demo.c`（Go / Rust 原来没有）。
