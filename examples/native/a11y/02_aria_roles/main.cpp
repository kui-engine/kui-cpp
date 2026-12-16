// ARIA 角色与状态：四个小部件——标签页（tablist / tab / tabpanel，roving tabindex，方向键 / Home / End 切换并把焦点带过去）、
// 展开按钮（aria-expanded + hidden 的面板）、开关（role=switch + aria-checked，点击 / 空格 / 回车切换）、进度条
// （role=progressbar + aria-valuenow，-10 / +10 按钮；role=status 的实时区域写「Upload at N%」）。宿主随交互改它们的 aria-* 属性；
// 每次操作后向引擎要整棵无障碍树（Accessibility.getFullAXTree，进程内执行，见 demo_runtime.h 的 readAccessibilityTree），
// 按「角色 + 名称」找到各个小部件的节点，把引擎读到的状态写进右边的 Accessibility tree：tab 的 selected、button 的 expanded、
// switch 的 checked、progressbar 的 valueNow / valueMin / valueMax、status 的名称（文字内容）。读到的不是宿主自己记的状态，
// 而是引擎从 aria-* 属性算出来的可访问性信息。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cmath>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/a11y/02_aria_roles";

struct Tab {
    const char* id;
    const char* name;
    const char* panel;
};
constexpr Tab kTabs[] = {
    {"tabGeneral", "General", "Language, theme and start-up behaviour."},
    {"tabSecurity", "Security", "Password, two-factor sign-in and active sessions."},
    {"tabAdvanced", "Advanced", "Experimental flags and diagnostic logging."},
};
constexpr int kTabCount = 3;

struct State {
    kui::Document* doc = nullptr;
    int tab = 0;               // 当前选中的标签页
    int progress = 40;         // 进度条的值（0～100）
    std::string last = "none";
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

const kui::examples::AxNode* findNode(const std::vector<kui::examples::AxNode>& nodes, const char* role, const std::string& name) {
    for (const auto& node : nodes) {
        if (node.role == role && node.name == name) return &node;
    }
    return nullptr;
}

// 引擎眼里的小部件：每行 `<角色> "<名称>": <状态>`。
void render() {
    const auto nodes = kui::examples::readAccessibilityTree(*g.doc);
    std::string text;
    auto add = [&](const std::string& line) { text += (text.empty() ? "" : "\n") + line; };
    for (const auto& tab : kTabs) {
        const auto* node = findNode(nodes, "tab", tab.name);
        add(std::string("tab \"") + tab.name + "\": " + (!node ? "(not in the tree)" : node->selected ? "selected" : "not selected"));
    }
    const auto* details = findNode(nodes, "button", "Details");
    add(std::string("button \"Details\": ") + (!details ? "(not in the tree)" : details->expanded ? "expanded" : "collapsed"));
    const auto* notifications = findNode(nodes, "switch", "Notifications");
    add(std::string("switch \"Notifications\": ") + (!notifications ? "(not in the tree)" : notifications->checked ? "on" : "off"));
    const auto* upload = findNode(nodes, "progressbar", "Upload");
    add(upload ? "progressbar \"Upload\": " + std::to_string(std::lround(upload->valueNow)) + " of " +
                     std::to_string(std::lround(upload->valueMin)) + "-" + std::to_string(std::lround(upload->valueMax))
               : std::string("progressbar \"Upload\": (not in the tree)"));
    const std::string live = "Upload at " + std::to_string(g.progress) + "%";
    const auto* status = findNode(nodes, "status", live);
    add(status ? "status \"" + status->name + "\"" : std::string("status: (not in the tree)"));
    setText("axTree", text);
    setText("last", "last: " + g.last);
}

// 选中第 index 个标签页：aria-selected、roving tabindex、面板文字与 aria-labelledby 一起换；focus 为真时把键盘焦点带到新标签。
void selectTab(int index, bool focus) {
    g.tab = index;
    for (int i = 0; i < kTabCount; ++i) {
        auto* tab = byId(kTabs[i].id);
        tab->setAttribute("aria-selected", i == index ? "true" : "false");
        tab->setAttribute("tabindex", i == index ? "0" : "-1");
    }
    auto* panel = byId("tabpanel");
    panel->setTextContent(kTabs[index].panel);
    panel->setAttribute("aria-labelledby", kTabs[index].id);
    if (focus) byId(kTabs[index].id)->focus();
    g.last = std::string("selected tab ") + kTabs[index].name;
    render();
}

void toggleDetails() {
    auto* button = byId("discBtn");
    const bool open = button->getAttribute("aria-expanded") != "true";
    button->setAttribute("aria-expanded", open ? "true" : "false");
    if (open) byId("discPanel")->removeAttribute("hidden");
    else byId("discPanel")->setAttribute("hidden", "");
    g.last = open ? "details expanded" : "details collapsed";
    render();
}

void toggleSwitch() {
    auto* sw = byId("sw");
    const bool on = sw->getAttribute("aria-checked") != "true";
    sw->setAttribute("aria-checked", on ? "true" : "false");
    setText("swLabel", std::string("Notifications: ") + (on ? "on" : "off"));
    g.last = on ? "notifications on" : "notifications off";
    render();
}

void changeProgress(int delta) {
    const int next = g.progress + delta < 0 ? 0 : g.progress + delta > 100 ? 100 : g.progress + delta;
    g.progress = next;
    byId("bar")->setAttribute("aria-valuenow", std::to_string(next));
    byId("barFill")->style()->setProperty("width", std::to_string(next) + "%");
    setText("live", "Upload at " + std::to_string(next) + "%");
    g.last = "upload " + std::to_string(next) + "%";
    render();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — ARIA Roles",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    render();

    for (int i = 0; i < kTabCount; ++i) {
        byId(kTabs[i].id)->addEventListener("click", [i](kui::Event&) { selectTab(i, false); });
    }
    // 标签页的键盘：左右方向键循环、Home / End 跳到两端，并把焦点带到新标签（roving tabindex：只有选中的那个在 Tab 顺序里）。
    byId("tablist")->addEventListener("keydown", [](kui::Event& e) {
        const std::string key = static_cast<kui::KeyboardEvent&>(e).key();
        int next = -1;
        if (key == "ArrowRight") next = (g.tab + 1) % kTabCount;
        else if (key == "ArrowLeft") next = (g.tab + kTabCount - 1) % kTabCount;
        else if (key == "Home") next = 0;
        else if (key == "End") next = kTabCount - 1;
        if (next < 0) return;
        e.preventDefault();
        selectTab(next, true);
    });

    byId("discBtn")->addEventListener("click", [](kui::Event&) { toggleDetails(); });

    byId("sw")->addEventListener("click", [](kui::Event&) { toggleSwitch(); });
    byId("sw")->addEventListener("keydown", [](kui::Event& e) {
        const std::string key = static_cast<kui::KeyboardEvent&>(e).key();
        if (key == " " || key == "Enter") {
            e.preventDefault();
            toggleSwitch();
        }
    });

    byId("decBtn")->addEventListener("click", [](kui::Event&) { changeProgress(-10); });
    byId("incBtn")->addEventListener("click", [](kui::Event&) { changeProgress(10); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
