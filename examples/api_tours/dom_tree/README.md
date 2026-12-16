# KUI API — DOM tree

API 巡览：宿主侧的 DOM 树操作——查找、遍历、建元素与挪动、删除、属性、HTML 与文字，按 C ABI 冻结导出逐个调用并自检。

- **演示的 API**：五个面板——
  Document lookups（`root` / `head` / `body`、`get_element_by_id`、`query_selector(_all)`、`get_elements_by_class_name`、
  `get_elements_by_tag_name`、`element_from_point`）；Traversal（`parent`、`next_sibling` / `previous_sibling`、`first_child` /
  `last_child`、`closest`、`matches`）；Create & insert（`create_element`、`append_child`、`insert_before`、`clone`、`replace_child`）；
  Remove, attributes & handles（`remove`、`remove_child`、`set/get/has/remove_attribute`、`retain`）；HTML & text（`set_inner_html`、
  `get_inner_html`、`get_outer_html`、`insert_adjacent_html`、`append_text`、`set/get_text_content`）。
  面板上的 API 名是 C ABI 的写法，C++ / Go / Rust 用各自的拼法调同一组调用。
- **怎么运行与操作**：打开后宿主把每个调用跑一遍、按文档核对，`#tour-result` 变成 `PASS 46/46`。面板按钮手动重复这些调用：
  Count chips、Hit-test target、Root / head / body 查找；Previous / Next 移动高亮项，Parent / closest / matches 读它的上下文；
  Append item、Insert first、Clone seed、Replace first 建树；Remove last、Remove first child、Toggle data-flag（设置时盒子变琥珀色）、
  Retain handle 删改与多持引用；Reset inner HTML、Insert around、Append text、Show outer HTML 改读 HTML 与文字。右上角主题按钮切明暗。
- **看哪里**：`#tour-result`、各面板的沙盒与读数行、页底 Self-check log（`#tour-log`）。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）、`main.cpp`（C++ 母版，include
  `../../native/common/tour_runtime.h`，原生 C++ `kui_api_dom_tree` 与 C++ Wrapper `kui_cpp_api_dom_tree` 同源编译）；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/dom_tree/`；用例 `tests/example_ports/cases/kui_api_dom_tree.json`（五路同一份）。
- **已知差异**：原生 C++ 没有 skip 的检查，两边检查完全相同；差异由 `tour_runtime.h` 抹平：元素集合（`queryAll` /
  `elementsByClassName` / `elementsByTagName`）、克隆（`cloneElement`）、追加文字（`appendText`）、`<select>` 选中序号
  （`controlSelectedIndex` / `hasSelectedIndex`）、多拿一次引用（`retainRelease`：Wrapper 经 C 句柄，原生多持一个 `RefPtr` 再放掉）。
  原生没有 C ABI 的句柄引用，`doc.retain` / `el.retain` 核「多持一个 RefPtr 再放掉、对象仍可用」；原生没有 `Element::selectedIndex`，
  `el.form-not-supported` 核「不是 `<select>`」。`insertBefore` / `replaceChild` / `removeChild` 原生返回 Node、Wrapper 返回 Element，
  只按指针比较。
