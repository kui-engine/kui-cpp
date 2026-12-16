// 面包屑导航组件：宿主持有一棵小站点树（15 个节点，每个有名字和父节点），当前所在的节点只有一个变量。路径（从根到当前页）与当前页的子分类
// 每次导航后都从这棵树重新算、重新画：同一条路径画成三种样式（斜杠 / 箭头 / 药丸）——除当前页外每一段是 <button class="crumb" data-node="下标">（点它回到
// 那一级），当前页是带 aria-current="page" 的普通文字。点击用事件委托：三个 <nav> 与子分类容器各挂一个 click 监听，目标往上找最近的 .crumb / .child，
// 读它的 data-node 就是要去的节点（事件目标先检查是元素才用，不再强转）。下面的页面区显示当前页标题、子分类个数与子分类按钮（叶子节点写 "Nothing below
// this level."），Up one level 回到父节点（根上禁用）。每次导航后焦点移到页面标题（tabindex=-1），因为刚被点的按钮已经被重画掉了。
// 右边 State 读回路径、当前页、深度（根是 0）与最近一次移动（`crumb: X` / `child: X` / `up: X`）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/05_breadcrumb";

struct Node {
    const char* name;
    int parent;   // -1 = 根
};

// 站点树：Home 下面三块（Products / Support / About），Products 下面还有一层，Headphones 下面是叶子。
constexpr Node kTree[] = {
    {"Home", -1},          // 0
    {"Products", 0},       // 1
    {"Electronics", 1},    // 2
    {"Headphones", 2},     // 3
    {"Wireless", 3},       // 4
    {"Wired", 3},          // 5
    {"Studio", 3},         // 6
    {"Cameras", 2},        // 7
    {"Laptops", 2},        // 8
    {"Books", 1},          // 9
    {"Garden", 1},         // 10
    {"Support", 0},        // 11
    {"Docs", 11},          // 12
    {"Contact", 11},       // 13
    {"About", 0},          // 14
};
constexpr int kNodeCount = static_cast<int>(sizeof(kTree) / sizeof(kTree[0]));

struct State {
    kui::Document* doc = nullptr;
    int current = 3;                // 当前所在的节点（初始：Home / Products / Electronics / Headphones）
    std::string last = "none";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 从根到 node 的路径。
std::vector<int> pathTo(int node) {
    std::vector<int> path;
    for (int i = node; i >= 0; i = kTree[i].parent) path.insert(path.begin(), i);
    return path;
}

std::vector<int> childrenOf(int node) {
    std::vector<int> result;
    for (int i = 0; i < kNodeCount; ++i) {
        if (kTree[i].parent == node) result.push_back(i);
    }
    return result;
}

// 一条路径的标记：除最后一段外是可点的 .crumb 按钮加分隔符，最后一段是 aria-current="page" 的 .cur。
std::string crumbsHtml(const std::vector<int>& path, const char* separator) {
    std::string html;
    for (std::size_t i = 0; i < path.size(); ++i) {
        const std::string name = kTree[path[i]].name;
        if (i + 1 < path.size()) {
            html += "<button class=\"crumb\" type=\"button\" data-node=\"" + std::to_string(path[i]) + "\">" + name + "</button>";
            html += std::string("<span class=\"sep\" aria-hidden=\"true\">") + separator + "</span>";
        } else {
            html += "<span class=\"cur\" aria-current=\"page\">" + name + "</span>";
        }
    }
    return html;
}

void render() {
    const auto path = pathTo(g.current);
    byId("bcStandard")->setInnerHTML(crumbsHtml(path, "/"));
    byId("bcArrow")->setInnerHTML(crumbsHtml(path, "\xE2\x80\xBA"));   // ›
    byId("bcPill")->setInnerHTML(crumbsHtml(path, "\xE2\x80\xBA"));

    const auto kids = childrenOf(g.current);
    std::string location;
    for (std::size_t i = 0; i < path.size(); ++i) location += (i ? " / " : "") + std::string(kTree[path[i]].name);
    setText("pageTitle", kTree[g.current].name);
    setText("pageText", kids.empty() ? std::string("No sub-categories")
                                     : std::to_string(kids.size()) + (kids.size() == 1 ? " sub-category" : " sub-categories"));
    std::string buttons;
    for (int kid : kids) {
        buttons += "<button class=\"kx-btn kx-btn-sm child\" type=\"button\" data-node=\"" + std::to_string(kid) + "\">" + kTree[kid].name + "</button>";
    }
    byId("children")->setInnerHTML(kids.empty() ? std::string("<span class=\"empty\">Nothing below this level.</span>") : buttons);

    auto* up = byId("upBtn");
    if (kTree[g.current].parent < 0) up->setAttribute("disabled", "");
    else up->removeAttribute("disabled");

    setText("location", location);
    setText("current", kTree[g.current].name);
    setText("depth", std::to_string(path.size() - 1));
    setText("last", g.last);
}

void navigate(int node, const std::string& how) {
    if (node < 0 || node >= kNodeCount) return;
    g.current = node;
    g.last = how + ": " + kTree[node].name;
    render();
    byId("pageTitle")->focus();   // 刚被点的按钮已经被重画掉了：焦点交给新页面的标题
}

// 事件委托：目标往上找最近的 selector（.crumb / .child），读它的 data-node。
void onClick(kui::Event& e, const char* selector, const char* how) {
    auto* target = kui::examples::eventTarget(e);
    auto* hit = target ? target->closest(selector) : nullptr;
    if (!hit || !hit->hasAttribute("data-node")) return;
    navigate(std::stoi(std::string(hit->getAttribute("data-node"))), how);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Breadcrumb",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    render();

    for (const char* nav : {"bcStandard", "bcArrow", "bcPill"}) {
        byId(nav)->addEventListener("click", [](kui::Event& e) { onClick(e, ".crumb", "crumb"); });
    }
    byId("children")->addEventListener("click", [](kui::Event& e) { onClick(e, ".child", "child"); });
    byId("upBtn")->addEventListener("click", [](kui::Event&) {
        const int parent = kTree[g.current].parent;
        if (parent >= 0) navigate(parent, "up");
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
