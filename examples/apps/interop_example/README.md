# Lua Interop

宿主与页面的 Lua 互相调用：宿主登记全局函数给 Lua 调、按名字调 Lua 的函数、在元素上用自定义属性加自定义事件往返，以及宿主用定时器分批做完、把进度回调给 Lua 的异步任务。
只用 C++（原生与 Wrapper）、C、Go、Rust 都有的通用脚本接口，五种写法行为相同。

- **Lua → host**：宿主用 `ScriptEngine::registerFunction`（C `kui_script_engine_register_function`、Go `RegisterFunction`、Rust `register_function`）登记
  `host_add`、`host_reverse`、`host_sum`、`host_is_prime`，页面 Lua 直接按全局函数调用。「Run calls」依次调一遍并写进日志：两个整数相加得整数、带小数就按小数加；
  `host_reverse` 按 Unicode 码点反转（输入框里写中文也不会切坏）；参数不对时宿主返回 `nil`（记为一次失败）；调用一个没登记的名字在 Lua 里是普通运行错误，页面用 `pcall` 接住。
- **Host → Lua**：宿主用 `callFunction` 按名字调页面定义的 `luaGreet`、`luaFactorial`、`luaFibonacci`、`luaUpper`，结果按「字符串加引号、整数原样」写进日志；
  调一个不存在的名字（`noSuchFunction`）得到的是不成功的结果和错误文字，不会崩。
- **Events and attributes**：Lua 在 `#eventBox` 上写 `data-op` / `data-value`，派发自定义事件 `host-request`；宿主的监听器读这两个属性、算出结果（`upper` 只转 ASCII 字母、
  `length` 数码点、`words` 数以空白分隔的词），写回 `data-result` 与 `data-replies`（第几次答复），再派发 `host-reply`；页面的 Lua 监听器把这次往返写进日志（只留最近 5 条）。
- **Async tasks**：「Schedule」调 `host_schedule(n)` 排一个「数 n 以下有多少个素数」的任务并拿到任务号；宿主的定时器每 30 ms 做 2000 个数，每做完一批调 Lua 的
  `onTask(id, "running" | "done", 已做, 总数, 已找到)`，页面据此画进度条。任务按排队顺序一个一个做；「Cancel running」对正在做的任务调 `host_cancel(id)`，
  它返回取消时已做的个数（任务已经做完或不在队列里时返回 `false`）。界面在大任务进行中照常可用。
- **Round trips**：宿主调 10000 次 `luaAdd`，再让 Lua 的 `luaHostLoop` 连调 10000 次 `host_add`，用宿主的单调时钟（`Platform::now`）计时，显示总耗时与每次的微秒数。
- **Call counts**：宿主自己数每个宿主函数被 Lua 调了几次、失败几次，以及它调每个 Lua 函数几次、失败几次（含 `onTask` 回调与计时的上万次调用）；Reset 清零。
- **没有演示的**：原生 C++ 的 `InteropBridge`（`registerNative` / `batchCall` / `benchmark`）。它的原生函数要直接写 Lua C API（`lua_State*`），SDK 不带 Lua 头文件，
  C / Go / Rust / Wrapper 也没有对应接口；批量调用与计时在这里用宿主循环加单调时钟完成。
- **文件**：`page.html` 是各语言共用的页面（共享样式 `../../_shared/kui-example.css`，Lua 函数与界面行为在页面底部的脚本里），`main.cpp` 是 C++ 母版（宿主函数、任务队列、计数）；
  C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/interop_example/`，C++ Wrapper 与母版同源编译。宿主函数在页面脚本执行之前登记（C / Go / Rust 在运行器的 before_load 里）。
  没有脚本引擎的构建（`KUI_ENABLE_SCRIPTING=OFF`）里母版只打开页面并在标准错误里说明，按钮没有作用。
- **平台**：Windows 实测；页面与宿主不含平台相关代码。
