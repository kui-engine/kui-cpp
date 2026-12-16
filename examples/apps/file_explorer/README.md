# File Explorer

浏览真实的文件系统：地址栏、上一级、刷新、快捷位置、显示隐藏文件、所选项的大小 / 修改时间 / 属性；读不了的文件夹按原因显示，不会显示成空文件夹。

- **怎么操作**：单击一行选中，底栏显示名字、类型、大小、修改时间与属性；双击文件夹（或选中后按 Open）进入，Up 回上一级，Refresh 重读当前文件夹（选中项按名字保留）。
  地址栏输入路径按 Enter 或 Go：可以是绝对路径，也可以是相对当前文件夹的路径，`/` 与 `\` 都行，末尾多余的分隔符会去掉。勾「Hidden files」显示隐藏文件。
  左边 Places 点一下直达；右上角按钮切明暗主题。文件只看详情，不会调用别的程序打开。
- **看哪里**：列表文件夹在前、名字按字母不分大小写排序；底栏右边是「N folders · M files」，隐藏了几个、超过 500 项只显示前 500 项也写在这里。
  读不了的文件夹显示红色提示与路径：Folder not found（不存在）、Not a folder（是个文件）、Access denied（没有权限，例如 Windows Home 下的 `Application Data`）、Cannot read this folder（其它原因）。
- **起始文件夹与快捷位置**：起始是环境变量 `KUI_EXAMPLE_START_DIR` 指的文件夹，没设时是 Home。Places 依次是 Start folder（只在设了环境变量时）、Home、Desktop、Documents、Temp、Root（起始文件夹所在盘的根），
  不存在的不列。Desktop / Documents 取 Home 下的同名文件夹——Windows 上被 OneDrive 等重定向到别处时不准（没有调用系统的已知文件夹接口，四种语言保持同一种取法）。
- **四种语言同一套规则**：C ABI 没有文件系统接口，C++ 用 `std::filesystem`，C 用 Win32（`FindFirstFileW` / `GetFileAttributesExW`）或 POSIX（`opendir` / `stat`），Go 用 `os`，Rust 用 `std::fs`。
  为了同一份用例在四种语言里都成立，路径的规范化、排序（只折叠 A～Z）、跟随链接的类型判断、隐藏（`.` 开头，Windows 另加隐藏属性）、大小（整数算一位小数）、本地时间、
  按操作系统错误码分类的错误文字都写成同一套（`main.cpp` 文件头逐条写明）。
- **与 `native/showcase/03_file_browser` 的分工**：那边是虚拟文件树（后退 / 前进历史、收藏、网格 / 列表、过滤、键盘）；这里只做真实文件系统才有的东西。
- **文件**：`page.html` 是各语言共用的页面（共享样式 `../../_shared/kui-example.css`，页面没有脚本），`main.cpp` 是 C++ 母版；C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/file_explorer/`，
  C++ Wrapper 与母版同源编译。
- **平台**：Windows 实测；Linux / macOS 的路径与错误码分支已写好但未实机运行，Desktop / Documents 在没有这两个文件夹的系统上不列出来。
