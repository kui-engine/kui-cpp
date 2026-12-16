// 语义 HTML 与无障碍树：#stage（role=region、aria-label="Sample page"）里同一页示例页面写了两遍——#semantic 用 header / nav / main / article /
// section / aside / footer / h1～h3 / a / ul / li，#plain 全用没有语义的 div / span，两遍样式相同、版面一样。两个按钮用 hidden 属性切换哪一版可见
// （隐藏的子树不进无障碍树）。每次切换后宿主向引擎要整棵无障碍树（Accessibility.getFullAXTree，进程内执行，见 demo_runtime.h 的
// readAccessibilityTree），取出 #stage 下没被隐藏、有角色的节点，按层级缩进列成 `角色 "名称"`（标题再带 (h1) 之类的级别），并汇总节点数、
// 地标数、标题数、链接数：语义那一版有一整棵树，div 那一版只有 #stage 自己。名称只对「有名称」的角色显示（地标、标题、链接、列表项）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/a11y/01_semantic_html";

kui::Document* g_doc = nullptr;

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

bool isOneOf(const std::string& value, std::initializer_list<const char*> options) {
    for (const char* option : options) {
        if (value == option) return true;
    }
    return false;
}

// 显示名称的角色：作者给的 aria-label（地标）或内容（标题、链接、列表项）就是它们的名称；list 的「名称」只是全部文字拼在一起，没有信息量。
bool showsName(const std::string& role) {
    return isOneOf(role, {"banner", "navigation", "main", "article", "region", "complementary", "contentinfo",
                          "heading", "link", "listitem"});
}

bool isLandmark(const std::string& role) {
    return isOneOf(role, {"banner", "navigation", "main", "region", "complementary", "contentinfo"});
}

std::string shortName(const std::string& name) {
    return name.size() > 28 ? name.substr(0, 25) + "..." : name;
}

// 读无障碍树，把 #stage 下可见、有角色的节点列到右边。
void render() {
    const auto nodes = kui::examples::readAccessibilityTree(*g_doc);
    std::vector<int> index(nodes.size() + 2, -1);       // nodeId -> 数组下标
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (nodes[i].id >= 0 && static_cast<std::size_t>(nodes[i].id) < index.size()) index[nodes[i].id] = static_cast<int>(i);
    }
    int root = -1;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (nodes[i].role == "region" && nodes[i].name == "Sample page") root = static_cast<int>(i);
    }
    std::string tree;
    int total = 0, landmarks = 0, headings = 0, links = 0;
    if (root >= 0) {
        std::vector<bool> inside(nodes.size(), false), hidden(nodes.size(), false), shown(nodes.size(), false);
        std::vector<int> level(nodes.size(), 0);
        inside[root] = true;
        shown[root] = true;
        for (std::size_t i = root + 1; i < nodes.size(); ++i) {
            const int parent = nodes[i].parent >= 0 && static_cast<std::size_t>(nodes[i].parent) < index.size() ? index[nodes[i].parent] : -1;
            if (parent < 0 || !inside[parent]) continue;
            inside[i] = true;
            hidden[i] = nodes[i].hidden || hidden[parent];
            level[i] = level[parent] + (shown[parent] ? 1 : 0);
            shown[i] = !hidden[i] && nodes[i].role != "none" && nodes[i].role != "paragraph";
        }
        for (std::size_t i = root; i < nodes.size(); ++i) {
            if (!inside[i] || !shown[i]) continue;
            const auto& node = nodes[i];
            std::string line = std::string(static_cast<std::size_t>(level[i]) * 2, ' ') + node.role;
            if (showsName(node.role)) line += " \"" + shortName(node.name) + "\"";
            if (node.role == "heading") line += " (h" + std::to_string(node.level) + ")";
            tree += (tree.empty() ? "" : "\n") + line;
            ++total;
            if (static_cast<int>(i) != root && isLandmark(node.role)) ++landmarks;
            if (node.role == "heading") ++headings;
            if (node.role == "link") ++links;
        }
    }
    setText("axTree", tree);
    setText("axSummary", std::to_string(total) + (total == 1 ? " node, " : " nodes, ") + std::to_string(landmarks) + " landmarks, " +
                             std::to_string(headings) + " headings, " + std::to_string(links) + " links");
}

// 切换哪一版可见：hidden 属性 + 按钮的强调样式；然后重读无障碍树。
void show(bool semantic) {
    auto* semanticBox = g_doc->getElementById("semantic");
    auto* plainBox = g_doc->getElementById("plain");
    if (semantic) {
        semanticBox->removeAttribute("hidden");
        plainBox->setAttribute("hidden", "");
        g_doc->getElementById("semanticBtn")->addClass("kx-btn-primary");
        g_doc->getElementById("plainBtn")->removeClass("kx-btn-primary");
        setText("axNote", "Landmarks, headings and links are exposed: a screen reader can jump between them.");
    } else {
        plainBox->removeAttribute("hidden");
        semanticBox->setAttribute("hidden", "");
        g_doc->getElementById("plainBtn")->addClass("kx-btn-primary");
        g_doc->getElementById("semanticBtn")->removeClass("kx-btn-primary");
        setText("axNote", "Same layout, but every node is a generic container: there is nothing to navigate by.");
    }
    render();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Semantic HTML",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    show(true);

    doc->getElementById("semanticBtn")->addEventListener("click", [](kui::Event&) { show(true); });
    doc->getElementById("plainBtn")->addEventListener("click", [](kui::Event&) { show(false); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
