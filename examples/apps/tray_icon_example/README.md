# Tray Icon Example

系统托盘图标：提示文字、右键菜单、气泡通知、四种托盘事件，关窗口第一次缩到托盘。

- **怎么操作**：单击托盘图标显示 / 隐藏窗口，双击或点气泡把窗口叫回来并聚焦，右键弹出菜单（Show / Hide Window、三种气泡、About…、Quit）。
  页面上「Cycle tooltip」在三种提示文字间循环，「Hide icon」隐藏 / 显示托盘图标，「Hide to tray」把窗口藏到托盘；
  「Tray events」卡片的四个按钮调 `TrayIcon::simulate*`，走与真实托盘点击同一个处理函数（没有托盘、或不想去点托盘时看效果用）；
  右边「Tray menu」是与托盘右键菜单同一张命令表生成的按钮。第一次关闭窗口（标题栏的 X、Alt+F4、任务栏）缩到托盘并弹「Still running」气泡，之后再关或菜单 Quit 才退出。
- **看哪里**：「Tray icon」卡片现读 `isActive` / `isVisible`（托盘）与窗口 `isVisible`；四个计数器各记一种托盘事件；事件日志最新在上、最多 10 条，每条带本地时间。
  窗口可见时托盘事件另弹一个应用内 Toast（左下角）。
- **文件**：`page.html` 是各语言共用的页面（共享样式 `../../_shared/kui-example.css`），`main.cpp` 是 C++ 母版；C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/tray_icon_example/`，
  各自装托盘、建菜单、处理事件（不再由共享运行器代劳）；C++ Wrapper 与母版同源编译。
- **平台**：Windows 用 `Shell_NotifyIconW`；macOS 用 `NSStatusItem`；Linux 在会话总线有 `org.kde.StatusNotifierWatcher` 时注册 StatusNotifierItem、
  否则有 XEmbed 托盘管理器时停靠图标窗口，两者都没有时 `create()` 返回 false——页面写「No — this desktop has no system tray」，托盘相关按钮禁用，示例照常运行。
  气泡通知在 Windows 10 以后进操作中心，时长由系统决定。自动化验证只在 Windows 上跑；macOS / Linux 的托盘交互需要人工核对。
