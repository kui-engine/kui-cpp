# KUI API — HTTP client & DevTools commands

API 巡览：HTTP 客户端打窗口自己的 DevTools 服务（回环，不需要外网），再跑进程内的 CDP 命令、注入输入、读盒模型（按 C ABI 冻结导出分区逐个调用并自检）。

- **演示的 API**（页面上写的是 C ABI 的名字）：
  - 输入注入：`devtools_dispatch_mouse_event`（点击、移动、滚轮）、`devtools_dispatch_key_event`（含修饰键）、`devtools_dispatch_ime_event`——与真实输入走同一条派发路径。
  - HTTP 客户端（回环）：`http_client_create`、`set_user_agent`、`fetch_sync`、`fetch_async`、`fetch_async_on_main_thread`、`cancel_all`、
    `response_get_status / body / content_type / error`；请求 DevTools 服务的 `/json/version`（JSON）、没人监听的端口（传输错误）与非法 URL。
  - DevTools 命令：`window_get_devtools_port`、`window_get_devtools_url`、`window_start_devtools`、`devtools_dispatch_command`（原始 CDP JSON 进、JSON 出，不经 WebSocket）。
  - 盒模型：`devtools_get_box_model` 与 `element_get_bounding_rect` 对照（120×40 内容、10 px padding、4 px 边框、6 px margin）。
  - Inspect Element：`document_set_inspector_enabled`、`document_get_inspector_enabled`、`document_set_inspect_callback`、`window_devtools_push_inspect_element`、`window_devtools_launch_browser`。
- **怎么运行与操作**：启动后宿主把每个调用跑一遍；异步请求的回调全部到齐后 `#tour-result` 显示「PASS n/n」（2.6 秒内没回答的记失败再写判定）。
  DevTools 服务：设了 `KUI_EXAMPLE_DEVTOOLS_PORT` 时用运行器启动的那个（端口须与它一致），没设时宿主自己启动一个、端口 0 挑空闲的。
  面板按钮：Synthetic click / Type "kui" / IME compose / Wheel；GET (main thread callback) / GET (sync) / Closed port / Bad URL / Worker + cancel all；
  DOM.setAttribute（标记 `#cdp-target` 并高亮）/ Page.getLayoutMetrics / Unknown method（应答带错误对象）；Read box model；
  Inspector（打开后在页面上右键有「Inspect Element」，回调把元素显示在面板里并在已连接的 DevTools 里选中）/ Push #box-target / Open in browser（不在自动检查里）。
  右上角按钮切明暗主题。
- **看哪里**：`#tour-result` 是判定，页面底部「Self-check log」表（`#tour-log`）每条检查一行；各面板的输出行 `#inj-out`、`#http-out`（及响应体 `#http-body`）、`#cdp-out`、`#box-out`、`#inspect-out`，
  注入面板里的按钮文字 `clicks=` 与标签 `wheel=` 是页面监听器的计数。注入面板排在第一个（命中测试只认视口内的点）。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）；`main.cpp` 是 C++ 母版（include `../../native/common/tour_runtime.h`，CDP 命令与盒模型走它的
  `devToolsCommand` / `boxModel`，注入走 `injectMouse` / `injectWheel` / `injectKey` / `injectIme`），原生 C++（`kui_api_network_devtools`）与 C++ Wrapper（`kui_cpp_api_network_devtools`）同源编译；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/network_devtools/`；用例 `tests/example_ports/cases/kui_api_network_devtools.json`（五路同一份）。
- **已知差异**：
  - 原生 C++ 侧 skip 2 条（C ABI 的约定，原生 API 没有对应；用例不单独断言，所以原生的 n 比其余四路少 2）：
    `dt.dispatch_command-buffer-too-small`——C ABI 的缓冲区约定（应答写不进小缓冲区时返回 `KUI_ERR_BUFFER_TOO_SMALL`），原生调用直接返回 `std::string`；
    `dt.dispatch_mouse_event-invalid-type`——C ABI 的参数检查（不认识的鼠标事件类型返回 `KUI_ERR_INVALID_ARG`），原生注入每种事件各有一个调用。两条都属于原生 C++ API 不报错误码的范围（T-DEBT-NATIVE-CPP-API-NO-STATUS-CODES）。
  - `HttpClient`、`DevToolsServer`、`EventDispatcher` 的检查器两边同名同形；输入框的值走 `controlValue`。
  - 出错响应的 body 应为空；Rust 的 `HTTPResponse.body` 此时多一个 NUL 字节（已知缺陷，用例不断言字节数）。
  - 平台：Windows 实测。
