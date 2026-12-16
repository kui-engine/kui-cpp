# KUI Quick Start — HTTP Client

不开窗口，建一个 HTTP 客户端、设 User-Agent；命令行给了 URL 才同步 GET 一次，把状态码、类型与正文第一行写进页面并逐行打印。**默认不联网**。

- **怎么运行**：不带参数直接运行只建客户端、打印 `HTTP client ready. Pass a URL to fetch it.` 后退出 0（离线机器、示例包全量启动门都不会因此失败）；带一个 URL（例如 `kui_quickstart_07_http_client http://127.0.0.1:8000/`）就同步 GET 一次，最多等 10 秒。退出码：没给 URL 或拿到了回应（任何状态码，404 也算）0，传输失败（连不上、超时）1，找不到页面 2。页面在可执行文件旁的 `assets/quickstart/07_http_client/page.html`。
- **看哪里**：标准输出依次是 `page loaded`、`HTTP status: <状态码>`、`Content-Type: …`、`Body bytes: <字节数>`、`Body starts with: <正文第一行，最多 60 字节>`，最后一行 `PASS`；传输失败时是 `HTTP request failed: <原因>`。五种语言（原生 C++、C++ Wrapper、C、Go、Rust）打印的每一行都相同，同一份用例 `tests/example_ports/cases/kui_quickstart_07_http_client.json` 用本机 HTTP 夹具（只绑 127.0.0.1）核对五路，不依赖外网。
- **页面**：`page.html` 是一张四行的表（URL、状态、类型、正文开头），程序写入之前是占位文字；引用共享样式 `../../_shared/kui-example.css`，明暗两套主题。
- **要点**：传输失败不是异常 / 错误码，而是回应里的 `error` 文字（状态码 0）；拿到回应时 `error` 为空，不论状态码是多少。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>` 与 `<kui/net/http_client.h>`），原生 C++ SDK 与 C++ Wrapper 同源编译、写法相同。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/07_http_client/`，进各 SDK 包时分别在 `examples/quickstart/07_http_client/main.c`、`examples/07_http_client/main.go`、`examples/quickstart_07_http_client.rs`。
- **程序名**：原生 `kui_quickstart_07_http_client`、Wrapper `kui_cpp_quickstart_07_http_client`、C `kui_c_example_07_http_client`、Go `kui_go_07_http_client`、Rust `kui_rust_quickstart_07_http_client`。替代旧的 C `http_client_demo.c`、Go / Rust `http_client`（Go / Rust 旧版默认请求 example.com，会联网）。
