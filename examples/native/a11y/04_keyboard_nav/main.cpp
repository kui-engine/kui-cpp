// 键盘导航：#menu（role=menu，五个 role=menuitem）用 roving tabindex——整组只有一个 Tab 停靠点（tabindex=0 的那一项），#menu 上的 keydown 监听实现：
// 上 / 下方向键移动（循环）、Home / End 跳两端、字母键跳到下一个以它开头的项（type-ahead，循环）、Enter / 空格打开当前项（#opened 写 Opened: <项>，
// 该项带 aria-current="true"）、Esc 关闭；点一项也聚焦并打开它（事件委托 + closest(".mi")）。挂在根元素上的 keydown 监听做两件事：全局快捷键
// 「/」与 Ctrl+K 聚焦过滤框（焦点已在过滤框里时「/」照常输入），以及 Key monitor——显示最近一次按键的 key / code、四个修饰键的亮灭，
// 并让快捷键表里对应的一行亮起（hit 类）。过滤框里 Esc 或向下方向键回到菜单当前项。#tabstop 从 DOM 里读出当前 tabindex=0 的是哪一项，
// 日志最新在上、留 6 行。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cctype>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/a11y/04_keyboard_nav";
constexpr std::size_t kLogLines = 6;

struct Item {
    const char* key;      // data-key
    const char* label;
};
constexpr Item kItems[] = {
    {"dashboard", "Dashboard"}, {"projects", "Projects"}, {"team", "Team Members"}, {"settings", "Settings"}, {"help", "Help"},
};
constexpr int kItemCount = 5;

struct State {
    kui::Document* doc = nullptr;
    int current = 0;               // roving tabindex 现在停在第几项
    int seq = 1;                   // 日志行的序号（#1 start）
    std::vector<std::string> log;
    std::string hitRow;            // 快捷键表里当前亮着的行的 id
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 日志最新的在最上面，只留最近 kLogLines 行。
void pushLog(const std::string& line) {
    g.log.insert(g.log.begin(), "#" + std::to_string(++g.seq) + " " + line);
    if (g.log.size() > kLogLines) g.log.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g.log.size(); ++i) joined += (i ? "\n" : "") + g.log[i];
    setText("log", joined);
}

kui::Element* item(int index) {
    return g.doc->querySelector(std::string("#menu [data-key=\"") + kItems[index].key + "\"]");
}

// #tabstop：从 DOM 里读出哪一项现在是 Tab 停靠点（tabindex="0"）。
void showTabStop() {
    std::string label = "none";
    for (int i = 0; i < kItemCount; ++i) {
        if (item(i)->getAttribute("tabindex") == "0") label = kItems[i].label;
    }
    setText("tabstop", "Tab stop: " + label);
}

// roving tabindex：只有目标项 tabindex=0，其余 -1；focus 为真时把键盘焦点带过去。
void moveTo(int index, bool focus) {
    g.current = index;
    for (int i = 0; i < kItemCount; ++i) item(i)->setAttribute("tabindex", i == index ? "0" : "-1");
    if (focus) item(index)->focus();
    showTabStop();
}

void activate(int index) {
    for (int i = 0; i < kItemCount; ++i) {
        if (i == index) item(i)->setAttribute("aria-current", "true");
        else item(i)->removeAttribute("aria-current");
    }
    setText("opened", std::string("Opened: ") + kItems[index].label);
}

void closeMenu() {
    for (int i = 0; i < kItemCount; ++i) item(i)->removeAttribute("aria-current");
    setText("opened", "Opened: none");
}

std::string keyName(const std::string& key) { return key == " " ? std::string("Space") : key; }

// 这个键在快捷键表里对应哪一行（没有对应就返回空串）。
std::string rowFor(const std::string& key, bool ctrl) {
    if (key == "Tab") return "rowTab";
    if (key == "ArrowUp" || key == "ArrowDown") return "rowArrows";
    if (key == "Home" || key == "End") return "rowHome";
    if (key == "Enter" || key == " ") return "rowEnter";
    if (key == "Escape") return "rowEsc";
    if (key == "/" || (ctrl && (key == "k" || key == "K"))) return "rowSlash";
    if (key.size() == 1 && std::isalpha(static_cast<unsigned char>(key[0])) && !ctrl) return "rowType";
    return "";
}

// Key monitor：最近一次按键、四个修饰键的亮灭、快捷键表里亮起的一行。
void monitor(const kui::KeyboardEvent& key) {
    const std::string name = key.key();
    setText("lastKey", "key: " + keyName(name) + " | code: " + std::string(key.code()));
    const struct { const char* id; bool on; } mods[] = {
        {"modCtrl", key.ctrlKey()}, {"modShift", key.shiftKey()}, {"modAlt", key.altKey()}, {"modMeta", key.metaKey()},
    };
    for (const auto& mod : mods) {
        auto* chip = g.doc->getElementById(mod.id);
        if (mod.on) chip->addClass("on");
        else chip->removeClass("on");
    }
    if (!g.hitRow.empty()) g.doc->getElementById(g.hitRow.c_str())->removeClass("hit");
    g.hitRow = rowFor(name, key.ctrlKey());
    if (!g.hitRow.empty()) g.doc->getElementById(g.hitRow.c_str())->addClass("hit");
}

void focusFilter(const std::string& how) {
    g.doc->getElementById("filter")->focus();
    pushLog(how + " -> filter");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Keyboard Navigation",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");
    showTabStop();

    // 菜单的键盘：方向键 / Home / End / 字母 type-ahead / Enter / 空格 / Esc。带 Ctrl / Alt / Meta 的组合键不在这里处理。
    doc->getElementById("menu")->addEventListener("keydown", [](kui::Event& e) {
        auto& key = static_cast<kui::KeyboardEvent&>(e);
        if (key.ctrlKey() || key.altKey() || key.metaKey()) return;
        const std::string name = key.key();
        int target = -1;
        if (name == "ArrowDown") target = (g.current + 1) % kItemCount;
        else if (name == "ArrowUp") target = (g.current + kItemCount - 1) % kItemCount;
        else if (name == "Home") target = 0;
        else if (name == "End") target = kItemCount - 1;
        else if (name.size() == 1 && std::isalpha(static_cast<unsigned char>(name[0]))) {
            const int wanted = std::tolower(static_cast<unsigned char>(name[0]));
            for (int step = 1; step <= kItemCount && target < 0; ++step) {
                const int index = (g.current + step) % kItemCount;
                if (std::tolower(static_cast<unsigned char>(kItems[index].label[0])) == wanted) target = index;
            }
            if (target < 0) return;                       // 没有以这个字母开头的项：什么都不做
        }
        if (target >= 0) {
            e.preventDefault();
            moveTo(target, true);
            pushLog(name + " -> " + kItems[target].label);
        } else if (name == "Enter" || name == " ") {
            e.preventDefault();
            activate(g.current);
            pushLog(keyName(name) + " -> open " + kItems[g.current].label);
        } else if (name == "Escape") {
            e.preventDefault();
            closeMenu();
            pushLog("Escape -> close");
        }
    });

    // 点一项：聚焦并打开它（事件委托：只在 #menu 上挂一个监听）。
    doc->getElementById("menu")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* row = target ? target->closest(".mi") : nullptr;
        if (!row) return;
        const std::string key = row->getAttribute("data-key");
        for (int i = 0; i < kItemCount; ++i) {
            if (key == kItems[i].key) {
                moveTo(i, true);
                activate(i);
                pushLog(std::string("click -> open ") + kItems[i].label);
            }
        }
    });

    // 过滤框：Esc 或向下方向键回到菜单当前项。
    doc->getElementById("filter")->addEventListener("keydown", [](kui::Event& e) {
        const std::string name = static_cast<kui::KeyboardEvent&>(e).key();
        if (name == "Escape" || name == "ArrowDown") {
            e.preventDefault();
            moveTo(g.current, true);
            pushLog(name + " -> menu");
        }
    });

    // 根元素上的 keydown：先更新 Key monitor，再处理全局快捷键（「/」与 Ctrl+K 聚焦过滤框；焦点已在过滤框里时「/」照常输入）。
    doc->documentElement()->addEventListener("keydown", [](kui::Event& e) {
        auto& key = static_cast<kui::KeyboardEvent&>(e);
        monitor(key);
        auto* target = kui::examples::eventTarget(e);
        const bool inFilter = target && target->getAttribute("id") == "filter";
        const std::string name = key.key();
        if (name == "/" && !key.ctrlKey() && !inFilter) {
            e.preventDefault();
            focusFilter("/");
        } else if ((name == "k" || name == "K") && key.ctrlKey()) {
            e.preventDefault();
            focusFilter("Ctrl+K");
        }
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
