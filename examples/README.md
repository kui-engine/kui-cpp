# KUI C++ Wrapper examples

**示例构成**：Wrapper 包里的 `native/` 示例就是 C++ 母版本身（与原生 C++ SDK 同一份源码，经 C ABI 门面编译），不存在页面等价的派生示例；C / Go / Rust 三个包里「按母版手写移植」与「页面等价」的区分不适用于本包。

最小入门程序是快速示例 `quickstart/02_window/main.cpp`（开窗、点按钮、定时器、可选自动退出；与原生 C++ 同源，目标 `kui_cpp_quickstart_02_window`，
原来的 `wrapper_demo.cpp` / `kui_cpp_demo` 已退役）。C++ Wrapper 发布包（`kui-cpp-wrapper-sdk-<版本>-<平台>.zip`）还会在本目录交付：

- `native/`：与原生 C++ SDK 共用源码的全部 examples；`apps/`、`api_tours/`、`quickstart/`：登记进 Wrapper 的顶层应用、C++ API 巡览与快速示例
  （同样与原生 C++ 同源，巡览 include `native/common/tour_runtime.h`，快速示例是单文件、只用公开 API）；
- `native_compat.cmake`：同源 target 的显式清单，加顶层应用列表与 API 巡览列表（手工登记，一行一个；与 `examples/catalog.json` 的一致性由 `scripts/check_example_catalog.py` 的 C10 核对，数量以 `scripts/derived_sdk_checks.py --wrapper-example-count` 现读为准）；
- `assets/`：Canvas/WebGL、Lottie 和 media 示例所需的运行素材，以及母版页面与共享样式：有 `page.html` 的示例（示例母版改造 S3 起，例如 `native/animation/05_animation_delay`），
  页面按条目 id 放在 `assets/<条目 id>/page.html`，页面引用的共享样式在 `assets/_shared/kui-example.css`（程序按「可执行文件旁的 `assets/`」找，所以把 `assets/` 放到程序旁）；
  页面用 `@import` 拉进来的 CSS 文件（例如 `native/styling/11_import_rule` 的 `import-*.css`）与页面 `url()` 引用的图片（例如 `native/effects/06_border_image` 的 `frame.png`）与 `page.html` 放在同一个目录。

仓库开发态不复制 `examples/native`，而是直接引用权威源码；Wrapper 包打包时生成上述
source snapshot（Windows / Linux / macOS 相同）。解压后可独立构建：

```powershell
cmake -S cpp_wrapper -B build-wrapper `
  -DKUI_C_ROOT=<解压后的 Wrapper 包根目录> `
  -DKUI_CPP_BUILD_NATIVE_COMPAT_EXAMPLES=ON
cmake --build build-wrapper --config Release
```

CMake 配置必须报告：

```text
kui_cpp: <N> native example sources use the C ABI facade
```
