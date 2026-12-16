// 树形视图组件（ARIA tree 模式）：宿主持有一份项目文件树的节点数据（14 个节点，按深度优先顺序排，每个有名字、父节点与是否文件夹）与每个文件夹的展开状态，
// 每次变化后把「可见的行」（所有祖先都已展开的节点）重画成一列扁平的 role="treeitem"：aria-level 是层级、缩进用内联 padding-left，文件夹带 aria-expanded 与会换的箭头（▶ 收起 / ▼ 展开），
// 选中的行加 .sel 并带 aria-selected="true"，整棵树只有当前行 tabindex="0"（选中的行，没有选中时是第一行）。鼠标点一行就选中它（点文件夹同时展开 / 收起）；键盘走 ARIA 的树键盘模型，
// keydown 挂在 #tree 上（事件委托，从事件目标找最近的 .node 取 data-id）：上 / 下移动选中行，右在收起的文件夹上展开、在展开的文件夹上进入第一个子项，左在展开的文件夹上收起、否则回到父项，
// Home / End 跳两端，回车或空格在文件夹上展开 / 收起、在文件上「打开」。Expand all / Collapse all 在右边。重画会销毁被点 / 被按键聚焦的行，所以重画后焦点交给新的选中行。
// 右边 State 读回选中项的路径、展开了几个文件夹、可见行数与最近一次动作。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/09_tree_view";

struct Node {
    const char* name;
    int parent;     // -1 = 根
    bool folder;
};

// 深度优先顺序：父节点总排在子节点前面。
constexpr Node kNodes[] = {
    {"kui", -1, true},                 // 0
    {"include", 0, true},              // 1
    {"kui.h", 1, false},               // 2
    {"element.h", 1, false},           // 3
    {"src", 0, true},                  // 4
    {"layout", 4, true},               // 5
    {"flex_layout.cpp", 5, false},     // 6
    {"block_layout.cpp", 5, false},    // 7
    {"paint", 4, true},                // 8
    {"painter.cpp", 8, false},         // 9
    {"display_list.cpp", 8, false},    // 10
    {"tests", 0, true},                // 11
    {"test_layout.cpp", 11, false},    // 12
    {"README.md", 0, false},           // 13
};
constexpr int kNodeCount = static_cast<int>(sizeof(kNodes) / sizeof(kNodes[0]));

struct State {
    kui::Document* doc = nullptr;
    bool expanded[kNodeCount] = {};
    int selected = -1;
    std::string last = "none";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

int level(int node) {
    int depth = 1;
    for (int p = kNodes[node].parent; p >= 0; p = kNodes[p].parent) ++depth;
    return depth;
}

bool isVisible(int node) {
    for (int p = kNodes[node].parent; p >= 0; p = kNodes[p].parent) {
        if (!g.expanded[p]) return false;
    }
    return true;
}

std::vector<int> visibleRows() {
    std::vector<int> rows;
    for (int i = 0; i < kNodeCount; ++i) {
        if (isVisible(i)) rows.push_back(i);
    }
    return rows;
}

std::string pathOf(int node) {
    std::string path = kNodes[node].name;
    for (int p = kNodes[node].parent; p >= 0; p = kNodes[p].parent) path = std::string(kNodes[p].name) + " / " + path;
    return path;
}

// 重画整棵树；focusNode >= 0 时把焦点交给那一行（刚被点 / 被按键聚焦的行已经被重画掉了）。
void render(int focusNode) {
    const auto rows = visibleRows();
    const int current = g.selected >= 0 && isVisible(g.selected) ? g.selected : rows.front();
    std::string html;
    for (int i : rows) {
        const Node& node = kNodes[i];
        const bool selected = i == g.selected;
        html += std::string("<div class=\"node ") + (node.folder ? "folder" : "file") + (selected ? " sel" : "") +
                "\" role=\"treeitem\" aria-level=\"" + std::to_string(level(i)) + "\"";
        if (node.folder) html += std::string(" aria-expanded=\"") + (g.expanded[i] ? "true" : "false") + "\"";
        html += std::string(" aria-selected=\"") + (selected ? "true" : "false") + "\" tabindex=\"" + (i == current ? "0" : "-1") +
                "\" data-id=\"" + std::to_string(i) + "\" style=\"padding-left: " + std::to_string(8 + (level(i) - 1) * 18) + "px\">";
        html += std::string("<span class=\"arr\">") + (node.folder ? (g.expanded[i] ? "\xE2\x96\xBC" : "\xE2\x96\xB6") : "") + "</span>";
        html += std::string("<span class=\"") + (node.folder ? "ico-folder" : "ico-file") + "\"></span><span class=\"nm\">" + node.name + "</span></div>";
    }
    byId("tree")->setInnerHTML(html);

    int open = 0, folders = 0;
    for (int i = 0; i < kNodeCount; ++i) {
        if (kNodes[i].folder) {
            ++folders;
            if (g.expanded[i]) ++open;
        }
    }
    setText("sel", g.selected >= 0 ? pathOf(g.selected) : std::string("none"));
    setText("expInfo", std::to_string(open) + " of " + std::to_string(folders) + " folders");
    setText("visInfo", rows.size() == 1 ? std::string("1 row") : std::to_string(rows.size()) + " rows");
    setText("last", g.last);

    if (focusNode >= 0) {
        if (auto* row = byId("tree")->querySelector(".node[data-id=\"" + std::to_string(focusNode) + "\"]")) row->focus();
    }
}

void select(int node, const std::string& how) {
    g.selected = node;
    g.last = how;
    render(node);
}

void toggle(int node) {
    g.expanded[node] = !g.expanded[node];
    select(node, std::string(g.expanded[node] ? "expand " : "collapse ") + kNodes[node].name);
}

int nodeOf(kui::Event& e, int fallback) {
    auto* target = kui::examples::eventTarget(e);
    auto* row = target ? target->closest(".node") : nullptr;
    if (row && row->hasAttribute("data-id")) return std::stoi(std::string(row->getAttribute("data-id")));
    return fallback;
}

void onKey(kui::Event& e) {
    const std::string key = static_cast<kui::KeyboardEvent&>(e).key();
    const auto rows = visibleRows();
    const int cur = nodeOf(e, g.selected >= 0 && isVisible(g.selected) ? g.selected : rows.front());
    std::size_t pos = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i] == cur) pos = i;
    }
    const Node& node = kNodes[cur];
    bool handled = true;
    if (key == "ArrowDown") {
        if (pos + 1 < rows.size()) select(rows[pos + 1], "select " + std::string(kNodes[rows[pos + 1]].name));
    } else if (key == "ArrowUp") {
        if (pos > 0) select(rows[pos - 1], "select " + std::string(kNodes[rows[pos - 1]].name));
    } else if (key == "Home") {
        select(rows.front(), "select " + std::string(kNodes[rows.front()].name));
    } else if (key == "End") {
        select(rows.back(), "select " + std::string(kNodes[rows.back()].name));
    } else if (key == "ArrowRight") {
        if (node.folder && !g.expanded[cur]) toggle(cur);
        else if (node.folder && pos + 1 < rows.size()) select(rows[pos + 1], "select " + std::string(kNodes[rows[pos + 1]].name));
    } else if (key == "ArrowLeft") {
        if (node.folder && g.expanded[cur]) toggle(cur);
        else if (node.parent >= 0) select(node.parent, "select " + std::string(kNodes[node.parent].name));
    } else if (key == "Enter" || key == " ") {
        if (node.folder) toggle(cur);
        else select(cur, "open " + pathOf(cur));
    } else {
        handled = false;
    }
    if (handled) e.preventDefault();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Tree View",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    for (int i : {0, 4, 5}) g.expanded[i] = true;
    render(-1);

    // 点一行：选中它，点文件夹同时展开 / 收起。
    byId("tree")->addEventListener("click", [](kui::Event& e) {
        const int node = nodeOf(e, -1);
        if (node < 0) return;
        if (kNodes[node].folder) toggle(node);
        else select(node, "select " + std::string(kNodes[node].name));
    });
    byId("tree")->addEventListener("keydown", [](kui::Event& e) { onKey(e); });

    byId("expandAll")->addEventListener("click", [](kui::Event&) {
        for (int i = 0; i < kNodeCount; ++i) g.expanded[i] = kNodes[i].folder;
        g.last = "expand all";
        render(-1);
    });
    byId("collapseAll")->addEventListener("click", [](kui::Event&) {
        for (bool& open : g.expanded) open = false;
        if (g.selected >= 0) g.selected = 0;   // 选中的行被收起藏起来了：回到仍然可见的根
        g.last = "collapse all";
        render(-1);
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
