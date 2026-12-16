# Themed Select

`<select>` 的下拉弹层怎么跟着主题走：弹层按 select 的计算样式取字体与配色，`--kui-popup-*` 自定义属性像普通 CSS 变量一样继承，写在 body 上就能给所有上了色的下拉换肤。

- **怎么操作**：右上按钮切明暗主题（暗色是 Catppuccin Mocha、亮色是 Latte 的弹层配色），再打开 Planet 下拉看弹层；「Selected row color」在 body 上内联覆盖 `--kui-popup-selected-fg`
  （Theme default 删掉内联），「Font size」给 Planet 下拉写 `font-size`（弹层行高 = max(28, 字号 + 14)）；最下面没上色的下拉保持经典浅色弹层。下拉都能用鼠标或键盘（方向键、回车）操作。
- **看哪里**：「Read back」是宿主读回的 Planet 当前值与计算样式（背景、文字色、字号、弹层行高、body 上的内联覆盖），「change events」是两个下拉的 change 事件（最近 5 条）。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版）；C / Go / Rust 入口在 `examples/{c,go,rust}/apps/themed_select/`，C++ Wrapper 与母版同源编译。
- **说明**：下拉弹层是引擎的独立顶层窗口，弹层配色靠人工打开确认（自动用例断言选中值、change 事件与 select 自身的计算色）。`getComputedStyle` 读不到自定义属性，读回区显示的是 body 上的内联覆盖。
