// 文件浏览器：宿主持有一棵 49 个节点的虚拟文件树（节点 = 名字、父节点、大小，大小 -1 是文件夹），页面上的路径、收藏、文件列表、详情和状态栏都由「当前文件夹 + 排序 + 过滤 + 选中项」现算。
// 导航：后退 / 前进 / 上一级 / 面包屑 / 侧栏的 Home 与收藏 / 双击文件夹或在文件夹上按回车 / 详情里的 Open folder，全走同一条历史（去一个新位置会清空前进栈，进入新文件夹时过滤框清空、选中取消）；
// 星标按钮 Favorite 把当前文件夹加进（或移出）侧栏的收藏；Grid / List 切换视图，Sort 下拉按名字 / 大小 / 类型排（文件夹总在前面，键相同按名字，名字不分大小写），过滤框按名字子串过滤当前文件夹。
// 点一项只改它的类名（不重画整个列表，所以点两下仍是同一个元素、双击能打开文件夹）；点列表空白处取消选中；Space / 回车选中键盘焦点所在的项，Backspace 回上一级；
// 右边详情显示选中项（没有选中时是当前文件夹），状态栏显示项数 / 选中 / 当前文件夹里文件的大小合计。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/showcase/03_file_browser";

struct Node {
    const char* name;
    int parent;
    int size;  // 千字节；-1 = 文件夹
};

// 下标就是节点编号（0 是根，显示成 Home）。
constexpr Node kNodes[] = {
    {"Home", -1, -1},            // 0
    {"Documents", 0, -1},        // 1
    {"Downloads", 0, -1},        // 2
    {"Music", 0, -1},            // 3
    {"Pictures", 0, -1},         // 4
    {"Projects", 0, -1},         // 5
    {"readme.txt", 0, 1},        // 6
    {"Reports", 1, -1},          // 7
    {"notes.txt", 1, 4},         // 8
    {"resume.docx", 1, 88},      // 9
    {"Q1-summary.pdf", 7, 2400}, // 10
    {"Q2-summary.pdf", 7, 2650}, // 11
    {"kui-sdk.zip", 2, 48200},   // 12
    {"setup.exe", 2, 3100},      // 13
    {"invoice.pdf", 2, 220},     // 14
    {"song1.mp3", 3, 4096},      // 15
    {"song2.mp3", 3, 5120},      // 16
    {"Holiday", 4, -1},          // 17
    {"logo.png", 4, 64},         // 18
    {"screenshot.png", 4, 512},  // 19
    {"beach.png", 17, 2048},     // 20
    {"sunset.png", 17, 1830},    // 21
    {"kui", 5, -1},              // 22
    {"website", 5, -1},          // 23
    {"index.html", 23, 8},       // 24
    {"style.css", 23, 12},       // 25
    {"app.js", 23, 20},          // 26
    {"src", 22, -1},             // 27
    {"include", 22, -1},         // 28
    {"tests", 22, -1},           // 29
    {"docs", 22, -1},            // 30
    {"build", 22, -1},           // 31
    {"CMakeLists.txt", 22, 3},   // 32
    {"LICENSE", 22, 2},          // 33
    {"README.md", 22, 6},        // 34
    {"main.cpp", 27, 12},        // 35
    {"window.cpp", 27, 48},      // 36
    {"render.cpp", 27, 96},      // 37
    {"style.cpp", 27, 64},       // 38
    {"kui.h", 28, 24},           // 39
    {"types.h", 28, 8},          // 40
    {"test_main.cpp", 29, 20},   // 41
    {"test_layout.cpp", 29, 36}, // 42
    {"guide.md", 30, 36},        // 43
    {"api.md", 30, 52},          // 44
    {"diagram.png", 30, 64},     // 45
    {"kui.dll", 31, 30720},      // 46
    {"kui.lib", 31, 1200},       // 47
    {"Trash", 0, -1},            // 48（空文件夹）
};
constexpr int kNodeCount = static_cast<int>(sizeof(kNodes) / sizeof(kNodes[0]));

struct State {
    kui::Document* doc = nullptr;
    int cwd = 22;  // 一开始在 /Projects/kui
    std::vector<int> backStack;
    std::vector<int> forwardStack;
    std::vector<int> favorites = {1, 2, 4, 5};
    std::string view = "grid";  // grid / list
    std::string sort = "name";  // name / size / type
    int selected = -1;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void setDisabled(const char* id, bool disabled) {
    auto* element = byId(id);
    if (disabled) element->setAttribute("disabled", "");
    else element->removeAttribute("disabled");
}

std::string lower(const std::string& text) {
    std::string out = text;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return out;
}

std::string escapeHtml(const std::string& text) {
    std::string out;
    for (char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            default: out += c;
        }
    }
    return out;
}

bool isFolder(int id) { return kNodes[id].size < 0; }

std::vector<int> childrenOf(int id) {
    std::vector<int> out;
    for (int i = 1; i < kNodeCount; ++i) {
        if (kNodes[i].parent == id) out.push_back(i);
    }
    return out;
}

// 小写扩展名（没有点就是空串）。
std::string extOf(int id) {
    const std::string name = kNodes[id].name;
    const std::size_t dot = name.rfind('.');
    return dot == std::string::npos ? std::string() : lower(name.substr(dot + 1));
}

std::string kindOf(int id) {
    if (isFolder(id)) return "Folder";
    const std::string ext = extOf(id);
    if (ext == "cpp" || ext == "h" || ext == "html" || ext == "css" || ext == "js") return "Source";
    if (ext == "png") return "Image";
    if (ext == "zip") return "Archive";
    if (ext == "pdf" || ext == "docx") return "Document";
    if (ext == "mp3") return "Audio";
    if (ext == "exe" || ext == "dll" || ext == "lib") return "Binary";
    return "Text";  // txt / md / 没有扩展名
}

// 图标上的小字：扩展名大写（没有扩展名写 TXT），文件夹没有。
std::string badgeOf(int id) {
    if (isFolder(id)) return "";
    std::string ext = extOf(id);
    if (ext.empty()) return "TXT";
    for (char& c : ext) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');  // 只转字母（mp3 里的 3 保持原样）
    }
    return ext;
}

std::string sizeText(int kb) {
    if (kb < 1024) return std::to_string(kb) + " KB";
    const int tenths = kb * 10 / 1024;
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " MB";
}

std::string itemsText(std::size_t n) { return std::to_string(n) + (n == 1 ? " item" : " items"); }

std::string pathOf(int id) {
    if (id == 0) return "/";
    std::string out;
    for (int n = id; n > 0; n = kNodes[n].parent) out = std::string("/") + kNodes[n].name + out;
    return out;
}

// 文件夹总在前；键相同按名字（不分大小写），再相同按编号。
bool before(int a, int b) {
    const bool fa = isFolder(a);
    const bool fb = isFolder(b);
    if (fa != fb) return fa;
    int cmp = 0;
    if (!fa && g.sort == "size") cmp = kNodes[a].size - kNodes[b].size;
    else if (!fa && g.sort == "type") cmp = kindOf(a).compare(kindOf(b));
    if (cmp == 0) cmp = lower(kNodes[a].name).compare(lower(kNodes[b].name));
    if (cmp == 0) return a < b;
    return cmp < 0;
}

std::string filterText() { return kui::examples::controlValue(byId("filter")); }

// 当前文件夹里过滤后、排好序的项。
std::vector<int> shownItems() {
    const std::string needle = lower(filterText());
    std::vector<int> out;
    for (int id : childrenOf(g.cwd)) {
        if (needle.empty() || lower(kNodes[id].name).find(needle) != std::string::npos) out.push_back(id);
    }
    std::sort(out.begin(), out.end(), before);
    return out;
}

bool isFavorite(int id) { return std::find(g.favorites.begin(), g.favorites.end(), id) != g.favorites.end(); }

void renderNav() {
    setDisabled("backBtn", g.backStack.empty());
    setDisabled("fwdBtn", g.forwardStack.empty());
    setDisabled("upBtn", g.cwd == 0);
    std::vector<int> chain;
    for (int n = g.cwd;; n = kNodes[n].parent) {
        chain.insert(chain.begin(), n);
        if (n == 0) break;
    }
    std::string html;
    for (std::size_t i = 0; i < chain.size(); ++i) {
        if (i > 0) html += "<span class=\"sep\">\xE2\x80\xBA</span>";
        html += "<button class=\"crumb\" type=\"button\" data-id=\"" + std::to_string(chain[i]) + "\" aria-current=\"" + (chain[i] == g.cwd ? "page" : "false") + "\">" +
                kNodes[chain[i]].name + "</button>";
    }
    byId("crumbs")->setInnerHTML(html);
    const bool fav = isFavorite(g.cwd);
    setText("favBtn", fav ? "Unfavorite" : "Favorite");
    byId("favBtn")->setAttribute("aria-pressed", fav ? "true" : "false");
    setDisabled("favBtn", g.cwd == 0);
    byId("home")->setAttribute("aria-current", g.cwd == 0 ? "true" : "false");
}

void renderFavs() {
    std::string html;
    for (int id : g.favorites) {
        html += "<button class=\"fav\" type=\"button\" data-id=\"" + std::to_string(id) + "\" aria-current=\"" + (id == g.cwd ? "true" : "false") + "\">" + kNodes[id].name + "</button>";
    }
    if (html.empty()) html = "<div class=\"nofav\">No favorites yet</div>";
    byId("favs")->setInnerHTML(html);
}

void renderFiles() {
    const std::vector<int> items = shownItems();
    std::string html;
    for (int id : items) {
        const bool sel = id == g.selected;
        std::string kind = kindOf(id);
        html += std::string("<div class=\"item") + (sel ? " sel" : "") + "\" role=\"option\" aria-selected=\"" + (sel ? "true" : "false") + "\" tabindex=\"0\" data-id=\"" +
                std::to_string(id) + "\"><span class=\"ico k-" + lower(kind) + "\">" + badgeOf(id) + "</span><span class=\"nm\">" + kNodes[id].name + "</span><span class=\"meta\">" +
                (isFolder(id) ? itemsText(childrenOf(id).size()) : sizeText(kNodes[id].size)) + "</span><span class=\"typ\">" + kind + "</span></div>";
    }
    if (items.empty()) {
        html = childrenOf(g.cwd).empty() ? std::string("<div class=\"empty\">This folder is empty</div>")
                                          : "<div class=\"empty\">No items match \"" + escapeHtml(filterText()) + "\"</div>";
    }
    auto* files = byId("files");
    files->setClassName("files " + g.view);
    files->setInnerHTML(html);
    byId("viewGrid")->setAttribute("aria-pressed", g.view == "grid" ? "true" : "false");
    byId("viewList")->setAttribute("aria-pressed", g.view == "list" ? "true" : "false");
}

void renderDetails() {
    const bool has = g.selected >= 0;
    const int id = has ? g.selected : g.cwd;
    setText("dTitle", has ? "Selected" : "Current folder");
    setText("dName", kNodes[id].name);
    setText("dKind", kindOf(id));
    setText("dSize", isFolder(id) ? itemsText(childrenOf(id).size()) : sizeText(kNodes[id].size));
    setText("dPath", pathOf(id));
    setDisabled("openBtn", !(has && isFolder(id)));
}

void renderStatus() {
    const std::vector<int> all = childrenOf(g.cwd);
    const std::vector<int> items = shownItems();
    setText("count", items.size() == all.size() ? itemsText(all.size()) : std::to_string(items.size()) + " of " + itemsText(all.size()));
    if (g.selected < 0) setText("selInfo", "No selection");
    else setText("selInfo", "1 selected \xC2\xB7 " + (isFolder(g.selected) ? itemsText(childrenOf(g.selected).size()) : sizeText(kNodes[g.selected].size)));
    int total = 0;
    for (int id : all) {
        if (!isFolder(id)) total += kNodes[id].size;
    }
    setText("total", "Files: " + sizeText(total));
}

void renderAll() {
    renderNav();
    renderFavs();
    renderFiles();
    renderDetails();
    renderStatus();
}

// 换到另一个文件夹：选中取消、过滤清空；record = 是否记进历史（后退 / 前进自己管栈）。
void arrive(int id) {
    g.cwd = id;
    g.selected = -1;
    kui::examples::setControlValue(byId("filter"), "");
    renderAll();
}

void go(int id) {
    if (id == g.cwd || !isFolder(id)) return;
    g.backStack.push_back(g.cwd);
    g.forwardStack.clear();
    arrive(id);
}

void goBack() {
    if (g.backStack.empty()) return;
    g.forwardStack.push_back(g.cwd);
    const int id = g.backStack.back();
    g.backStack.pop_back();
    arrive(id);
}

void goForward() {
    if (g.forwardStack.empty()) return;
    g.backStack.push_back(g.cwd);
    const int id = g.forwardStack.back();
    g.forwardStack.pop_back();
    arrive(id);
}

void goUp() {
    if (g.cwd == 0) return;
    go(kNodes[g.cwd].parent);
}

// 选中一项（只改类名与详情，不重画列表）；id < 0 取消选中。
void select(int id) {
    if (id == g.selected) return;
    auto* files = byId("files");
    if (g.selected >= 0) {
        if (auto* old = files->querySelector(".item[data-id=\"" + std::to_string(g.selected) + "\"]")) {
            old->setAttribute("class", "item");
            old->setAttribute("aria-selected", "false");
        }
    }
    g.selected = id;
    if (id >= 0) {
        if (auto* now = files->querySelector(".item[data-id=\"" + std::to_string(id) + "\"]")) {
            now->setAttribute("class", "item sel");
            now->setAttribute("aria-selected", "true");
        }
    }
    renderDetails();
    renderStatus();
}

int itemOf(kui::Event& e) {
    auto* target = kui::examples::eventTarget(e);
    auto* item = target ? target->closest(".item") : nullptr;
    if (item && item->hasAttribute("data-id")) return std::stoi(std::string(item->getAttribute("data-id")));
    return -1;
}

int dataIdOf(kui::Event& e, const char* selector) {
    auto* target = kui::examples::eventTarget(e);
    auto* element = target ? target->closest(selector) : nullptr;
    if (element && element->hasAttribute("data-id")) return std::stoi(std::string(element->getAttribute("data-id")));
    return -1;
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — File Browser",
        .width  = 900,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    renderAll();

    byId("backBtn")->addEventListener("click", [](kui::Event&) { goBack(); });
    byId("fwdBtn")->addEventListener("click", [](kui::Event&) { goForward(); });
    byId("upBtn")->addEventListener("click", [](kui::Event&) { goUp(); });
    byId("crumbs")->addEventListener("click", [](kui::Event& e) {
        const int id = dataIdOf(e, ".crumb");
        if (id >= 0) go(id);
    });
    byId("home")->addEventListener("click", [](kui::Event&) { go(0); });
    byId("favs")->addEventListener("click", [](kui::Event& e) {
        const int id = dataIdOf(e, ".fav");
        if (id >= 0) go(id);
    });
    byId("favBtn")->addEventListener("click", [](kui::Event&) {
        if (g.cwd == 0) return;
        auto it = std::find(g.favorites.begin(), g.favorites.end(), g.cwd);
        if (it == g.favorites.end()) g.favorites.push_back(g.cwd);
        else g.favorites.erase(it);
        renderNav();
        renderFavs();
    });
    byId("filter")->addEventListener("input", [](kui::Event&) {
        // 过滤结果里没有选中项了就取消选中。
        const std::vector<int> items = shownItems();
        if (g.selected >= 0 && std::find(items.begin(), items.end(), g.selected) == items.end()) g.selected = -1;
        renderFiles();
        renderDetails();
        renderStatus();
    });
    byId("sort")->addEventListener("change", [](kui::Event&) {
        g.sort = kui::examples::controlValue(byId("sort"));
        renderFiles();
    });
    byId("viewGrid")->addEventListener("click", [](kui::Event&) {
        g.view = "grid";
        renderFiles();
    });
    byId("viewList")->addEventListener("click", [](kui::Event&) {
        g.view = "list";
        renderFiles();
    });
    byId("files")->addEventListener("click", [](kui::Event& e) { select(itemOf(e)); });
    byId("files")->addEventListener("dblclick", [](kui::Event& e) {
        const int id = itemOf(e);
        if (id >= 0) go(id);
    });
    byId("files")->addEventListener("keydown", [](kui::Event& e) {
        const std::string key = static_cast<kui::KeyboardEvent&>(e).key();
        if (key == "Enter" || key == " ") {
            const int id = itemOf(e);
            if (id < 0) return;
            e.preventDefault();
            select(id);
            if (key == "Enter") go(id);
        } else if (key == "Backspace") {
            e.preventDefault();
            goUp();
        }
    });
    byId("openBtn")->addEventListener("click", [](kui::Event&) {
        if (g.selected >= 0) go(g.selected);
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
