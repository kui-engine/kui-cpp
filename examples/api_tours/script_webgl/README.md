# KUI API — script engine & WebGL

API 巡览：脚本引擎控制这组公开 API（脚本值双向、双向调用、函数值、上限、定时器、print、文件与文档绑定），
以及页面 Lua 画、宿主驱动的 WebGL 场景，按 C ABI 冻结导出逐个调用并自检。

- **演示的 API**：四个面板——
  Host-driven WebGL scene（`set_global`、`call_function`、`register_function`：宿主改 `tint` / `scale`，调 `togglePause()`、
  `setSpeed(x)`、`getFrameCount()`，Lua 每 15 帧调宿主的 `host_report(frames, fps)`）；
  Values across the boundary（`set_global` / `get_global`、`function_create` / `call` / `retain` / `release`）；
  Errors & limits（`get_last_error`、`set_instruction_limit`、`set_memory_limit`、`get_resource_usage`）；
  Print, files & document binding（`set_print_handler`、`eval_file`、`unbind_document`、`bind_document`）。
- **怎么运行与操作**：打开后宿主与页面里的 Lua 交换每种脚本值（nil / bool / int / float / string / function）、双向调用、
  试指令数 / 内存上限、定时器、print、`eval_file` 与文档重新绑定，再看 WebGL 场景前进、暂停、继续，`#tour-result` 最后是
  `PASS n/n`。按钮：Pause / resume、Speed ×3、Next tint、Toggle scale、Frame count 操作场景；Round-trip globals、
  Lua → host kinds、Call host_double(21)、Lua counter++ 试值与调用；Loop under 10k limit、Allocate over limit、Resource usage、
  Call missing fn 试上限与错误（上限随后恢复）；Lua print()、Run Lua file、Unbind / rebind 试输出、文件与绑定。右上角主题按钮切明暗。
- **看哪里**：`#tour-result`、300×300 的 WebGL 画布及下面的读数（`host_report` 汇报、运行 / 暂停状态）、各面板读数行、
  页底 Self-check log（`#tour-log`）。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`，场景由页内 `<script type="text/lua">` 画）、
  `main.cpp`（C++ 母版，include `../../native/common/tour_runtime.h`，原生 C++ `kui_api_script_webgl` 与 C++ Wrapper
  `kui_cpp_api_script_webgl` 同源编译）；C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/script_webgl/`；
  用例 `tests/example_ports/cases/kui_api_script_webgl.json`（五路同一份，含画布取色的像素步骤）。
- **已知差异**：原生 C++ 没有 skip 的检查。唯一的语义差异是 `get_last_error.cleared`：Wrapper 读 `ScriptEngine::lastError`，
  原生引擎没有这个状态，核等价语义「成功的调用不带错误」。C++ 与 C 是 34 条；Go / Rust 的绑定观察不到「换掉的 print 处理器被释放」，
  少 `set_print_handler.release` 一条（33 条），所以用例不断言总数。原生构建没开脚本（`KUI_ENABLE_SCRIPTING=OFF`）时只显示页面、
  如实判 FAIL（`script.available`）。macOS 上 Skia 后端是 Metal、没有 GL 上下文，WebGL 不可用，页面降级显示
  「WebGL not available」（五种语言都是，T-DEBT-MACOS-WEBGL-UNAVAILABLE）。
