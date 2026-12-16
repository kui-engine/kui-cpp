# CSS Feature Demo

十二组常用 CSS 特性在 KUI 里的样子，一次看一组；宿主负责切换、读回计算样式和几处交互。

- **怎么操作**：左侧按钮或底部 Previous / Next 切换组（到头时按钮禁用）；「Transitions and animations」组里点「Play transitions」让三个过渡跑到新值、再点跑回去，
  点「Pause animations」暂停 / 继续四个动画；「Units and functions」组拖滑块（或聚焦后按方向键）改容器宽度；右上角按钮切明暗主题。
- **看哪里**：中间是当前组的演示，每块下面一行等宽字是用到的 CSS；底部状态行是「第几组 / 共几组 · 组名」；最下面的读回区是宿主用 getComputedStyle 现读的
  这一组两个元素的计算值（读哪两个写在页面里每个 section 的 `data-probes` 上），滑块拖动时 `calc()` / `clamp()` 的宽度跟着变。
- **十二组**：选择器（属性、组合、结构、`:not` / `:is` / `:has` / `:empty`、伪元素）、盒模型、定位（含 sticky、z-index）、文字、背景与边框、Flexbox、Grid（含命名区域）、
  视觉效果（滤镜、clip-path、mask-image、backdrop-filter）、变换（含 3D）、过渡与动画、颜色（hex / rgb / hsl / hwb / lab / oklch / color-mix）、单位与函数（calc / clamp / min、aspect-ratio、em、@media / @supports）。
  多栏、subgrid、容器查询这类桌面 GUI 里少用的特性不演示（见 `docs/adr/ADR-001-out-of-scope-features.md`）。
- **文件**：`page.html` 是各语言共用的页面（共享样式 `../../_shared/kui-example.css`），`main.cpp` 是 C++ 母版；C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/css_feature_demo/`，C++ Wrapper 与母版同源编译。
- **与 Chrome 的对照**：每组都在 Chrome 里打开同一页面截图比过；文字宽度与换行位置的像素差不算问题。已知差异与绕法：
  - 「Positioning」的 relative 标签外面多包了一层 `<div>`：grid 项 → 纵向 flex → `position: relative` 的盒子里，如果绝对定位元素前面有行内内容，KUI 把它的 `right` 算错（跑到盒子左边）。
  - 「Text」的两条 `text-align` 用 `display: block`：纵向 flex 里 `display: inline-block` 的项被拉满之后，KUI 不按 `text-align` 摆文字。
