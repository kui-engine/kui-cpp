# Hello World

KUI 窗口应用的起点：一张 HTML 页面加几行宿主逻辑，点按钮计数、计数换色、切明暗主题。

- **怎么操作**：点「Click me」（或 Tab 聚焦后按 Enter / 空格）计数加一；到 5 次计数变暖色、到 10 次变完成色；「Reset」回到 0；右上角按钮切明暗主题。
- **看哪里**：大号数字是计数，下面一行是「点了几次」，最下面一行是「下一次换色还差几次」。宿主只切换计数元素的类（`warm` / `done`），颜色来自共享样式的主题色。
- **文件**：`page.html` 是各语言共用的页面（共享样式 `../../_shared/kui-example.css`），`main.cpp` 是 C++ 母版；C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/hello_world/`，C++ Wrapper 与母版同源编译。
- **与 quickstart 的分工**：各 SDK 的 quickstart `hello_world` 是该语言最小的 API 调用（不开窗口也能跑）；本示例是有窗口、有页面、有交互的最小应用。
