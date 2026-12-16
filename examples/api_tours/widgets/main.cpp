// API 巡览：原生控件——ListView、TreeView、VirtualList（examples/api_tours/widgets）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/widgets/。
// 宿主把两个 ListView（单选、多选）、一棵多选 TreeView 和一个 VirtualList 挂进页面，每个选择 / 展开 / 滚动 / 数据方法调一次，
// 核对读回的状态（选中集、焦点、节点与可见行数、渲染范围），#tour-result 变成「PASS n/n」；面板按钮手动重复这些调用并把状态写进读数框。
//
// 这份源码同时编成原生 C++（kui_api_widgets）与 C++ Wrapper（kui_cpp_api_widgets）。差异在本文件里抹平（只有这个巡览用）：
//   * ListView 的渲染范围：Wrapper 的 ListView 直接读，原生在它的 virtualList() 上（lv_state）；
//   * TreeView::setNode 是 Wrapper 的；原生 TreeView::node() 是可写引用，改 text / icon / disabled，与 C ABI 的
//     kui_tree_view_set_node 同语义（set_node）；
//   * 越界节点：Wrapper 报 KUI_ERR_NOT_FOUND（node() 抛 kui::Error、kui_tree_view_get_node_child 经 C 句柄读）；原生 TreeView::node()
//     不检查下标，所以 tree.get_node-missing 在原生侧记 skip，tree.get_node_child 改核子节点个数。
#include <kui/kui.h>
#ifndef KUI_CPP_WRAPPER
#include <kui/component/builtin_components.h>
#include <kui/component/list_view.h>
#include <kui/component/tree_view.h>
#include <kui/component/virtual_list.h>
#endif

#include <functional>
#include <memory>
#include <set>
#include <sstream>
#include <vector>

#include "../../native/common/tour_runtime.h"

namespace {

kui::Document* g_doc = nullptr;

using kui::tour::cat;
using kui::tour::check;
using kui::tour::finish;
using kui::tour::known;
using kui::tour::runGroup;
using kui::tour::skip;

// ---- Small readers ---------------------------------------------------------------------------

// "[a,b,c]" from an ascending index list.
template <typename Container>
std::string format_indices(const Container& values) {
    std::string out = "[";
    bool first = true;
    for (auto value : values) {
        out += cat(first ? "" : ",", value);
        first = false;
    }
    return out + "]";
}

// Number of elements in the document.
std::size_t element_count() { return kui::tour::queryAll(*g_doc, "*").size(); }

// textContent of the element with that id contains needle.
bool text_has(const char* id, const char* needle) {
    kui::Element* element = g_doc->getElementById(id);
    return element && element->textContent().find(needle) != std::string::npos;
}

void set_text(const char* id, const std::string& text) {
    if (kui::Element* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// ======================================================================================
// ---- ListView: selection modes, range selection, item count, scrolling --------------

constexpr unsigned LV_COUNT = 200;
constexpr float LV_ROW = 30.0f;
constexpr unsigned LV_OVERSCAN = 2;

kui::ListView* g_single = nullptr;   // process lifetime (never destroyed, like the C port)
kui::ListView* g_multi = nullptr;
int g_lv_generation = 0;             // refresh: appended to every row label once > 0
int g_lv_provided = 0;               // itemProvider calls
unsigned g_lv_count = LV_COUNT;

kui::ListViewItem list_item(unsigned index) {
    g_lv_provided++;
    kui::ListViewItem item;
    item.text = g_lv_generation > 0 ? cat("Row ", index, " r", g_lv_generation) : cat("Row ", index);
    return item;
}

// The ListView state (rendered range, totals): the Wrapper's ListView has the readers, the native one keeps them on its
// VirtualList.
struct ListState {
    unsigned visible_start = 0;
    unsigned visible_end = 0;
    unsigned total_items = 0;
    float total_height = 0;
    float item_height = 0;
};

ListState lv_state(const kui::ListView* list) {
    ListState state;
    if (!list) return state;
#ifdef KUI_CPP_WRAPPER
    const kui::ListView& view = *list;
#else
    const kui::VirtualList& view = list->virtualList();
#endif
    state.visible_start = view.visibleStart();
    state.visible_end = view.visibleEnd();
    state.total_items = view.totalItems();
    state.total_height = view.totalHeight();
    state.item_height = view.itemHeight();
    return state;
}

std::string lv_selected(const kui::ListView* list) { return format_indices(list->selectedIndices()); }

void show_list() {
    const ListState state = lv_state(g_multi);
    set_text("lv-single-sel", lv_selected(g_single));
    set_text("lv-multi-sel", lv_selected(g_multi));
    set_text("lv-focus", std::to_string(g_multi->focusedIndex()));
    set_text("lv-start", std::to_string(state.visible_start));
    set_text("lv-end", std::to_string(state.visible_end));
    set_text("lv-total", std::to_string(state.total_items));
}

kui::ListView* create_list(const char* id, kui::ListViewConfig::SelectionMode mode, const std::string& name) {
    kui::Element* container = g_doc->getElementById(id);
    if (!container) return nullptr;
    kui::ListViewConfig config;
    config.itemCount = LV_COUNT;
    config.itemHeight = LV_ROW;
    config.overscan = LV_OVERSCAN;
    config.selectionMode = mode;
    config.itemBg = "#ffffff";
    config.itemHoverBg = "#f1f5f9";
    config.itemSelectedBg = "#2563eb";
    config.itemTextColor = "#0f172a";
    config.itemSubColor = "#64748b";
    config.itemProvider = list_item;
    // Clicks and keyboard selection on either list.
    config.onSelect = [name](unsigned index) {
        set_text("lv-event", cat("on_select(", index, ") ", name));
        show_list();
    };
    config.onActivate = [name](unsigned index) { set_text("lv-event", cat("on_activate(", index, ") ", name)); };
    auto* list = new kui::ListView();
    list->setup(container, config);
    return list;
}

void check_list_view() {
    // Scroll unit round trip (the default, pixels) on both lists before the state check.
    g_single->setScrollUnit(kui::ScrollUnit::Pixel);
    g_multi->setScrollUnit(kui::ScrollUnit::Pixel);
    ListState state = lv_state(g_multi);
    check("list.create", g_single && g_multi && state.total_items == LV_COUNT && state.item_height == LV_ROW &&
                             state.total_height == 6000.0f && state.visible_start == 0 && state.visible_end > 0 &&
                             state.visible_end <= LV_COUNT && g_lv_provided > 0 && text_has("lv-multi", "Row 0") &&
                             g_multi->scrollUnit() == kui::ScrollUnit::Pixel &&
                             g_single->scrollUnit() == kui::ScrollUnit::Pixel,
          cat("total ", state.total_items, " row ", state.item_height, " height ", state.total_height, " rendered ",
              state.visible_start, "-", state.visible_end, " provided ", g_lv_provided));

    // Single selection: a second select replaces the first.
    g_single->select(2);
    g_single->select(4);
    std::string text = lv_selected(g_single);
    check("list.select-single", text == "[4]" && !g_single->isSelected(2) && g_single->isSelected(4) &&
                                    g_single->focusedIndex() == 4,
          cat("selected ", text, " focus ", g_single->focusedIndex()));

    // Multi selection: selections accumulate.
    g_multi->select(2);
    g_multi->select(4);
    text = lv_selected(g_multi);
    check("list.select-multi", text == "[2,4]" && g_multi->isSelected(2) && g_multi->isSelected(4) &&
                                   g_multi->focusedIndex() == 4,
          cat("selected ", text, " focus ", g_multi->focusedIndex()));

    // kui_c.h: select_range adds rows [start, end).
    g_multi->selectRange(6, 9);
    text = lv_selected(g_multi);
    check("list.select_range", text == "[2,4,6,7,8]" && !g_multi->isSelected(9),
          cat("selected ", text, ", isSelected(9) ", g_multi->isSelected(9)));

    g_multi->deselect(4);
    text = lv_selected(g_multi);
    check("list.deselect", text == "[2,6,7,8]" && !g_multi->isSelected(4), cat("selected ", text));

    // selectedIndices() asks for the count first (buf NULL), then fills.
    std::size_t count = g_multi->selectedIndices().size();
    check("list.get_selected-count", count == 4, cat("count ", count));

    g_single->clearSelection();
    g_multi->clearSelection();
    count = g_multi->selectedIndices().size();
    check("list.clear_selection", count == 0 && !g_multi->isSelected(2) && !g_single->isSelected(4),
          cat("count ", count));

    g_multi->scrollToIndex(100);
    state = lv_state(g_multi);
    check("list.scroll_to_index", state.visible_start <= 100 && state.visible_end > 100 && state.visible_start > 0,
          cat("rendered ", state.visible_start, "-", state.visible_end));

    g_multi->scrollToBottom();
    state = lv_state(g_multi);
    check("list.scroll_to_bottom", state.visible_end == LV_COUNT && state.visible_start > 100,
          cat("rendered ", state.visible_start, "-", state.visible_end));

    g_multi->scrollToTop();
    state = lv_state(g_multi);
    check("list.scroll_to_top", state.visible_start == 0, cat("rendered ", state.visible_start, "-", state.visible_end));

    // Shrinking the list drops selected rows that no longer exist.
    g_multi->select(10);
    g_multi->select(150);
    g_multi->setItemCount(100);
    state = lv_state(g_multi);
    text = lv_selected(g_multi);
    check("list.set_item_count", state.total_items == 100 && state.total_height == 3000.0f && text == "[10]",
          cat("total ", state.total_items, " height ", state.total_height, " selected ", text));
    g_multi->setItemCount(LV_COUNT);
    g_multi->clearSelection();

    // refresh re-asks the provider for the rows in view.
    const int before = g_lv_provided;
    g_lv_generation = 1;
    g_multi->refresh();
    g_single->refresh();
    check("list.refresh", g_lv_provided > before && text_has("lv-multi", "Row 0 r1") && text_has("lv-single", "Row 0 r1"),
          cat("provider calls ", before, " -> ", g_lv_provided));
}

// Panel buttons: the same calls on the visible lists.
void on_lv_select2() { g_single->select(2); g_multi->select(2); show_list(); }
void on_lv_select4() { g_single->select(4); g_multi->select(4); show_list(); }
void on_lv_range() { g_multi->selectRange(6, 9); show_list(); }
void on_lv_deselect() { g_single->deselect(2); g_multi->deselect(2); show_list(); }
void on_lv_clear() { g_single->clearSelection(); g_multi->clearSelection(); show_list(); }
void on_lv_goto() { g_single->scrollToIndex(100); g_multi->scrollToIndex(100); show_list(); }
void on_lv_top() { g_single->scrollToTop(); g_multi->scrollToTop(); show_list(); }
void on_lv_bottom() { g_single->scrollToBottom(); g_multi->scrollToBottom(); show_list(); }

void on_lv_count() {
    g_lv_count = g_lv_count == LV_COUNT ? 50u : LV_COUNT;
    g_single->setItemCount(g_lv_count);
    g_multi->setItemCount(g_lv_count);
    show_list();
}

void on_lv_refresh() {
    g_lv_generation++;
    g_single->refresh();
    g_multi->refresh();
    set_text("lv-event", cat("refresh r", g_lv_generation));
}

// ======================================================================================
// ---- TreeView: nodes, expand / collapse, multi selection, scrolling -------------------

// Node indices of the visible tree (added in this order):
//   0 src { 1 core { 2 types.h, 3 string.h }, 4 ui { 5 button.c, 6 list.c }, 7 main.c }
//   8 docs { 9 guide.md, 10 api.md }   11 README
enum { N_SRC, N_CORE, N_TYPES, N_STRING, N_UI, N_BUTTON, N_LIST, N_MAIN, N_DOCS, N_GUIDE, N_API, N_README, N_NODES };

kui::TreeView* g_tree = nullptr;          // process lifetime
kui::TreeView* g_scratch_tree = nullptr;
std::string g_tree_selection;             // last onSelectionChanged
int g_tree_selection_calls = 0;
long long g_tree_last_select = -1;
long long g_tree_last_toggle = -1;
int g_tree_last_expanded = -1;
bool g_readme_long = false;

unsigned tree_add(kui::TreeView* tree, int parent, const char* text, const char* icon = "") {
    return parent < 0 ? tree->addNode(text, icon) : tree->addChild(static_cast<unsigned>(parent), text, icon);
}

// The selected nodes, "[a,b]". In a single-select tree the native TreeView::selectedIndices() stays empty (it only tracks
// multi-select; the selected node is selectedIndex()), while the C ABI / Wrapper answers with that one node. The native side
// reads the single-select tree (the scratch tree) the way kui_tree_view_get_selected does (reported, see the work log).
std::string tree_selected(const kui::TreeView* tree) {
#ifndef KUI_CPP_WRAPPER
    if (tree == g_scratch_tree) {
        return tree->selectedIndex() >= 0 ? format_indices(std::vector<int>{tree->selectedIndex()}) : std::string("[]");
    }
#endif
    return format_indices(tree->selectedIndices());
}

int tree_expanded(const kui::TreeView* tree, unsigned index) {
    try {
        return tree->node(index).expanded ? 1 : 0;
    } catch (const std::exception&) {   // the Wrapper throws kui::Error for a missing node
        return -1;
    }
}

// Writes text / icon / disabled of a node (the Wrapper's TreeView::setNode; the native node() is a writable reference, the
// same fields the C ABI's kui_tree_view_set_node writes). Call refresh() to show the change.
void set_node(kui::TreeView* tree, unsigned index, const kui::TreeNodeData& data) {
#ifdef KUI_CPP_WRAPPER
    tree->setNode(index, data);
#else
    kui::TreeNodeData& node = tree->node(index);
    node.text = data.text;
    node.icon = data.icon;
    node.disabled = data.disabled;
#endif
}

float tree_scroll_top() {
    kui::Element* box = g_doc->getElementById("tree-box");
    return box ? box->scrollTop() : -1.0f;
}

void show_tree() {
    set_text("tree-sel", tree_selected(g_tree));
    set_text("tree-idx", std::to_string(g_tree->selectedIndex()));
    set_text("tree-rows", std::to_string(g_tree->visibleRowCount()));
    set_text("tree-nodes", std::to_string(g_tree->nodeCount()));
    set_text("tree-readme", g_tree->node(N_README).text);
    set_text("tree-scroll", cat(static_cast<int>(tree_scroll_top() + 0.5f)));
}

kui::TreeView* create_tree(const char* id, bool multi) {
    kui::Element* container = g_doc->getElementById(id);
    if (!container) return nullptr;
    auto* tree = new kui::TreeView();
    if (multi) {
        tree_add(tree, -1, "src");
        tree_add(tree, N_SRC, "core");
        tree_add(tree, N_CORE, "types.h");
        tree_add(tree, N_CORE, "string.h");
        tree_add(tree, N_SRC, "ui");
        tree_add(tree, N_UI, "button.c");
        tree_add(tree, N_UI, "list.c");
        tree_add(tree, N_SRC, "main.c");
        tree_add(tree, -1, "docs");
        tree_add(tree, N_DOCS, "guide.md");
        tree_add(tree, N_DOCS, "api.md");
        tree_add(tree, -1, "README");
    } else {
        // Scratch tree: 0 A { 2 C }, 1 B.
        tree_add(tree, -1, "A", "*");
        tree_add(tree, -1, "B", "*");
        tree_add(tree, 0, "C", "*");
    }
    kui::TreeViewConfig config;
    config.itemHeight = 26.0f;
    config.indentWidth = 16.0f;
    config.overscan = 2;
    config.itemBg = "#ffffff";
    config.itemHoverBg = "#f1f5f9";
    config.itemSelectedBg = "#16a34a";
    config.itemTextColor = "#0f172a";
    config.multiSelect = multi;
    if (multi) {   // the scratch tree reports nothing
        config.onSelect = [](unsigned index) {
            g_tree_last_select = index;
            set_text("tree-event", cat("on_select(", index, ")"));
            show_tree();
        };
        config.onToggle = [](unsigned index, bool expanded) {
            g_tree_last_toggle = index;
            g_tree_last_expanded = expanded ? 1 : 0;
            set_text("tree-event", cat("on_toggle(", index, ", ", expanded ? "expanded" : "collapsed", ")"));
            show_tree();
        };
        config.onSelectionChanged = [](const std::set<unsigned>& selected) {
            g_tree_selection_calls++;
            g_tree_selection = format_indices(selected);
        };
    }
    tree->setup(container, config);
    tree->setScrollUnit(kui::ScrollUnit::Pixel);   // the default, set explicitly
    return tree;
}

void check_tree_nodes() {
    const unsigned count = g_tree->nodeCount();
    check("tree.get_node_count", count == N_NODES, cat("count ", count));

    const kui::TreeNodeData root = g_tree->node(N_SRC);
    const kui::TreeNodeData core = g_tree->node(N_CORE);
    check("tree.get_node", root.parentIndex == -1 && root.children.size() == 3 && core.parentIndex == N_SRC &&
                               core.children.size() == 2 && !core.expanded && !core.disabled && core.text == "core",
          cat("root parent ", root.parentIndex, " children ", root.children.size(), "; core parent ", core.parentIndex,
              " children ", core.children.size(), " expanded ", core.expanded));

    // node().children lists the children in order. A third child of "core" does not exist: the Wrapper reports
    // KUI_ERR_NOT_FOUND for it (read through the C handle; no Wrapper method returns that status), natively core has
    // exactly two children.
    const kui::TreeNodeData src = g_tree->node(N_SRC);
    const unsigned child_a = core.children.size() > 0 ? core.children[0] : 99;
    const unsigned child_b = core.children.size() > 1 ? core.children[1] : 99;
    const unsigned child_c = src.children.size() > 2 ? src.children[2] : 99;
#ifdef KUI_CPP_WRAPPER
    uint32_t child_d = 99;
    const KuiStatus missing = kui_tree_view_get_node_child(g_tree->cHandle(), N_CORE, 2, &child_d);
    const bool no_third = missing == KUI_ERR_NOT_FOUND;
    const std::string third = cat("core[2] status ", missing);
#else
    const bool no_third = core.children.size() == 2;
    const std::string third = cat("core has ", core.children.size(), " children");
#endif
    check("tree.get_node_child", child_a == N_TYPES && child_b == N_STRING && child_c == N_MAIN && no_third,
          cat("children ", child_a, ",", child_b, "; src[2] ", child_c, "; ", third));

#ifdef KUI_CPP_WRAPPER
    KuiStatus missing_node = KUI_OK;
    try {
        (void)g_tree->node(N_NODES);
    } catch (const kui::Error& error) {
        missing_node = error.status();
    }
    check("tree.get_node-missing", missing_node == KUI_ERR_NOT_FOUND, cat("status ", missing_node));
#else
    skip("tree.get_node-missing", "the native TreeView::node() does not check the index");
#endif
}

void check_tree_expand() {
    unsigned rows = g_tree->visibleRowCount();
    check("tree.visible-collapsed", rows == 3, cat("rows ", rows));

    g_tree->expand(N_SRC);
    rows = g_tree->visibleRowCount();
    check("tree.expand", rows == 6 && tree_expanded(g_tree, N_SRC) == 1 && g_tree_last_toggle == N_SRC &&
                             g_tree_last_expanded == 1,
          cat("rows ", rows, " expanded ", tree_expanded(g_tree, N_SRC), " on_toggle(", g_tree_last_toggle, ",",
              g_tree_last_expanded, ")"));

    g_tree->expandAll();
    rows = g_tree->visibleRowCount();
    check("tree.expand_all", rows == N_NODES && tree_expanded(g_tree, N_UI) == 1, cat("rows ", rows));

    g_tree->collapse(N_CORE);
    rows = g_tree->visibleRowCount();
    check("tree.collapse", rows == 10 && tree_expanded(g_tree, N_CORE) == 0 && g_tree_last_toggle == N_CORE &&
                               g_tree_last_expanded == 0,
          cat("rows ", rows, " on_toggle(", g_tree_last_toggle, ",", g_tree_last_expanded, ")"));

    g_tree->toggle(N_CORE);
    rows = g_tree->visibleRowCount();
    g_tree->toggle(N_CORE);
    check("tree.toggle", rows == N_NODES && g_tree->visibleRowCount() == 10 && tree_expanded(g_tree, N_CORE) == 0,
          cat("rows after toggles ", rows, ", ", g_tree->visibleRowCount()));

    g_tree->collapseAll();
    rows = g_tree->visibleRowCount();
    check("tree.collapse_all", rows == 3 && tree_expanded(g_tree, N_SRC) == 0 && tree_expanded(g_tree, N_UI) == 0 &&
                                   tree_expanded(g_tree, N_DOCS) == 0,
          cat("rows ", rows));
}

void check_tree_selection() {
    g_tree->expandAll();
    g_tree->select(N_DOCS);
    std::string text = tree_selected(g_tree);
    check("tree.select", text == "[8]" && g_tree->selectedIndex() == N_DOCS && g_tree->isSelected(N_DOCS) &&
                             g_tree_last_select == N_DOCS && g_tree_selection == "[8]",
          cat("selected ", text, " index ", g_tree->selectedIndex(), " on_select ", g_tree_last_select,
              " on_selection_changed ", g_tree_selection));

    g_tree->toggleSelect(N_README);
    text = tree_selected(g_tree);
    check("tree.toggle_select-add", text == "[8,11]" && g_tree_selection == "[8,11]", cat("selected ", text));
    g_tree->toggleSelect(N_DOCS);
    text = tree_selected(g_tree);
    check("tree.toggle_select-remove", text == "[11]" && !g_tree->isSelected(N_DOCS), cat("selected ", text));

    // select sets the anchor; selectRange selects the visible rows from it to the target.
    g_tree->select(N_TYPES);
    g_tree->selectRange(N_BUTTON);
    text = tree_selected(g_tree);
    check("tree.select_range", text == "[2,3,4,5]" && g_tree->selectedIndex() == N_BUTTON,
          cat("selected ", text, " index ", g_tree->selectedIndex()));

    g_tree->selectAll();
    unsigned count = g_tree->selectionCount();
    check("tree.select_all", count == N_NODES && g_tree->isSelected(N_API), cat("count ", count));

    g_tree->clearSelection();
    count = g_tree->selectionCount();
    check("tree.clear_selection", count == 0 && g_tree->selectedIndex() == -1 && !g_tree->isSelected(N_TYPES) &&
                                      g_tree_selection == "[]",
          cat("count ", count, " index ", g_tree->selectedIndex()));
}

// The scratch tree (single selection): replacing selection, setNode, nodes added after setup.
void check_tree_scratch() {
    g_scratch_tree->select(0);
    g_scratch_tree->select(1);
    const std::string text = tree_selected(g_scratch_tree);
    check("tree.select-single", text == "[1]" && !g_scratch_tree->isSelected(0) && g_scratch_tree->selectedIndex() == 1,
          cat("selected ", text, " index ", g_scratch_tree->selectedIndex()));

    // Node 2: new text and disabled, icon kept; node 1: new icon, text kept.
    kui::TreeNodeData edit = g_scratch_tree->node(2);
    edit.text = "C2";
    edit.disabled = true;
    set_node(g_scratch_tree, 2, edit);
    edit = g_scratch_tree->node(1);
    edit.icon = "#";
    edit.disabled = false;
    set_node(g_scratch_tree, 1, edit);
    const kui::TreeNodeData c2 = g_scratch_tree->node(2);
    const kui::TreeNodeData b = g_scratch_tree->node(1);
    const bool c2_ok = c2.text == "C2" && c2.icon == "*" && c2.disabled;
    check("tree.set_node", c2_ok && b.text == "B" && b.icon == "#" && !b.disabled,
          cat("node 2 ok ", c2_ok, "; node 1 text ", b.text, " icon ", b.icon));

    // kui_c.h: nodes added after setup appear after refresh.
    g_scratch_tree->expand(0);
    const unsigned rows_before = g_scratch_tree->visibleRowCount();
    tree_add(g_scratch_tree, 0, "D");
    const unsigned count = g_scratch_tree->nodeCount();
    const unsigned rows_added = g_scratch_tree->visibleRowCount();
    g_scratch_tree->refresh();
    check("tree.refresh", rows_before == 3 && rows_added == 3 && count == 4 && g_scratch_tree->visibleRowCount() == 4 &&
                              text_has("scratch-tree", "C2") && text_has("scratch-tree", "D"),
          cat("rows ", rows_before, " -> ", rows_added, " -> ", g_scratch_tree->visibleRowCount(), ", nodes ", count));
}

// Panel buttons.
void on_tree_expand_all() { g_tree->expandAll(); show_tree(); }
void on_tree_collapse_all() { g_tree->collapseAll(); show_tree(); }
void on_tree_toggle_src() { g_tree->toggle(N_SRC); show_tree(); }
void on_tree_collapse_core() { g_tree->collapse(N_CORE); show_tree(); }
void on_tree_select_core() { g_tree->select(N_CORE); show_tree(); }
void on_tree_toggle_docs() { g_tree->toggleSelect(N_DOCS); show_tree(); }
void on_tree_range_main() { g_tree->selectRange(N_MAIN); show_tree(); }
void on_tree_all() { g_tree->selectAll(); show_tree(); }
void on_tree_clear() { g_tree->clearSelection(); show_tree(); }
void on_tree_scroll() { g_tree->scrollToNode(N_README); show_tree(); }

void on_tree_rename() {
    g_readme_long = !g_readme_long;
    kui::TreeNodeData readme = g_tree->node(N_README);
    readme.text = g_readme_long ? "README.md" : "README";
    readme.disabled = false;
    set_node(g_tree, N_README, readme);
    g_tree->refresh();
    show_tree();
}

// ======================================================================================
// ---- VirtualList: focus, insert / remove, total count, scrolling ----------------------

constexpr unsigned VL_COUNT = 1000;
constexpr float VL_ROW = 24.0f;
constexpr unsigned VL_OVERSCAN = 3;
constexpr unsigned VL_NEW_BASE = 1000000;   // ids at or above are inserted rows ("New n")

kui::VirtualList* g_vlist = nullptr;        // process lifetime
std::vector<unsigned> g_vl_items;           // the data model: one id per row
unsigned g_vl_next_new = 1;
int g_vl_generation = 0;
int g_vl_rendered = 0;                      // renderItem calls
int g_vl_focus = -1;                        // last onFocusChange
int g_vl_focus_old = -2;
unsigned g_vl_total = VL_COUNT;             // setTotalItems button

void vl_reset_model() {
    g_vl_items.resize(VL_COUNT);
    for (unsigned i = 0; i < VL_COUNT; ++i) g_vl_items[i] = i;
    g_vl_next_new = 1;
}

std::string vl_label(unsigned index) {
    const unsigned id = index < g_vl_items.size() ? g_vl_items[index] : index;
    std::string out = id >= VL_NEW_BASE ? cat("New ", id - VL_NEW_BASE) : cat("Item ", id);
    if (g_vl_generation > 0) out += cat(" r", g_vl_generation);
    return out;
}

void vl_model_insert(unsigned index, unsigned count) {
    if (index > g_vl_items.size()) return;
    std::vector<unsigned> added;
    for (unsigned i = 0; i < count; ++i) added.push_back(VL_NEW_BASE + g_vl_next_new++);
    g_vl_items.insert(g_vl_items.begin() + index, added.begin(), added.end());
}

void vl_model_remove(unsigned index, unsigned count) {
    if (index + count > g_vl_items.size()) return;
    g_vl_items.erase(g_vl_items.begin() + index, g_vl_items.begin() + index + count);
}

kui::RefPtr<kui::Element> vl_render(kui::Document* document, unsigned index) {
    g_vl_rendered++;
    auto row = document->createElement("div");
    kui::CSSStyleDeclaration* style = row->style();
    style->setProperty("display", "flex");
    style->setProperty("align-items", "center");
    style->setProperty("padding", "0 10px");
    style->setProperty("font-size", "12px");
    style->setProperty("color", "#0f172a");
    style->setProperty("background", static_cast<int>(index) == g_vl_focus ? "#f59e0b" : "#ffffff");
    row->setTextContent(vl_label(index));
    return row;
}

void show_vlist() {
    set_text("vl-total", std::to_string(g_vlist->totalItems()));
    set_text("vl-focus", std::to_string(g_vlist->focusedIndex()));
    set_text("vl-start", std::to_string(g_vlist->visibleStart()));
    set_text("vl-end", std::to_string(g_vlist->visibleEnd()));
    set_text("vl-first", vl_label(0));
}

kui::VirtualList* create_vlist() {
    kui::Element* container = g_doc->getElementById("vl-box");
    if (!container) return nullptr;
    vl_reset_model();
    kui::VirtualListConfig config;
    config.totalItems = VL_COUNT;
    config.itemHeight = VL_ROW;
    config.overscan = VL_OVERSCAN;
    config.enableKeyboard = true;
    config.renderItem = vl_render;
    config.onFocusChange = [](int old_index, int new_index) {
        g_vl_focus_old = old_index;
        g_vl_focus = new_index;
        set_text("vl-event", cat("focus ", old_index, " -> ", new_index));
    };
    config.onActivate = [](unsigned index) { set_text("vl-event", cat("on_activate(", index, ")")); };
    auto* list = new kui::VirtualList();
    list->setup(container, config);
    list->setScrollUnit(kui::ScrollUnit::Pixel);   // the default, set explicitly
    return list;
}

void check_vlist() {
    check("vlist.get_state", g_vlist && g_vlist->totalItems() == VL_COUNT && g_vlist->itemHeight() == VL_ROW &&
                                 g_vlist->totalHeight() == 24000.0f && g_vlist->focusedIndex() == -1 &&
                                 g_vlist->visibleStart() == 0 && g_vlist->visibleEnd() > 0 &&
                                 g_vlist->visibleEnd() <= VL_COUNT && g_vl_rendered > 0 && text_has("vl-box", "Item 0") &&
                                 g_vlist->scrollUnit() == kui::ScrollUnit::Pixel,
          cat("total ", g_vlist->totalItems(), " row ", g_vlist->itemHeight(), " height ", g_vlist->totalHeight(),
              " focus ", g_vlist->focusedIndex(), " rendered ", g_vlist->visibleStart(), "-", g_vlist->visibleEnd()));

    g_vlist->scrollToIndex(500);
    check("vlist.scroll_to_index", g_vlist->visibleStart() <= 500 && g_vlist->visibleEnd() > 500 &&
                                       text_has("vl-box", "Item 500"),
          cat("rendered ", g_vlist->visibleStart(), "-", g_vlist->visibleEnd()));

    g_vlist->scrollToBottom();
    check("vlist.scroll_to_bottom", g_vlist->visibleEnd() == VL_COUNT && text_has("vl-box", "Item 999"),
          cat("rendered ", g_vlist->visibleStart(), "-", g_vlist->visibleEnd()));

    g_vlist->scrollToTop();
    check("vlist.scroll_to_top", g_vlist->visibleStart() == 0 && text_has("vl-box", "Item 0"),
          cat("rendered ", g_vlist->visibleStart(), "-", g_vlist->visibleEnd()));

    // kui_c.h: set_focused_index calls on_focus_change when it changes.
    g_vlist->setFocusedIndex(10);
    check("vlist.set_focused_index", g_vlist->focusedIndex() == 10 && g_vl_focus_old == -1 && g_vl_focus == 10 &&
                                         g_vlist->visibleStart() <= 10 && g_vlist->visibleEnd() > 10,
          cat("focus ", g_vlist->focusedIndex(), " event ", g_vl_focus_old, "->", g_vl_focus, " rendered ",
              g_vlist->visibleStart(), "-", g_vlist->visibleEnd()));

    // kui_c.h: clamped to the rows; -1 clears.
    g_vlist->setFocusedIndex(5000);
    const int clamped = g_vlist->focusedIndex();
    const int event_old = g_vl_focus_old;
    g_vlist->setFocusedIndex(-1);
    check("vlist.set_focused_index-clamp", clamped == 999 && event_old == 10 && g_vlist->focusedIndex() == -1 &&
                                               g_vl_focus_old == 999 && g_vl_focus == -1,
          cat("5000 -> ", clamped, ", -1 -> ", g_vlist->focusedIndex(), " (event ", g_vl_focus_old, "->", g_vl_focus, ")"));

    g_vlist->setFocusedIndex(10);
    g_vlist->moveFocus(5);
    const int moved = g_vlist->focusedIndex();
    g_vlist->moveFocus(-100);
    check("vlist.move_focus", moved == 15 && g_vlist->focusedIndex() == 0 && g_vl_focus == 0,
          cat("10+5 -> ", moved, ", -100 -> ", g_vlist->focusedIndex()));
    g_vlist->setFocusedIndex(-1);

    // Insert three rows at the top, then remove them again.
    g_vlist->scrollToTop();
    vl_model_insert(0, 3);
    g_vlist->insertItems(0, 3);
    g_vlist->scrollToTop();
    check("vlist.insert_items", g_vlist->totalItems() == VL_COUNT + 3 && g_vlist->totalHeight() == 24072.0f &&
                                    text_has("vl-box", "New 1"),
          cat("total ", g_vlist->totalItems(), " height ", g_vlist->totalHeight()));

    vl_model_remove(0, 3);
    g_vlist->removeItems(0, 3);
    check("vlist.remove_items", g_vlist->totalItems() == VL_COUNT && !text_has("vl-box", "New 1") &&
                                    text_has("vl-box", "Item 0"),
          cat("total ", g_vlist->totalItems()));

    g_vlist->setTotalItems(50);
    check("vlist.set_total_items", g_vlist->totalItems() == 50 && g_vlist->totalHeight() == 1200.0f &&
                                       g_vlist->visibleEnd() <= 50,
          cat("total ", g_vlist->totalItems(), " height ", g_vlist->totalHeight(), " rendered ",
              g_vlist->visibleStart(), "-", g_vlist->visibleEnd()));
    g_vlist->setTotalItems(VL_COUNT);

    const int before = g_vl_rendered;
    g_vl_generation = 1;
    g_vlist->refresh();
    check("vlist.refresh", g_vl_rendered > before && text_has("vl-box", "Item 0 r1"),
          cat("render calls ", before, " -> ", g_vl_rendered));

    // Removing the rows around the focused row: the focus must stay within the rows.
    g_vlist->setFocusedIndex(999);
    vl_model_remove(990, 10);
    g_vlist->removeItems(990, 10);
    check("vlist.remove_items-focus", g_vlist->totalItems() == 990 && g_vlist->focusedIndex() == 989,
          cat("total ", g_vlist->totalItems(), " focus ", g_vlist->focusedIndex()));

    // Back to the starting state.
    vl_reset_model();
    g_vlist->setTotalItems(VL_COUNT);
    g_vlist->setFocusedIndex(-1);
    g_vlist->scrollToTop();
    g_vlist->refresh();
}

// Panel buttons.
void vl_after_focus() {
    g_vlist->refresh();   // repaint the amber focus row
    show_vlist();
}

void on_vl_focus10() { g_vlist->setFocusedIndex(10); vl_after_focus(); }
void on_vl_prev() { g_vlist->moveFocus(-1); vl_after_focus(); }
void on_vl_next() { g_vlist->moveFocus(1); vl_after_focus(); }

void on_vl_insert() {
    vl_model_insert(0, 3);
    g_vlist->insertItems(0, 3);
    show_vlist();
}

void on_vl_remove() {
    if (g_vl_items.size() < 3) return;
    vl_model_remove(0, 3);
    g_vlist->removeItems(0, 3);
    show_vlist();
}

void on_vl_goto() { g_vlist->scrollToIndex(500); show_vlist(); }
void on_vl_top() { g_vlist->scrollToTop(); show_vlist(); }
void on_vl_bottom() { g_vlist->scrollToBottom(); show_vlist(); }

void on_vl_total() {
    g_vl_total = g_vl_total == 50u ? static_cast<unsigned>(g_vl_items.size()) : 50u;
    g_vlist->setTotalItems(g_vl_total);
    show_vlist();
}

void on_vl_refresh() {
    g_vl_generation++;
    g_vlist->refresh();
    set_text("vl-event", cat("refresh r", g_vl_generation));
    show_vlist();
}

// ======================================================================================
// ---- VirtualList pool mode (3.62.0): a fixed set of rows, re-bound in place -----------
// Lives in the off-screen #vlp-box; the checks below are the only user.

constexpr unsigned VLP_COUNT = 1000;
constexpr float VLP_ROW = 24.0f;
constexpr unsigned VLP_OVERSCAN = 3;

kui::VirtualList* g_vlp = nullptr;          // process lifetime
unsigned g_vlp_created = 0;                 // createRow calls
unsigned g_vlp_unbound = 0;                 // unbindRow calls
int g_vlp_generation = 0;                   // appended to a row label once > 0 (refreshIndex shows it)

std::string vlp_label(unsigned index) {
    std::string out = cat("Pool ", index);
    if (g_vlp_generation > 0) out += cat(" r", g_vlp_generation);
    return out;
}

kui::RefPtr<kui::Element> vlp_create(kui::Document* document, unsigned) {
    g_vlp_created++;
    auto row = document->createElement("div");
    row->setAttribute("class", "vlp-row");
    kui::CSSStyleDeclaration* style = row->style();
    style->setProperty("padding", "0 10px");
    style->setProperty("font-size", "12px");
    style->setProperty("line-height", "24px");
    style->setProperty("color", "#0f172a");
    return row;
}

void vlp_bind(kui::Element* row, unsigned, unsigned index) { row->setTextContent(vlp_label(index)); }
void vlp_unbind(kui::Element*, unsigned) { g_vlp_unbound++; }

kui::VirtualList* create_vlp() {
    kui::Element* container = g_doc->getElementById("vlp-box");
    if (!container) return nullptr;
    kui::VirtualListConfig config;
    config.totalItems = VLP_COUNT;
    config.itemHeight = VLP_ROW;
    config.overscan = VLP_OVERSCAN;
    config.createRow = vlp_create;
    config.bindRow = vlp_bind;
    config.unbindRow = vlp_unbind;
    auto* list = new kui::VirtualList();
    list->setup(container, config);
    return list;
}

std::size_t vlp_row_count() { return kui::tour::queryAll(*g_doc, ".vlp-row").size(); }

void check_vlist_pool() {
    const unsigned pool = g_vlp->poolSize();
    const auto created = g_vlp->stats();
    check("vlist.pool_create", g_vlp->poolMode() && !g_vlist->poolMode() && pool >= 5 && pool < 40 &&
                                   created.rowsCreated == pool && g_vlp_created == pool && vlp_row_count() == pool &&
                                   g_vlp->totalItems() == VLP_COUNT && g_vlp->totalHeight() == 24000.0f &&
                                   text_has("vlp-box", "Pool 0"),
          cat("pool ", pool, " created ", created.rowsCreated, " rows in the DOM ", vlp_row_count(), " binds ",
              created.rowBinds));

    // Scrolling re-binds the rows: nothing is created, the DOM keeps exactly the pool rows.
    g_vlp->scrollToIndex(500);
    const auto scrolled = g_vlp->stats();
    check("vlist.pool_scroll", scrolled.rowsCreated == created.rowsCreated && scrolled.rowBinds > created.rowBinds &&
                                   scrolled.windowUpdates > created.windowUpdates && g_vlp_created == pool &&
                                   vlp_row_count() == pool && g_vlp->poolSize() == pool && g_vlp->visibleStart() <= 500 &&
                                   g_vlp->visibleEnd() > 500 && text_has("vlp-box", "Pool 500"),
          cat("created ", scrolled.rowsCreated, " binds ", created.rowBinds, " -> ", scrolled.rowBinds, " rows ",
              vlp_row_count(), " rendered ", g_vlp->visibleStart(), "-", g_vlp->visibleEnd()));

    // refreshIndex re-binds exactly one row; indexOfElement maps every pooled row back to the index it shows.
    g_vlp_generation = 1;
    g_vlp->refreshIndex(500);
    const auto refreshed = g_vlp->stats();
    bool mapped = true;
    for (const auto& row : kui::tour::queryAll(*g_doc, ".vlp-row")) {
        const long long index = static_cast<long long>(g_vlp->indexOfElement(row.get()));
        const std::string text = row->textContent();
        const std::string base = cat("Pool ", index);
        mapped = mapped && index >= static_cast<long long>(g_vlp->visibleStart()) &&
                 index < static_cast<long long>(g_vlp->visibleEnd()) && (text == base || text == base + " r1");
    }
    check("vlist.pool_refresh_index", refreshed.rowBinds == scrolled.rowBinds + 1 &&
                                          refreshed.rowsCreated == scrolled.rowsCreated && mapped &&
                                          g_vlp->indexOfElement(g_doc->getElementById("vlp-box")) == -1 &&
                                          text_has("vlp-box", "Pool 500 r1"),
          cat("binds ", scrolled.rowBinds, " -> ", refreshed.rowBinds, " mapped ", mapped ? "yes" : "no"));

    // A list shorter than the pool leaves rows idle: unbindRow runs for them, the pool itself is kept.
    g_vlp_generation = 0;
    g_vlp->setTotalItems(3);
    check("vlist.pool_set_total_items", g_vlp_unbound > 0 && g_vlp_unbound <= pool && g_vlp->poolSize() == pool &&
                                            g_vlp->stats().rowsCreated == created.rowsCreated && g_vlp->totalItems() == 3,
          cat("unbind calls ", g_vlp_unbound, " pool ", g_vlp->poolSize(), " total ", g_vlp->totalItems()));

    // Back to the starting state.
    g_vlp->setTotalItems(VLP_COUNT);
    g_vlp->scrollToTop();
    g_vlp->refresh();
}

// ======================================================================================
// ---- Deferred phase: scrolling the tree needs a laid-out frame, then the verdict ------

void phase_tree_scrolled() {
    runGroup("tree", [] {
        const float scrolled = tree_scroll_top();
        g_tree->scrollToNode(N_SRC);
        const float back = tree_scroll_top();
        check("tree.scroll_to_node", scrolled > 0.0f && back == 0.0f, cat("README -> ", scrolled, ", src -> ", back));

        // Back to the starting state.
        g_tree->collapseAll();
        g_tree->clearSelection();
        show_tree();
        show_list();
        show_vlist();
        set_text("lv-event", "-");
        set_text("tree-event", "-");
        set_text("vl-event", "-");
    });
    finish();
}

void phase_tree_scroll() {
    runGroup("tree", [] { g_tree->scrollToNode(N_README); });   // the tree is fully expanded here
    kui::Platform::setTimeout([] { phase_tree_scrolled(); }, 150);
}

// Clicks on #id run `handler` (a missing button is reported as a failed check).
void on_click(const char* id, void (*handler)()) {
    kui::Element* button = g_doc->getElementById(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler](kui::Event&) {
        try {
            handler();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "button %s: %s\n", "handler", error.what());
        }
    });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — native widgets",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load("api_tours/widgets")) return 2;
    host.start();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);

    // C++-only check: register the built-in components on the loaded page (as the C html_loader
    // does) before the widgets are mounted; it must not throw nor touch the existing elements.
    runGroup("doc", [] {
        const std::size_t before = element_count();
        kui::registerBuiltinComponents(g_doc);
        const std::size_t after = element_count();
        const bool containers = g_doc->getElementById("lv-single") && g_doc->getElementById("tree-box") &&
                                g_doc->getElementById("tour-log");
        check("doc.register_builtin_components", before > 0 && after == before && containers,
              cat("elements ", before, " -> ", after, ", containers ", containers ? "present" : "missing"));
    });

    g_single = create_list("lv-single", kui::ListViewConfig::Single, "single");
    g_multi = create_list("lv-multi", kui::ListViewConfig::Multi, "multi");
    g_tree = create_tree("tree-box", true);
    g_scratch_tree = create_tree("scratch-tree", false);
    g_vlist = create_vlist();
    g_vlp = create_vlp();
    if (!g_single || !g_multi || !g_tree || !g_scratch_tree || !g_vlist || !g_vlp) {
        check("tour.setup", false, "a widget container is missing");
        finish();
        return kui::Platform::run();
    }

    runGroup("list", check_list_view);
    runGroup("tree", check_tree_nodes);
    runGroup("tree", check_tree_expand);
    runGroup("tree", check_tree_selection);
    runGroup("tree", check_tree_scratch);
    runGroup("vlist", check_vlist);
    runGroup("vlist", check_vlist_pool);
    kui::Platform::setTimeout([] { phase_tree_scroll(); }, 150);

    on_click("btn-lv-sel2", on_lv_select2);
    on_click("btn-lv-sel4", on_lv_select4);
    on_click("btn-lv-range", on_lv_range);
    on_click("btn-lv-desel", on_lv_deselect);
    on_click("btn-lv-clear", on_lv_clear);
    on_click("btn-lv-goto", on_lv_goto);
    on_click("btn-lv-top", on_lv_top);
    on_click("btn-lv-bottom", on_lv_bottom);
    on_click("btn-lv-count", on_lv_count);
    on_click("btn-lv-refresh", on_lv_refresh);

    on_click("btn-tree-expand-all", on_tree_expand_all);
    on_click("btn-tree-collapse-all", on_tree_collapse_all);
    on_click("btn-tree-toggle", on_tree_toggle_src);
    on_click("btn-tree-collapse", on_tree_collapse_core);
    on_click("btn-tree-select", on_tree_select_core);
    on_click("btn-tree-toggle-sel", on_tree_toggle_docs);
    on_click("btn-tree-range", on_tree_range_main);
    on_click("btn-tree-all", on_tree_all);
    on_click("btn-tree-clear", on_tree_clear);
    on_click("btn-tree-scroll", on_tree_scroll);
    on_click("btn-tree-rename", on_tree_rename);

    on_click("btn-vl-focus", on_vl_focus10);
    on_click("btn-vl-prev", on_vl_prev);
    on_click("btn-vl-next", on_vl_next);
    on_click("btn-vl-insert", on_vl_insert);
    on_click("btn-vl-remove", on_vl_remove);
    on_click("btn-vl-goto", on_vl_goto);
    on_click("btn-vl-top", on_vl_top);
    on_click("btn-vl-bottom", on_vl_bottom);
    on_click("btn-vl-total", on_vl_total);
    on_click("btn-vl-refresh", on_vl_refresh);
    return kui::Platform::run();
}
