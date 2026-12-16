# KUI C++ Wrapper

[English](README.md) · **简体中文**

官网：[下载](https://k-ui.cc/zh/download/) · [文档](https://k-ui.cc/zh/docs/)

更多截图与动图：[kui](https://github.com/kui-engine/kui)

Alloy KUI（简称 KUI）是一个跨平台框架，让你用 HTML 和 CSS 写原生桌面界面，程序可以用 C、C++、Go、Rust 中的任意一种来写，Windows x64、Linux x64、macOS arm64 三个平台都有包。本仓库是它的 **C++ Wrapper**，**源码交付**：头文件在你的工程里用你的编译器、你的 CRT 编译，唯一的二进制边界是 `kui_c` 的纯 C ABI
（STL、异常、虚表都不跨 DLL）。版本 **3.62.0**，与 C ABI 同一版本线。本仓库自带三个平台的运行库（`runtime/`）、`kui_c.h`（`c/include/`）
与 `find_package(KuiC)` 配置（`cmake/`），克隆后即可编译运行。详细说明（对齐范围、主要差异、生命周期）见 [`GUIDE.md`](GUIDE.md)。

从空项目到一个窗口（含一次 DOM 更新、一个事件监听）：[快速开始](QUICKSTART.zh-CN.md)。

### 获取

```bash
git clone --depth 1 https://github.com/kui-engine/kui-cpp.git
```

仓库自带三个平台的运行库（`runtime/`，本版共 482.4 MiB），克隆完就能编译、运行。**请用 `--depth 1`**：每个版本都把运行库提交进历史，完整历史会随版本增加而变大（每个版本约多一份 runtime/ 的大小）。要换版本时用 `git clone --depth 1 --branch v<版本> …`，或在已有克隆里 `git fetch --depth 1 origin tag v<版本>`。

### 编译并运行 demo 与一个示例

要求：CMake 与 C++20 编译器（示例用到 C++20；Wrapper 本身只要 C++17）。CMake 的最低版本以 `CMakeLists.txt` 的声明为准（3.20），本版实际验证过的版本见下表。

**Linux 另需**：运行库依赖系统的 libX11、libXext、libXrandr、libGL 与 libstdc++（Debian / Ubuntu 上常见包名 `libx11-6 libxext6 libxrandr2 libgl1`；服务器版默认没有 X11 与 GL 运行库）。程序要连图形会话，没有桌面时在命令前加 `xvfb-run -a`（Go / Rust 的 `./build.sh` 会跑测试，同样需要显示服务器）。

在仓库根目录，Windows（PowerShell；导出自检从干净的 `git clone` 原样执行这组命令，程序启动并正常运行）：

```powershell
cmake -S . -B build "-DKUI_C_ROOT=$PWD" -DKUI_CPP_BUILD_NATIVE_COMPAT_EXAMPLES=ON
cmake --build build --config Release --target kui_cpp_quickstart_02_window kui_cpp_html_01_box_model
Copy-Item -Recurse examples\assets build\Release\assets
.\build\Release\kui_cpp_quickstart_02_window.exe
.\build\Release\kui_cpp_html_01_box_model.exe
```

Linux / macOS（bash；macOS 命令相同。3.62.0 导出后在真实 `git clone --depth 1` 里照这组命令原样执行过：Linux x64（Debian 12.15，Xvfb）构建并启动通过；macOS arm64（macOS 15.7.2）构建通过、程序找得到 clone 里的运行库，并在 clone 里运行了不开窗口的快速示例，**没有启动带窗口的程序**（构建用的 Mac 是共用设备））：

```bash
cmake -S . -B build "-DKUI_C_ROOT=$PWD" -DKUI_CPP_BUILD_NATIVE_COMPAT_EXAMPLES=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --target kui_cpp_quickstart_02_window kui_cpp_html_01_box_model
cp -R examples/assets build/assets
./build/kui_cpp_quickstart_02_window
./build/kui_cpp_html_01_box_model
```

示例从可执行文件旁的 `assets/` 读页面与共享样式（`GUIDE.md` 同一规则），所以上面的命令在运行前把 `examples/assets` 整个复制到了程序旁边。

本版实际验证过的工具链：

| 平台 | 系统 | CMake 与 C / C++ 编译器 | Go | Rust |
|---|---|---|---|---|
| Windows x64 | Windows 10 | CMake 3.31.6、MSVC 19.43（Visual Studio 2022）；Go 的 cgo 用 LLVM clang 22.1.6 | 1.26.7 | 1.98.0 |
| Linux x64 | Debian 12.15（Xvfb） | CMake 4.4.0、gcc 12.2.0 | 1.26.7 | 1.98.0 |
| macOS arm64 | macOS 15.7.2 | CMake 4.0.2、Apple clang 17.0.0 | 1.26.7 | 1.98.0 |

`-DKUI_CPP_BUILD_NATIVE_COMPAT_EXAMPLES=ON` 打开 232 个示例（配置时报告 `kui_cpp: 189 native example sources use the C ABI facade`，顶层应用、API 巡览与 11 个快速示例各另报一行），不加则只有测试。运行库：Windows 由 `kui_c_copy_runtime_dlls` 复制到程序旁边；Linux / macOS 的程序带指向本仓库 `runtime/<平台>/lib` 的绝对 RPATH，在 clone 里直接运行（clone 挪走后失效；分发时把库放到程序旁边并设相对 RPATH）。素材：上面的快速示例（`kui_cpp_quickstart_*`）与原生示例按「可执行文件所在目录」找 `assets/`（页面、共享样式、图片、媒体，`GUIDE.md` 同一规则），所以命令里在运行前把 `examples/assets` 整个复制到了程序旁边：Windows `Copy-Item -Recurse examples\assets build\Release\assets`，Linux / macOS `cp -R examples/assets build/assets`。

### 在你的工程里使用

```cmake
set(KUI_C_ROOT "<本仓库目录>" CACHE PATH "KUI C ABI root")
add_subdirectory(<本仓库目录> kui_cpp)
target_link_libraries(my_app PRIVATE kui_cpp)
```

或者 `find_package(KuiC 3 CONFIG REQUIRED)`（`-DKuiC_DIR=<本仓库目录>/cmake`）加 `target_link_libraries(my_app PRIVATE KuiC::Cpp)`、
`kui_c_copy_runtime_dlls(my_app)`。`cmake/KuiCConfig.cmake` 由 Wrapper 包里的同名文件生成，只把前缀换成 `runtime/<平台>/`、头文件目录换成
`c/include/` 与 `include/`。`GUIDE.md` 原样取自 Wrapper 包：其中的 `cpp_wrapper/` 对应本仓库根目录，「包根目录」的 `bin/`、`lib/` 对应
`runtime/<平台>/`。

### runtime/ 里有什么

| 目录 | 文件 | 大小 |
|---|---:|---:|
| `runtime/windows-x64/` | 18 | 168.4 MiB |
| `runtime/linux-x64/` | 17 | 230.7 MiB |
| `runtime/macos-arm64/` | 17 | 83.3 MiB |

内容取自 Wrapper 包的 `bin/`（与 C 包相同，另有 hello 扩展 `kui_ext_hello`）与 `lib/`。它们与 Release 上同平台 SDK 包里的那份逐字节相同、相对位置不变（Linux / macOS 的 RPATH 依赖这个相对位置）。

### Release 上有什么

每个版本的 [kui Release](https://github.com/kui-engine/kui/releases/tag/v3.62.0) 上有三类东西：

1. **SDK 包** `kui-<语言>-sdk-<版本>-<平台>.zip`：就是对应源码仓库在一个平台上的打包（`runtime/<平台>/` 在包里是 `bin/`、`lib/`，Go / Rust 是 `native/`），不带预编译示例程序；不想 `git clone` 时下载它。
2. **预编译示例包** `kui-<语言>-examples-<版本>-<平台>.zip`：示例程序加运行库，解压后进 `bin/` 直接运行，不需要编译器。
3. **校验和** `SHA256SUMS.txt`（只列上面两类包）与 FFmpeg 对应源码。

| 包 | 内容 | Windows x64 | Linux x64 | macOS arm64 |
|---|---|---|---|---|
| `kui-cpp-wrapper-sdk` | SDK（= 源码仓库的单平台打包） | [zip](https://github.com/kui-engine/kui/releases/download/v3.62.0/kui-cpp-wrapper-sdk-3.62.0-windows-x64.zip) | [zip](https://github.com/kui-engine/kui/releases/download/v3.62.0/kui-cpp-wrapper-sdk-3.62.0-linux-x64.zip) | [zip](https://github.com/kui-engine/kui/releases/download/v3.62.0/kui-cpp-wrapper-sdk-3.62.0-macos-arm64.zip) |
| `kui-cpp-wrapper-examples` | 预编译示例（解压即运行） | [zip](https://github.com/kui-engine/kui/releases/download/v3.62.0/kui-cpp-wrapper-examples-3.62.0-windows-x64.zip) | [zip](https://github.com/kui-engine/kui/releases/download/v3.62.0/kui-cpp-wrapper-examples-3.62.0-linux-x64.zip) | [zip](https://github.com/kui-engine/kui/releases/download/v3.62.0/kui-cpp-wrapper-examples-3.62.0-macos-arm64.zip) |

### 平台

| 平台 | 状态 | 发布前实际做过的检查 |
|---|---|---|
| Windows x64 | 功能最全 | 4 个 SDK 包解压后用包里的源码重新构建全部示例，C 与 C++ Wrapper 两个包另在包外用 MSVC 和 clang-cl 编译使用方程序（`/MD`、`/MDd`、`/MTd`）；4 个预编译示例包的程序逐个启动，全部通过：C 233 个、C++ Wrapper 232 个、Go 233 个、Rust 233 个。导出后另在四个仓库的真实 `git clone` 里按 README 的命令构建并启动（含零参数 `build.ps1`） |
| Linux x64 | 接口与 Windows 相同，部分平台能力有差异 | 4 个 SDK 包用包里的源码重新构建全部通过；预编译示例包的程序在 Xvfb 下逐个启动，全部通过：C 233 个、C++ Wrapper 232 个、Go 233 个、Rust 233 个，托盘示例也在内，没有跳过任何程序。导出后另在四个仓库的真实 `git clone` 里按 README 的命令构建并在 Xvfb 下启动（含零参数 `./build.sh`） |
| macOS arm64 | 接口与 Windows 相同，部分平台能力有差异 | 4 个 SDK 包用包里的源码重新构建全部通过（C 11 + 222 个示例、C++ Wrapper 232 个示例与测试、Go / Rust 各 11 + 222 个示例）；预编译示例包核对了文件清单、运行库与 SDK 包逐字节相同、依赖与 RPATH，并运行了不开窗口的程序（C 6 个、C++ Wrapper 1 个）。导出后另在四个仓库的真实 `git clone` 里按 README 的命令构建（含零参数 `./build.sh`），程序找得到 clone 里的运行库，并运行了不开窗口的快速示例。**带窗口的程序没有在 macOS 上启动**（构建用的 Mac 是共用设备） |

三个平台都只带 Release 运行库、不带调试符号；你的 Debug 构建同样链接它（C ABI 不跨边界传 CRT 对象）。平台能力并非完全对称，已知差异见 `docs/known_issues.md`。

### 下载后无法运行

预编译程序与运行库暂未签名：

- **Windows**：从浏览器下载的 zip 解压后，SmartScreen 提示「Windows 已保护你的电脑」时点「更多信息」→「仍要运行」；也可以在 PowerShell 里对解压目录执行 `Get-ChildItem -Recurse <解压目录> | Unblock-File` 一次性解除。`git clone` 得到的文件不带「来自网络」标记，不会被 SmartScreen 拦。
- **macOS**：从浏览器下载的 zip 解压后会被 Gatekeeper 拦下，执行 `xattr -dr com.apple.quarantine <解压目录>`。
- **Linux**：用不保留权限的工具解压时，对 `bin/` 下的程序执行 `chmod +x`（`git clone` 会保留运行库的可执行位）。

### 许可证与第三方组件

MIT，见 `LICENSE`（版权方 Alloy）。

KUI 本体是 MIT。视频插件 `kui_media_video` 以独立动态库方式加载 FFmpeg（LGPL-3.0-or-later，LGPL 构建，没有 `--enable-gpl` / `--enable-nonfree`）；不需要视频时不部署 `kui_media_video` 与 FFmpeg 库即可，音频插件不用 FFmpeg。仓库的 `runtime/<平台>/` 与每个包里，FFmpeg 库旁都有 `LICENSE.FFmpeg.txt`（LGPLv3）与 `LICENSE.FFmpeg.GPLv3.txt`，其余第三方组件均为宽松许可证，详见 `THIRD_PARTY_NOTICES.md`。

**随二进制分发的 FFmpeg 库的对应源码**作为 [kui 的 Release](https://github.com/kui-engine/kui/releases/tag/v3.62.0) 附件提供，校验值见 `FFMPEG_SOURCE_SHA256SUMS.txt`：

- Windows x64 / Linux x64（BtbN 构建 `autobuild-2026-10-31-12-59`，FFmpeg `n9.0.2-39-g7adfbe40dc`）：`ffmpeg-7adfbe40dcde598f93a6963d2f7b22cd75202ccc.tar.gz`（FFmpeg 提交 `7adfbe40dcde598f93a6963d2f7b22cd75202ccc` 的源码）与 `FFmpeg-Builds-autobuild-2026-10-31-12-59.tar.gz`（该构建的脚本）；
- macOS arm64（官方发布包源码构建）：`ffmpeg-9.0.2.tar.xz` 与签名 `ffmpeg-9.0.2.tar.xz.asc`。

上游地址：<https://github.com/FFmpeg/FFmpeg/tree/7adfbe40dcde598f93a6963d2f7b22cd75202ccc>、<https://github.com/BtbN/FFmpeg-Builds/tree/autobuild-2026-10-31-12-59>、<https://ffmpeg.org/releases/ffmpeg-9.0.2.tar.xz>。
