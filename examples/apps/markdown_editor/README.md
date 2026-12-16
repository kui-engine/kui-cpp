# Markdown Editor

左边写 Markdown、右边实时预览；转换写在页面的 Lua 里（各语言共用一份），宿主只管文件与状态。

- **怎么操作**：在左边打字，右边的预览跟着变；New 清空、Sample 换回样例、Open 从磁盘重读 notes.md、Save 写回；右上角按钮切明暗主题。
  预览里的链接点了不跳转（只是演示）。
- **看哪里**：工具栏右边是文件路径与状态（Not saved yet / Saved / Modified，文件不在时是「notes.md not found」）；最下面是字数 · 字符数 · 行数。
- **文件**：工作文件夹是环境变量 `KUI_EXAMPLE_START_DIR` 指的目录，没设时是系统临时目录下的 `kui_markdown_editor`；里面的 `notes.md` 启动时有就打开，没有就放样例（不自动保存）。
- **支持的 Markdown**：`#` / `##` / `###` 标题，段落（相邻的行连成一段），`-` / `*` 无序列表，`1.` 有序列表，```` ``` ```` 代码块（可带语言名，进 `class="language-…"`），
  `>` 引用，`---` 分隔线；行内 `` `代码` ``、`**粗体**`、`*斜体*`、`[文字](链接)`。编辑器里的文字先转义再套标签，打进去的 `<tag>` 原样显示。没有语法高亮。
- **分工**：Markdown → HTML 的转换在 `page.html` 底部的 Lua 里，textarea 每次 `input` 都重画预览；宿主从代码里换了编辑器内容（Open / New / Sample）之后派发一个 `input` 事件，
  预览就和用户打字时一样重画。C++ 母版自己建脚本引擎执行页面脚本，C / Go / Rust 的运行器对每个示例都这样做。
- **文件**：`page.html` 是各语言共用的页面（共享样式 `../../_shared/kui-example.css`），`main.cpp` 是 C++ 母版；C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/markdown_editor/`，C++ Wrapper 与母版同源编译。
