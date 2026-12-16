# KUI API — data binding, observers, themes & router

API 巡览：绑定到元素的可观察值、Mutation / Resize / Intersection 三种观察者、主题管理器与文档路由；启动时逐个调用并自检，
页面顶部 `#tour-result` 显示 PASS n/n。

- **演示的 API**（页面六个面板，API 名按 C ABI 写）：
  - Theme manager：`theme_manager_create` · `register` · `apply` · `get_active` · `get_variable`（两套主题在 `<html>` 上设 `--tour-bg` / `--tour-fg` / `--tour-accent`）；
  - IntersectionObserver：`intersection_observer_create`（root、thresholds）· `observer_observe`（滚动框是 root，阈值 0、0.5、1）；
  - ResizeObserver：`resize_observer_create` · `observer_observe` · `observer_unobserve`；
  - Observable & bindings：`observable_create` · `get` · `set` · `subscribe` · `bind` · `unbind` · `flush_bindings`（计数绑文字，徽标绑属性与样式，输入框双向绑定）；
  - MutationObserver：`mutation_observer_create` · `mutation_observer_observe` · `observer_disconnect`（观察虚线框及子树：子节点、属性、文字与旧值）；
  - Router：`router_add_route` · `register_view` · `push` · `replace` · `go` · `add_guard`（路由 /、/user/:id、/about、/admin，锁定时守卫拦下 /admin）。
- **怎么运行与操作**：窗口 1100×780。打开后宿主跑完全部调用；尺寸与相交的条目要渲染过帧才到，所以判定约 1 秒后才出，`#tour-result` 变成「PASS n/n」。
  面板按钮在看得见的元素上重复这些调用：Light / Dark / List themes；Scroll to B / Scroll to A；Wider +40 / Reset / Toggle stage width；
  Count +1、Toggle badge、Unbind text / Rebind text，在输入框里打字由订阅者回显；Add item / Remove item / Toggle attr / Change text / Disconnect / Observe；
  路由按钮 /、/user/7、replace /about、/admin、Toggle lock、Back / Forward。右上角按钮切明暗主题（主题卡片只用主题管理器的变量，不随它变色）。
- **看哪里**：`#tour-result` 是判定；各面板下方的读数框（`#theme-out`、`#io-out`、`#rs-out`、`#ob-out`、`#mut-out`、`#route-out` / `#route-nav`）是按钮结果，
  `#route-view` 显示当前路由的视图；最下面的 Self-check log（`#tour-log`）每条检查一行。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include `../../native/common/tour_runtime.h`，原生 C++ 与 C++ Wrapper 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/data_observers/`；用例 `tests/example_ports/cases/kui_api_data_observers.json`（五路同一份，含主题卡片的像素步）。
- **已知差异**：
  - 原生 C++ 侧 skip 五条，都是只有 C ABI / Wrapper 才有的约定（用例不单独断言）：
    拒绝类契约 `ob.bind_invalid`（空属性名拒绝绑定）、`mut.observe_needs_kind`（三种记录都不要时拒绝）——原生不拒绝、不报错误码（T-DEBT-NATIVE-CPP-API-NO-STATUS-CODES）；
    便利调用 `ob.unbind_all`（`Observable::unbindAll`）、`mut.generic_observe`（通用 `observer_observe` / `_unobserve`）原生没有（T-DEBT-NATIVE-CPP-API-LACKS-WRAPPER-CONVENIENCES-USED-BY-TOURS）；
    `ob.retain_release`（原生 `Observable` 不是引用计数对象，独占所有权）。
  - `th.not_found` 里按下标越界的两个状态码、`rt.unregister_view` 的「第二次返回 false」只在 Wrapper 侧核（原生返回 void）。
  - 观察者登记：原生三种观察者要登记到文档的观察者表里才会收到记录（与 C ABI `kui_*_observer_observe` 同一做法：登记、对目标请求一次排版），Wrapper 在 observe 里经 C ABI 做了。
    C 版手动的 retain / release 在 Wrapper 用 `cHandle()` 做，原生多持一个 `RefPtr` 再放掉是等价写法。
  - 变动记录：Wrapper 的 target 对文字节点给它的父元素、addedNode 只给元素，原生给节点本身，两边各写一份取 id 的辅助函数。
    路由参数 Wrapper 用 `Router::param`、原生读 `currentParams()`；输入框当前值经 `kui::examples::controlValue` 读。
