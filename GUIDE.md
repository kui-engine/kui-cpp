> 原样取自 Wrapper 包（`kui-cpp-wrapper-sdk-3.62.1-<平台>.zip`）的 `cpp_wrapper/README.md`：文中的 `cpp_wrapper/` 就是本仓库根目录，「包根目录」的 `bin/`、`lib/` 是本仓库的 `runtime/<平台>/`，`include/` 是 `c/include/`。从本仓库编译见 [README.md](README.md)。
> Copied from `cpp_wrapper/README.md` of the Wrapper package: its `cpp_wrapper/` is the root of this repository, the package root's `bin/` and `lib/` are `runtime/<platform>/` and its `include/` is `c/include/`. See [README.md](README.md) for building from this repository.

# KUI C++ Wrapper

**用 C++ 开发 KUI 应用，默认推荐用它。** 这是构建在 KUI 纯 C ABI 上的源码式 C++ 门面（CEF 的
`libcef_dll_wrapper` 那种做法）：保留原生 C++ SDK 的 `<kui/kui.h>`、命名空间、RAII 和主要高层调用方式，
头文件在你的工程里用你的编译器编译，唯一的二进制边界是 `kui_c` 的纯 C ABI——STL、异常、虚表都不跨 DLL。

> **平台：Windows x64（功能最全）、Linux x64、macOS arm64。** 包名是 `kui-cpp-wrapper-sdk-<版本>-<平台>.zip`（3.61.8 起单独成包），
> 版本号与 C 包相同。一个包就够用，不用再下载 C 包。

## 包里有什么

- `kui_c` 与 `kui` 运行库、运行时插件、FFmpeg 与许可文本，与 C 包里的逐字节相同；只有 Release 版（Windows 包也没有
  `bin/debug`、`lib/debug`），不带调试符号，也不含引擎实现的源码。
- `kui_c.h` 与 Wrapper 的头文件，`find_package(KuiC)` 的配置。
- `cpp_wrapper/examples/` 下的示例源码与运行素材：`native/` 是全部原生 C++ 示例（与原生 SDK 用同一份源码），`apps/` 是
  完整应用，`api_tours/` 是 C++ API 巡览，`quickstart/` 是快速示例；登记在 `native_compat.cmake` 里，数量以它为准。
- `docs/`（与语言无关的文档）和 `tools/devtools_mcp/`（调试运行中的 KUI 程序）；包根有 `THIRD_PARTY_NOTICES.md`（第三方许可声明，
  末尾是补充说明）与 `licenses/`（它引用的第三方许可证原文）、`BUILD_INFO.txt`、覆盖全部文件的 `SHA256SUMS.txt`、解压后自检用的
  `verify_package.py`，以及 `CHANGELOG.md`（就是 C SDK 的那一份）。

编好的示例程序不在这个包里，在预编译示例包 `kui-cpp-wrapper-examples-<版本>-<平台>.zip` 里，见下文。

## 先跑一个示例

在解压后的 Wrapper 包根目录构建全部示例（同源的原生示例、完整应用和 C++ API 巡览；`KUI_C_ROOT` 指向包根，`kui_c` 与运行库都取自包内）：

```powershell
cmake -S cpp_wrapper -B build-wrapper-examples `
  -DKUI_C_ROOT=$PWD `
  -DKUI_CPP_BUILD_NATIVE_COMPAT_EXAMPLES=ON
cmake --build build-wrapper-examples --config Release
```

自己编出的示例按「可执行文件所在目录」找 `assets/`：运行前把 `cpp_wrapper/examples/assets` 复制到输出目录
（如 `build-wrapper-examples/Release/assets`）。

不想编译，就下载预编译示例包 `kui-cpp-wrapper-examples-<版本>-<平台>.zip`（在同一个 GitHub Release 里），直接运行其中的
`bin/kui_cpp_*.exe`（Linux / macOS 没有扩展名；最小的开窗程序是 `kui_cpp_quickstart_02_window`）。程序旁边就是运行库
（与本包逐字节相同）和 `assets/`。本包的 `bin/` 只有运行库，另带扩展示例要用的 `kui_ext_hello`。

## 在自己的工程里用

解包后的 Wrapper 包（推荐）：

```cmake
find_package(KuiC 3 CONFIG REQUIRED)   # -DKuiC_DIR=<Wrapper 包>/cmake，或把包根加入 CMAKE_PREFIX_PATH
target_link_libraries(my_app PRIVATE KuiC::Cpp)
kui_c_copy_runtime_dlls(my_app)
```

`KuiC::Cpp` 只在 Wrapper 包里有（它带 `cpp_wrapper/`）；C 包（`kui-c-sdk`）只有纯 C 的 `KuiC::C`，没有 Wrapper。
Debug 配置同样链接并部署包里唯一那份 Release 版 `kui_c.dll` / `kui.dll`：C ABI 不传 CRT 对象，你的工程用 `/MDd`、`/MTd`
照常编译、运行。`KuiC_USE_DEBUG_VARIANT` 只在包里另有 `bin/debug` 时起作用，公开包里开 / 关结果相同。
扩展、媒体、3D、PDF 与 FFmpeg 的运行库也由 `kui_c_copy_runtime_dlls()` 部署到程序旁边。

源码目录方式（不经 `find_package`）：

```cmake
set(KUI_C_ROOT "<Wrapper 包根目录>" CACHE PATH "KUI C ABI root")
add_subdirectory(<Wrapper 包根目录>/cpp_wrapper kui_cpp)
target_link_libraries(my_app PRIVATE kui_cpp)
```

```cpp
#include <kui/kui.h>

int main() {
    if (!kui::Platform::init()) return 1;
    auto window = kui::Window::create({
        .title = "KUI Wrapper", .width = 800, .height = 600
    });
    auto* document = window->document();
    document->loadHTML("<button id='run'>Run</button>");

    auto engine = kui::ScriptEngine::create();
    engine->bindDocument(document);
    window->setScriptEngine(engine.get());
    engine->eval("full_profile_ready = true", "main");

    document->getElementById("run")->addEventListener(
        "click", [](kui::Event&) {});
    return kui::Platform::run();
}
```

旧 `<kui_cpp.h>` value/handle API继续保留给既有 consumer；新项目与 native
SDK 迁移统一使用 `<kui/kui.h>`。

### 对象的生命周期

| 类型 | 语义 |
|---|---|
| `Window` | `Unique<Window>`，唯一所有权 |
| `Document` | `RefPtr<Document>` 或 Window 借用指针 |
| `Element` | Document 内稳定代理；创建结果为 `RefPtr<Element>` |
| `Event` | 仅回调期间借用 |
| `ScriptEngine` | `Unique<ScriptEngine>`；Window 不接管其所有权 |
| HTTP async response | C 层 response 由回调接管，Wrapper 转换为值对象 |

回调 trampoline 会捕获异常，绝不让 C++ 异常穿过 C function pointer。

`RefPtr<T>` 是在 `std::shared_ptr<T>` 之上补了原生的裸指针构造：`RefPtr<Element>(element)`、
`RefPtr<Document>(window->document())` 与原生一样是「再持有一份」，共享已有的所有权
（`Element` / `Document` 是 `enable_shared_from_this`），不会重复释放；窗口销毁后这样持有的
文档仍然可用。

文档在窗口与全部 `Document` 包装（含 `RefPtr<Document>`）都释放后随即释放（3.62.0 起；以前给元素加过监听器的文档
会留到进程退出）。元素监听器只弱引用文档；文档释放时 Wrapper 先在 KUI 里撤销全部元素监听器、释放它们的闭包，原生 GL
画布的回调同样放掉，所以闭包里捕获自己的元素（`btn->addEventListener("click", [btn](kui::Event&) { … })`）不会让元素
或文档泄漏。之后你仍持有的 `RefPtr<Element>` 照常可用，只是原来的监听器不再触发（新加的照常生效）。在文档自己的元素
监听器里放掉它的最后一个拥有者（例如销毁窗口）时，文档推迟到这次派发结束后由事件循环释放（或在 `Platform::shutdown()`
里），不在 KUI 还在派发时释放。闭包捕获 `RefPtr<Document>` 仍会让文档一直活着——那是闭包自己持有文档；需要时捕获
`Document*` / `Element*` 裸指针，或先移除监听。

## Wrapper 还是原生 C++ SDK

两者都提供 `<kui/kui.h>`。原生 C++ SDK（`kui-cpp-sdk`）覆盖全部公开 C++ API，但约束都落在使用方身上，而且它不在公开下载里。

| | C++ Wrapper（`kui-cpp-wrapper-sdk`，推荐） | 原生 C++ SDK（`kui-cpp-sdk`，完整版） |
|---|---|---|
| 二进制边界 | 纯 C ABI，Wrapper 头编进你的程序 | C++ ABI，公开接口跨 DLL 传 `std::string` / `std::vector` / `std::function` 等 STL 类型 |
| Windows 使用方的 CRT | 随意：`/MD`、`/MDd`、`/MT`、`/MTd` 都行 | 必须与 `kui.dll` 一致：`/MD`，或用随包 Debug 核心配 `/MDd`；不能 `/MT` / `/MTd` |
| 编译器 | Windows 上 MSVC 2022 与 clang-cl 已验证；Linux gcc、macOS Apple clang | Windows 上只支持 MSVC |
| 升级 | C 接口在 3.x 内只增不改，升级换运行库即可 | 没有二进制兼容承诺，升级要整体重编 |
| 给使用方注入的编译设置 | MSVC 上只有 `/utf-8`（头文件带 UTF-8 中文注释），另要求 C++17 | `/utf-8`、`NOMINMAX`、`WIN32_LEAN_AND_MEAN`、`/STACK:8388608`、`KUI_HAS_*` 特性宏与 CRT 一致性守卫 |
| 覆盖面 | C 接口提供的全部功能，见下文「主要差异」与「能用到的 API」 | 全部公开 C++ API |

同一个翻译单元里不要混用两者的头：它们定义同名的 `kui::*`。

### 主要差异（选型前先看）

下文「能用到的 API」里逐项写了差异，这里汇总从原生 C++ SDK 迁过来最常碰到的几类：

- **WebGL 只能经 Lua，Canvas 2D 有 C++ 门面但不是 `CanvasSurface`**：页面脚本里的 `<canvas>` 2D 与 WebGL API 照常可用（示例里的
  `canvas2d/*`、`webgl/*` 就是这样跑的）；C++ 侧的 Canvas 2D 走 `Element::context2D()`（见下文，同原生的成员名，错误改为抛
  `kui::Error`），没有原生 SDK 的 `HTMLCanvasElement::surface()` / `CanvasSurface` 直接绘制，WebGL 没有 C++ 门面。
- **没有内部渲染与布局类型**：`Renderer` 只有 `saveScreenshot()`；原生的 `RenderBackend`、`LayoutBox`、绘制列表回放等
  内部类型不对外。自定义绘制走自定义元素的 `paintCallback`（Wrapper 自己的 `DisplayList`，原生绘制命令的子集）。
- **没有 C++ 继承扩展点**：自定义元素、组件、观察者都是回调 / 配置结构，不能继承引擎类改写虚函数；需要扩展引擎本身时
  写扩展（`kuiext_*` 纯 C 协议，C 包带 hello 示例与协议头）。
- **少数 API 形态不同**：`getElementsBy*` 返回元素数组（原生是 `NodeList`）、没有文本节点句柄（用 `appendText`）、
  `Observable<T>` 以文本保存值、`TreeView::node()` 返回副本、`Window::menuBar()` / `ShortcutManager::tryDispatch()` /
  `PopupManager::showCustomPopup()` 不提供、`init()` 之前的 `postToMainThread` 直接丢弃。
- **新 API 会晚一步**：原生 SDK 新增的公开 API，要先在 C 接口里补上（只追加），才能进 Wrapper。

这些用得上时，改用原生 C++ SDK，并接受它对 CRT、编译器和整体重编的约束。

## 能用到的 API

下面按类列出 Wrapper 覆盖的原生 SDK 公开 API，以及与原生的差异：

- Platform、Window、Document、Element、Event、样式、几何、DevTools。
- `Platform::postToMainThread`：任意线程把回调交回主线程。与原生 SDK 一样不抛异常；
  区别是 `init()` 之前或 `shutdown()` 开始之后的投递直接丢弃（原生 SDK 会把 init 前的
  投递留到 init 后执行）。
- Window 的 `focus` / `hasFocus`、光标、全屏、运行时切换无框与阴影、`setFrameRadii` /
  `frameRadii`、`setImeCandidatePos`；Element 的 `insertBefore`、`replaceChild`、
  `cloneNode`、`matches`、`closest`、`outerHTML`、`insertAdjacentHTML`、指针捕获；
  Document 的 `getElementsByClassName` / `getElementsByTagName`（返回元素数组，原生是
  `NodeList`）、`elementFromPoint`；Platform 的 `messageBox`、`openUrl`、`now`、
  `monitorFromPoint` / `monitorFromWindow`。没有文本节点句柄，追加文字用 Wrapper 专有的
  `Element::appendText`。
- 桌面集成：`Window::setMenuBar` / `clearMenuBar`（`MenuBarDef` / `MenuItemDef`）、
  `Window::trayIcon()`（`TrayIcon`）、`Window::shortcutManager()`（`ShortcutManager`）、
  `Document::toastManager()`（`ToastManager`）、`Window::renderer()->saveScreenshot()`。
  只能经 C ABI 实现，所以与原生有三处差异：不提供 `Window::menuBar()`（原生的
  `NativeMenuBar` 按内部命令 id 改勾选 / 禁用；这里给菜单项一个 `MenuItemDef::id`，之后用
  `Window::setMenuItemChecked` / `setMenuItemEnabled` 改，不用重新 `setMenuBar`）；
  `ShortcutManager` 不提供 `tryDispatch()`；`Renderer` 只有 `saveScreenshot()`。
- 进程内 DevTools（不起服务）：`Document::dispatchMouse` / `dispatchKey` / `dispatchIme`（注入输入）、
  `dispatchDevToolsCommand`（执行一条 CDP 命令，返回 JSON）、`boxModel`（取元素四层盒的角点）。
  原生要经 `EventDispatcher::handle*` 与 `DevToolsServer::dispatchCommandForTest`，这里是 Wrapper 专有的入口。
- 事件监听带阶段：`Element::addEventListener(type, fn, capture)`，`capture = true` 的监听在事件从根往下走时执行
  （目标自己身上最先执行，早于普通监听），里面 `stopPropagation` 会终止下行。
- 其它补口：`Router::param`、`Platform::requestIdle` / `runtimeVersion`、`ObservableBase::unbindAll`、
  `TreeView::updateNode`（只改设了的字段）、`ListView::visibleStart` / `visibleEnd` / `totalItems` / `totalHeight` / `itemHeight`、
  `ScriptEngine::lastError`、`MutationRecord::targetNodeType` / `addedNodeType` / `removedNodeType`；
  `InputPicker::open*`、`Router::unregisterView`、`Observable::unsubscribe` 返回是否成功。
- 扩展与 DevTools：`ExtensionManager::loadExtension` / `unloadExtension` / `reloadExtension` / `unloadAll` /
  `count` / `startWatching` / `stopWatching` / `isWatching`；`Window::devToolsServer()` 与
  `DevToolsServer::stop` / `isRunning` / `clientCount` / `url`（原生同名）。
- 拖放数据：`DataTransfer` 补原生同名的 `setData` / `getData` / `hasData` / `clearData` / `types` /
  `dropEffect` / `setDropEffect` / `effectAllowed` / `setEffectAllowed`（`DropEffect`、`EffectAllowed`），
  直接读写当前事件，只在该事件的监听里有效；不是拖放事件时 `Event::dataTransfer()` 返回 `nullptr`。
- 脚本引擎：`ScriptEngine`、DOM 的 Lua 绑定；`ScriptValue`（与原生同形，函数值可以是 Lua 函数，也可以是任意 C++ 可调用对象）、
  `ScriptResult::value`，`ScriptEngine::evalFile` / `callFunction` / `registerFunction` / `setGlobal` /
  `getGlobal` / `setPrintHandler` / `memoryUsageBytes` / `setMemoryLimit` / `setInstructionLimit` /
  `memoryLimitBytes` / `instructionLimit`（原生同名）。注册的 C++ 函数抛出的异常在 Lua 里成为同样文字的错误。
  WebGL 只能经 Lua（页面脚本）使用，见上文「主要差异」。
- 自定义元素：生命周期回调与 observedAttributes；`CustomElementDefinition` 补原生同名的 `paintCallback` / `tickCallback` / `needsTickCallback` /
  `keyEventCallback` / `mouseEventCallback` / `wheelEventCallback` / `imeEventCallback` 及其数据结构；
  `PaintContext::displayList` 是 Wrapper 的 `DisplayList`，提供原生同签名的 `save` / `restore` / `clipRect` /
  `clipRoundedRect` / `translate` / `scale` / `rotate` / `setOpacity` / `fillRect` / `fillRoundedRect` /
  `strokeRect` / `strokeRoundedRect` / `drawText` / `drawImage` / `drawPixelBuffer` / `drawDecorationLine`
  （C ABI 不承载的排版参数抛 `KUI_ERR_NOT_SUPPORTED`）；`Element::markNeedsPaint` 与 Wrapper 专有的
  `invalidateRect` / `measureText`；`Color` 移到 `kui.h`，新增 `CornerRadii` / `TextStyle` / `TextMetrics`。
  `intrinsicSizeCallback` / `repaintContract` 只为源码兼容保留，不生效：原生 SDK 的布局会用固有尺寸回调，C 接口还没有这个回调。
- 组件（新头 `components.h`，`kui/component/*.h` 路径转发）：原生同名的 `registerBuiltinComponents`、
  `ThemeManager` / `Theme`、`VirtualList` / `VirtualListConfig` / `ScrollUnit`、`ListView` / `ListViewConfig` /
  `ListViewItem`、`TreeView` / `TreeViewConfig` / `TreeNodeData`。`VirtualList` 用的是原生实现（有回收池、键盘导航和变高行；
  以前是 Wrapper 自己的简化版，这些都没有）。差异：`TreeView::node()` 返回只读副本，改节点用
  `setNode()`；`ThemeManager::getTheme()` 返回的指针到下一次调用为止有效。
- 文档样式配置：`Document::StyleProfile`、`styleProfile()` / `setStyleProfile()`、`Document::create(StyleProfile)`
  （原生同名）。
- 媒体与 Lottie 播放控制：`Element` 上与原生同名的 `load()` / `loop()` / `setLoop()` / `autoplay()` /
  `setAutoplay()` / `ended()`（媒体）与 `stop()` / `seek()` / `speed()` / `isPlaying()` /
  `currentPosition()`（Lottie），另有 `mediaLoad` / `lottieSetSpeed` / `lottieState` 等显式版本。
- 弹出层 / 选择器 / 音频：`Document::popupManager()`（`PopupManager`、`MenuItem`、`TooltipTheme`、
  `Color`）、`Document::inputPicker()`（`InputPicker`）、`Document::audioManager()`（`AudioManager`、
  `PlayOptions`、`SoundInfo`）。与原生的差异：没有 `showCustomPopup()`（原生只画一个空矩形）、命中 / 绘制
  钩子与提示目标管理；`InputPicker::colorHex()` 由 HSV 换算；`AudioManager` 没有 `setAdapter()` /
  `tick()`（由文档负责）。
- `Element::computedStylePropertyValue(name)`（与原生同名，按 CSS 属性名读取计算样式）。
- 应用框架：`Document::router()`（`Router`、`RouteDefinition`、`RouteContext`）、
  `Observable<T>` 与 `Document::bindingManager()`（`BindingManager`）、
  `Document::animationManager()` / `transitionManager()`（只读查询）、`MutationObserver` /
  `ResizeObserver` / `IntersectionObserver`。与原生的差异：`Observable<T>` 以文本保存值，没有
  `beginBatch` / `endBatch` / `forceNotify`；路由自己的 `beforeEnter` / `beforeLeave` 以全局守卫
  实现；页面里的 `<kui-router-view>` 自动登记，其他容器用 `Router::registerView`；Observer
  在 `observe` 时自动注册，注册表的 `registerObserver` 不做事、`unregisterObserver` 等于
  `disconnect`，`MutationObserver::takeRecords` 返回空；动画只能查询，控制请改 CSS。
- `HttpClient` 同步 / 异步请求；`fetchAsync` 的回调在 HTTP 工作线程，
  `fetchAsyncOnMainThread` 的回调在主线程（与原生 SDK 相同）。
- Canvas 2D（3.62.0 起，`<kui/html/canvas_rendering_context_2d.h>`，`full_profile.h` 已包含）：`Element::context2D()` 取 `<canvas>` 的
  `CanvasRenderingContext2D`（每个画布同一个对象，归元素所有），类型与成员名同原生 SDK：状态与变换、填充 / 描边 / 线型、渐变
  （`CanvasGradient`）、图案（`CanvasPattern::fromBitmap` / `fromElement`，`CanvasRepetition`）、滤镜（`setFilter` / `filter`）、路径与
  `CanvasPath2D`（含 `clone` / `addPath`）、命中测试（`isPointInPath` / `isPointInStroke`，当前路径与路径对象）、文字与 `measureText`、
  `CanvasImageBitmap`（`fromPixels` / `fromFile` / `fromEncoded` / `fromElement` / `fromOffscreen`）/ `drawImage` / `drawElement`、
  `OffscreenCanvas`、`getImageData` / `putImageData`（`CanvasImageData`，另可选 BGRA 预乘像素）、合成方式、阴影、全部状态 getter
  （`lineWidth()`、`font()`、`fillStyle()`、`lineDash()` ……，经 C ABI 的状态读回）；`Element::canvasWidth()` / `canvasHeight()` /
  `setCanvasSize()`，`readPixels()` / `writePixels()` 按所选格式（含 BGRA 预乘）在调用方的缓冲与画布之间搬一块像素。与原生的差异：C ABI 拒绝的调用（NaN、负半径、越界枚举……）抛 `kui::Error`，
  原生是按规范静默忽略；`setFillStyle` / `setStrokeStyle` / `setFont` / `CanvasPath2D::addSVG` 对写坏的文本返回 `false`；
  `isPointInPath(x, y)` 不带填充规则时按规范用 nonzero（原生的两参数版用当前路径上一次 fill / clip 的规则）；`lineDash()` 返回副本；
  `CanvasPattern::fromElement` / `CanvasImageBitmap::fromElement` 对不能取图的元素返回空指针；`drawElement` 遇到还没加载好的 `<img>` 什么也不画、
  遇到 WebGL / 原生 GL 画布或别的元素抛错；`OffscreenCanvas` 尺寸至少 1 × 1，`setSize` 换一块新位图，`transferToImageBitmap` 按规范同时重置状态
  （原生 SDK 目前不重置）；四个阴影设置之外另有一次设全的 `setShadow`；
  没有 `toDataURL`；`CanvasPath2D` 在本地攒 verb、用到时一次交给 C，路径里的坏数字在填充 / 描边 / 裁剪 / 命中测试时才报错。
- 原生 GL 画布（3.62.0 起，`<kui/html/native_gl_canvas.h>`，`full_profile.h` 已包含；Windows 与 Linux（X11）+ 真 GPU 渲染器，软件 OpenGL 只在诊断开关 `KUI_GL_CANVAS_ALLOW_SOFTWARE_GL=1` 下放行）：`Element::createNativeGL(options)`
  取 `<canvas>` 的 `NativeGLCanvas`（每个画布同一个对象，归元素所有），宿主用自己的 OpenGL 在 `setDrawCallback` 的回调里（配合
  `requestFrame` / `setContinuous`）或 `beginFrame` / `endFrame` 之间直接画，KUI 把结果合成进页面；GL 函数经 `getProcAddress`
  取；`NativeGLCanvasOptions`（`depthStencil` / `autoSize` / `msaaSamples`）、`NativeGLFrame`、`NativeGLEvent`（`Lost` / `Restored` /
  `Resized`）、`NativeGLInfo` 与原生 SDK 同名。macOS、CPU 光栅、`KUI_FORCE_CPU=1`、软件 OpenGL 上 `createNativeGL` 返回空指针且不锁定画布
  类型。与原生的差异：`isSupported` 取 `Window`；没有 `framePending()`；C ABI 拒绝的参数抛 `kui::Error`，上下文丢失 / 不可得是空返回或
  `false`；回调里抛出的异常在 C 边界被吞掉。`NativeGLCanvas::readPixels(u8*)` 同步读回画布（RGBA8、预乘 alpha、底行在前，与原生 SDK 同一排布，内部经 `kui_canvas_read_pixels` 取 BGRA 预乘再转换）。GL 状态约定与尺寸的行为以 `kui_c.h` 第 21 节为准。
- 动态扩展的加载、方法调用、带类型的值、性能统计；独立 3D 扩展用的通用扩展调用协议（invoke）。
- 媒体、Lottie、PDF、锚点定位（anchored positioning）、拖入文件、文件对话框。
- `VirtualList`；原生 SDK 常用的 include 路径有转发头，专用元素类型（如 `HTMLInputElement`）是 `Element` 的别名。

这里列的是原生 SDK 的公开 API 里、全部现有原生示例用到的那些调用。原生 SDK 的内部渲染 / 后端类型、任意 C++ 继承扩展点
和以后新增的 API 不会自动穿过 C 接口；程序用到这些时，继续用原生 SDK，或等 C 接口按「只追加」补上。

## 为什么是源码形式

原生 C++ SDK 跨 DLL 传递 STL 类型，使用方必须和它用同一套 MSVC、STL 与 CRT。
Wrapper 在你自己的翻译单元里编译，唯一的二进制边界是纯 C ABI：

```text
application -> header-only Wrapper -> kui_c.dll -> kui.dll
                    consumer ABI       pure C ABI
```

所以没有、也不打算提供预编译的 `kui_cpp.lib`。已验证的 Windows 矩阵包括
MSVC 2022、clang-cl 22、Release/Debug 和 `/MD`、`/MDd`、`/MTd` consumer 工程，每次发版都在解压后的 Wrapper 包上重跑一遍。
预编译示例包里的程序只是方便直接运行和调试的应用，Wrapper 本身没有单独的二进制。

## 平台差别与已知限制

- Windows 最低运行于 Windows 10 1507（build 10240）x64，另需 VC++ 2015–2022 x64 运行库；视频播放需 1703（build 15063）起
  （随包 FFmpeg 所限；更早的系统**不支持视频**——不加载视频插件，`<video>` 走媒体错误路径：`error` 事件、`networkState` = 3、`MediaError` 码 4，有 poster 照常显示；音频与其余功能不受影响）；1703 之前 DPI 感知降为 Per-Monitor V1。
- Wrapper header 可由 MSVC、clang-cl、gcc（Linux）与 Apple clang（macOS）编译；MinGW 没有验证，不在支持范围内。
- Linux / macOS 上 Wrapper 的全部定义是隐藏可见性（`KUI_CPP_HIDDEN_BEGIN/END`）：它们与原生 SDK 同名，
  若进入程序的动态符号表，ELF 会把 `libkui_c` 对原生 `libkui` 的调用抢到这些同名定义上（启动即递归崩溃）。
- 托盘、无边框窗口等功能在三个平台上不完全一样。逐条的已知限制见官网
  [已知限制](https://k-ui.cc/zh/compat/kind/known-issue/)，各平台的差别见[路线图](https://k-ui.cc/zh/roadmap/)。

## 版本与兼容

Wrapper 包与 C 包同一条版本线，包根 `CHANGELOG.md` 就是 C SDK 的那一份。C 接口在 3.x 内只增不改，升级时换运行库即可。

## License

MIT，见仓库根目录 `LICENSE`。
