# Evergreen UI Showcase

用 HTML + CSS + Lua 在 KUI 上复刻 [Evergreen](https://evergreen.segment.com) 设计系统的组件画廊：一整页按组件分节，样式来自页面旁的设计令牌与组件样式表，交互全在页面的 Lua 里。

- **只有亮色（本类示例里的例外）**：Evergreen 本身只有亮色主题，页面固定 `<html data-theme="light">`，没有明暗切换按钮；外壳（标题区）用共享样式 `../../_shared/kui-example.css` 的亮色，
  组件区用 Evergreen 自己的颜色。截图只取亮色。
- **怎么操作**：滚动浏览各节。能动的有：Switch 开关、Tab 切换面板、Dialog（Open Dialog / Delete Item 打开模态框，点遮罩、✕、Cancel、确认按钮关闭）、Tag Input（输入后回车加一个标签、点 ✕ 删）、
  Group 分段控件、Side Sheet（右侧抽屉）、Pagination（下面一张）、Tooltip（下面一条）、Toast / Alert / 文件卡片 / Corner Dialog / 静态对话框预览的关闭按钮、Menu 的选中项、Popover 的显隐。
- **Pagination**：120 张发票，每页 10 行，表格按页渲染；页码超过 7 个时折叠成「1 … 4 5 6 … 12」，Prev / Next 在第一页 / 最后一页禁用，下面写「Showing 41-50 of 120 results」。
- **Tooltip**：Top / Right / Bottom / Left 四个按钮，鼠标移上去或用 Tab 聚焦时在对应方位显示提示，移开、失焦或按 Esc 隐藏。
- **静态预览**：Dialog、Corner Dialog、Side Sheet、Popover 节里那块常驻的样子是组件的静态预览（便于一眼看到外观），不是打开状态。

## 组件与实际状态

| 分类 | 组件 | 状态 |
|------|------|------|
| 排版 | Heading、Text、Paragraph、Link、Code | 静态样式 |
| 颜色 / 布局 | 调色板、Elevation、Pane、Card | 静态样式 |
| 按钮 | Button（3 种外观 × 4 种意图 × 3 种尺寸、禁用、加载中） | 静态样式（按钮可点，无业务行为） |
| 表单 | TextInput、Textarea、Select、FormField、Checkbox、Radio | 原生控件可用；校验提示是静态示意 |
| 表单 | Switch | 可交互（点击切换） |
| 反馈 | Alert、InlineAlert、Badge、Pill、Avatar、Spinner、StatusIndicator、Pulsar | 静态样式；Alert 可关闭 |
| 导航 | Tab | 可交互 |
| 导航 | Menu | 可选中；不是弹出菜单 |
| 导航 | Pagination | 可交互（真分页） |
| 数据 | Table | 静态样式（分页一节里是按页渲染的表） |
| 叠加 | Dialog、Side Sheet | 可交互（按钮打开、多种方式关闭） |
| 叠加 | Corner Dialog、Popover | 静态预览，可关闭 / 显隐 |
| 叠加 | Tooltip | 可交互（悬停 / 聚焦，四个方位） |
| 通知 | Toaster、Toast | 静态样式，可关闭；没有定时弹出 |
| 输入 | SearchInput、TagInput、FileUploader | TagInput 可增删；SearchInput 不过滤；FileUploader 的拖放区是外观（不选文件），已上传文件卡片可删 |
| 其它 | Group / Segmented Control、Empty State | Group 可交互；Empty State 静态 |

## 文件

- `page.html`：各语言共用的页面，底部 `<script type="text/lua">` 是全部组件行为；`framework/css/evergreen-tokens.css`（设计令牌）与 `framework/css/evergreen-components.css`（组件样式，`eg-` 前缀 + BEM）
  是页面旁素材，运行时与页面一起部署到 `assets/apps/evergreen_ui/`。
- `main.cpp`：C++ 母版，只建脚本引擎、绑定文档、执行页面脚本；C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/evergreen_ui/`（运行器做同样的事），C++ Wrapper 与母版同源编译。
- 别处用这套样式：在页面里引用这两个 CSS 即可（`<link rel="stylesheet" href="framework/css/evergreen-tokens.css">` 与 `evergreen-components.css`），覆盖 `--eg-*` 自定义属性可以换品牌色。
- 历史设计文档与对照截图脚本在 `tools/evergreen_capture/`（文档在其 `docs/` 下，记录的是早期实现时的状态）。

与 `native/component/04_tooltip_comp`、`06_pagination` 的分工：那两个演示 KUI 自带的组件 API；这里是一个设计系统用纯 HTML / CSS / Lua 实现同类组件的样子。

**平台**：Windows 实测；页面与宿主不含平台相关代码。
