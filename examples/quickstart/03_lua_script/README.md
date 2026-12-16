# KUI Quick Start — Lua Script

不开窗口，把页面加载进文档，建一个 Lua 脚本引擎绑到这个文档，让脚本改页面里的元素，再由宿主把结果读回来。

- **怎么运行**：直接运行程序（不需要参数、不开窗口），它在可执行文件旁的 `assets/quickstart/03_lua_script/page.html` 找页面，跑完退出：成功 0，某个调用失败或结果不对 1，找不到页面 2。
- **看哪里**：标准输出逐行列出 `page loaded`、脚本的返回值（`Lua returned: Lua result: 42`）、宿主从 DOM 读回的 `#output now: Lua result: 42`，最后一行 `PASS`。五种语言（原生 C++、C++ Wrapper、C、Go、Rust）打印的每一行都相同，同一份用例 `tests/example_ports/cases/kui_quickstart_03_lua_script.json` 核对五路。
- **页面**：`page.html` 里 `#script` 显示宿主执行的那段 Lua，`#output` 是脚本写进去的结果；引用共享样式 `../../_shared/kui-example.css`，明暗两套主题。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>` 与 `<kui/script/script_engine.h>`），原生 C++ SDK 与 C++ Wrapper 同源编译、写法完全相同；没有编进 Lua 的构建里 `ScriptEngine::create()` 返回空，程序退出 1。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/03_lua_script/`，进各 SDK 包时分别在 `examples/quickstart/03_lua_script/main.c`、`examples/03_lua_script/main.go`、`examples/quickstart_03_lua_script.rs`。
- **程序名**：原生 `kui_quickstart_03_lua_script`、Wrapper `kui_cpp_quickstart_03_lua_script`、C `kui_c_example_03_lua_script`、Go `kui_go_03_lua_script`、Rust `kui_rust_quickstart_03_lua_script`。替代旧的 C `lua_dom_demo.c`（Go / Rust 原来没有）。
