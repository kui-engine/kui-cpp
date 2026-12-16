# KUI API — Platform services

API 巡览：平台服务——单调时钟、定时器、空闲回调与跨线程投递、手动泵事件循环、剪贴板、显示器、系统对话框与外壳，
另带加载文件与诊断（控制台、崩溃栈、崩溃上报、输入法）几条只进自检的调用；启动时逐个调用并自检，页面顶部 `#tour-result` 显示 PASS n/n。

- **演示的 API**（页面五个面板，API 名按 C ABI 写，C++ / Go / Rust 是同一组调用的各自拼法）：
  - Clock and timers：`platform_now` · `set_timeout` · `set_interval` · `clear_timer` · `request_idle` · `post_to_main_thread`；
  - Pumping the event loop：`platform_poll_events` · `wait_events`；
  - Clipboard：`platform_has_clipboard_text` · `get_clipboard_text` · `set_clipboard_text`；
  - Monitors：`platform_get_monitor_count` · `get_monitor` · `get_primary_monitor` · `get_monitor_from_point` · `get_monitor_from_window`；
  - Dialogs, shell, F12：`platform_message_box` · 打开 / 多选 / 保存文件对话框 · `select_folder_dialog` · `open_url` · `set_f12_devtools_enabled`。
  - 没有面板、只进自检日志的两组：`doc.load_file`（从临时文件加载页面，只在 C++ 做）与 `diag.*`（控制台配置、崩溃栈安装卸载、崩溃上报安装卸载、`disable_ime`）。
- **怎么运行与操作**：窗口 1100×780。打开后宿主把每个调用跑一遍、按文档核对（剪贴板往返后放回原文本），定时器在 700 ms 后收尾，
  `#tour-result` 变成「PASS n/n」。面板按钮手动重复这些调用：Timeout 100 ms、Interval ×3、Set + clear、Idle callback、Post task；
  Post + poll、Wait 50 ms；Has text?、Round trip；List monitors、This window's monitor；Enable F12 / Disable F12（开着时按 F12 启动 DevTools 并在浏览器里打开）。
  虚线框按钮（Message box、Open file…、Open several…、Save file…、Select folder…、Open URL）会弹模态对话框或打开系统浏览器，自检和用例都不按，要人工确认。
  右上角按钮切明暗主题。
- **看哪里**：`#tour-result` 是判定；各面板下方的读数框（`#time-out`、`#loop-out`、`#clip-out`、`#mon-out`、`#shell-out`）是按钮结果；
  最下面的 Self-check log（`#tour-log`）每条检查一行。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include `../../native/common/tour_runtime.h`，原生 C++ 与 C++ Wrapper 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/platform/`；用例 `tests/example_ports/cases/kui_api_platform.json`（五路同一份）。
- **已知差异**：
  - 原生 C++ 侧 skip 两条：`diag.disable_ime`（原生 `Platform` 没有 `disableIme`，见 T-DEBT-NATIVE-CPP-API-LACKS-WRAPPER-CONVENIENCES-USED-BY-TOURS）、
    `mon.get_monitor_from_window-null`（原生 `Platform::monitorFromWindow` 不报错误码，见 T-DEBT-NATIVE-CPP-API-NO-STATUS-CODES）；用例不断言这两行。
  - 错误码：Wrapper 取 `kui::Error` 的 `status()`，原生不抛、恒为 0，检查落在读回的结果上。`disable_ime` 在 Windows 关掉本线程输入法，其他平台报 NOT_SUPPORTED（也算通过）。
  - C 版的小缓冲区（BUFFER_TOO_SMALL）与越界下标检查，C++ 的 `clipboardText()` / `monitors()` 没有对应写法，不做；空句柄检查也只有能表达这些参数的语言做；
    C++ 另有 `doc.load_file`。各语言 PASS 数因此不同，用例只断言 PASS 与 `data-failed=0`。
  - Go / Rust 的跨线程投递从另一个 goroutine / 线程发出。剪贴板里当时不是文本时，往返检查记 skip、不覆盖剪贴板。
