# Font Awesome Showcase

图标字体就是普通的 `@font-face` + `::before` 伪元素：页面原样引用 Font Awesome Free 6.5.1 的 `css/all.min.css`，CSS 再用 `url(../webfonts/fa-*.ttf)` 声明 Solid / Regular / Brands 三套字体。

- **怎么操作**：在搜索框里输入图标名过滤；Solid / Regular / Brands 切风格（Regular 只显示有空心字形的图标）；滑块改图标字号；点一个图标看详情，「Copy class」把类名复制到系统剪贴板；右上按钮切明暗主题。
- **看哪里**：工具栏右边是「显示几个 / 共几个」；右边「Details」是选中图标的名字、类名、码位（U+XXXX）与它有哪些风格，复制后显示从剪贴板读回的文字。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`css/all.min.css` 与 `webfonts/*.ttf`（页面旁素材，运行期与页面一起放在 `assets/apps/font_awesome_showcase/` 下、保持相对路径），
  `main.cpp`（C++ 母版）；C / Go / Rust 入口在 `examples/{c,go,rust}/apps/font_awesome_showcase/`，C++ Wrapper 与母版同源编译。
- **许可**：Font Awesome Free（https://fontawesome.com/license/free）——图标 CC BY 4.0、字体 SIL OFL 1.1、代码 MIT，原文件头保留了版权与许可说明，未做修改。只带了 TTF（woff2 与 v4 兼容字体没带，CSS 里对应的 `url()` 找不到时退到 TTF）。
