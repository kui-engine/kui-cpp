// 列表视图组件（ARIA listbox 模式）：宿主持有 8 个成员（姓名、职位、状态 Active / Away / Offline）与每个成员是否还在、是否选中，每次变化后把「过滤后、排好序的行」重画成 #list 里的
// role="option"：头像（姓名首字母）、姓名、职位、状态标签，选中的行加 .sel 并带 aria-selected="true"，整个列表只有当前行是 tabindex="0"（roving tabindex）。
// 过滤框 #filter 在姓名与职位里找子串（不分大小写）；排序键 Name / Role / Status（#sortName 等，aria-pressed）加升降序按钮（相同的键按成员编号定先后，所以顺序确定）；
// 单选时点一行只选它，勾上 Multi-select 后点一行是切换，从多选回到单选时只保留显示顺序里第一个选中的。键盘：keydown 挂在 #list 上（事件委托，从事件目标找最近的 .li 取 data-id）——
// 上 / 下 / Home / End 移动当前行（单选时选中跟着走，多选时只移动焦点），空格或回车在单选时选中、多选时切换。Select all（只在多选可用）、Clear selection、Remove selected
// （删掉显示着的选中行）、Restore（把删掉的成员放回来）在列表下面。每次重画后焦点交给当前行（刚被点 / 被按键聚焦的行已经被重画掉了）。右边 State 读回选中的姓名、当前行、排序与模式。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/10_list_view";

struct Member {
    const char* name;
    const char* role;
    int status;   // 0 Active、1 Away、2 Offline
};

constexpr Member kMembers[] = {
    {"Alice Liu", "Frontend", 0},    // 0
    {"Bob Kim", "Backend", 0},       // 1
    {"Carol Wang", "Designer", 1},   // 2
    {"Dave Miller", "DevOps", 2},    // 3
    {"Eve Johnson", "PM", 0},        // 4
    {"Frank Zhou", "Backend", 1},    // 5
    {"Grace Park", "Frontend", 2},   // 6
    {"Henry Ito", "Designer", 0},    // 7
};
constexpr int kCount = static_cast<int>(sizeof(kMembers) / sizeof(kMembers[0]));
const char* const kStatusNames[] = {"Active", "Away", "Offline"};
const char* const kStatusClasses[] = {"kx-tag kx-tag-success", "kx-tag kx-tag-warning", "kx-tag"};

struct State {
    kui::Document* doc = nullptr;
    bool present[kCount];
    bool selected[kCount] = {};
    int active = -1;               // 当前行（成员编号），-1 = 还没有
    std::string sortKey = "name";  // name / role / status
    bool ascending = true;
    bool multi = false;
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

std::string filterText() { return kui::examples::controlValue(byId("filter")); }

// 过滤后、排好序的成员编号：键相同按编号小的在前（降序只反转键的比较，不反转这个先后）。
std::vector<int> shownRows() {
    const std::string needle = lower(filterText());
    std::vector<int> rows;
    for (int i = 0; i < kCount; ++i) {
        if (!g.present[i]) continue;
        if (needle.empty() || lower(kMembers[i].name).find(needle) != std::string::npos ||
            lower(kMembers[i].role).find(needle) != std::string::npos) {
            rows.push_back(i);
        }
    }
    std::sort(rows.begin(), rows.end(), [](int a, int b) {
        int cmp = 0;
        if (g.sortKey == "name") cmp = std::string(kMembers[a].name).compare(kMembers[b].name);
        else if (g.sortKey == "role") cmp = std::string(kMembers[a].role).compare(kMembers[b].role);
        else cmp = kMembers[a].status - kMembers[b].status;
        if (!g.ascending) cmp = -cmp;
        if (cmp != 0) return cmp < 0;
        return a < b;
    });
    return rows;
}

std::string initials(const std::string& name) {
    std::string out;
    bool start = true;
    for (char c : name) {
        if (c == ' ') {
            start = true;
        } else if (start && out.size() < 2) {
            out += c;
            start = false;
        } else {
            start = false;
        }
    }
    return out;
}

// 重画整个列表；focusId >= 0 时把焦点交给那一行。
void render(int focusId) {
    const auto rows = shownRows();
    int total = 0;
    for (bool present : g.present) total += present ? 1 : 0;
    const bool activeShown = std::find(rows.begin(), rows.end(), g.active) != rows.end();
    const int current = activeShown ? g.active : (rows.empty() ? -1 : rows.front());

    std::string html;
    std::string names;
    int selectedShown = 0;
    for (int i : rows) {
        const Member& member = kMembers[i];
        const bool selected = g.selected[i];
        if (selected) {
            ++selectedShown;
            names += (names.empty() ? "" : ", ") + std::string(member.name);
        }
        html += std::string("<div class=\"li") + (selected ? " sel" : "") + "\" role=\"option\" aria-selected=\"" + (selected ? "true" : "false") +
                "\" tabindex=\"" + (i == current ? "0" : "-1") + "\" data-id=\"" + std::to_string(i) + "\"><span class=\"av c" +
                std::to_string(i % 5) + "\">" + initials(member.name) + "</span><span class=\"who\">" + member.name + "</span><span class=\"role\">" +
                member.role + "</span><span class=\"" + kStatusClasses[member.status] + "\">" + kStatusNames[member.status] + "</span></div>";
    }
    if (rows.empty()) {
        html = total == 0 ? std::string("<div class=\"empty\">No members</div>")
                          : "<div class=\"empty\">No members match \"" + escapeHtml(filterText()) + "\"</div>";
    }
    auto* list = byId("list");
    list->setInnerHTML(html);
    list->setAttribute("aria-multiselectable", g.multi ? "true" : "false");

    setText("status", std::to_string(rows.size()) + " of " + std::to_string(total) + " shown, " + std::to_string(selectedShown) + " selected");
    setText("selected", names.empty() ? std::string("none") : names);
    setText("active", activeShown ? std::string(kMembers[g.active].name) : std::string("-"));
    const char* keyName = g.sortKey == "name" ? "Name" : g.sortKey == "role" ? "Role" : "Status";
    setText("sortInfo", std::string(keyName) + (g.ascending ? ", ascending" : ", descending"));
    setText("modeInfo", g.multi ? "multi" : "single");
    setText("dirBtn", g.ascending ? "Ascending" : "Descending");
    for (const char* key : {"name", "role", "status"}) {
        std::string id = std::string("sort") + static_cast<char>(key[0] - 'a' + 'A') + (key + 1);
        byId(id.c_str())->setAttribute("aria-pressed", g.sortKey == key ? "true" : "false");
    }
    setDisabled("selAll", !g.multi || rows.empty());
    setDisabled("removeSel", selectedShown == 0);
    setDisabled("restore", total == kCount);

    if (focusId >= 0) {
        if (auto* row = list->querySelector(".li[data-id=\"" + std::to_string(focusId) + "\"]")) row->focus();
    }
}

// 点 / 按键「选一行」：单选只留它，多选切换它；当前行跟着变。
void choose(int id) {
    if (!g.multi) {
        for (bool& flag : g.selected) flag = false;
        g.selected[id] = true;
    } else {
        g.selected[id] = !g.selected[id];
    }
    g.active = id;
    render(id);
}

void moveTo(int id) {
    g.active = id;
    if (!g.multi) {
        for (bool& flag : g.selected) flag = false;
        g.selected[id] = true;
    }
    render(id);
}

int rowOf(kui::Event& e, int fallback) {
    auto* target = kui::examples::eventTarget(e);
    auto* row = target ? target->closest(".li") : nullptr;
    if (row && row->hasAttribute("data-id")) return std::stoi(std::string(row->getAttribute("data-id")));
    return fallback;
}

void onKey(kui::Event& e) {
    const std::string key = static_cast<kui::KeyboardEvent&>(e).key();
    const auto rows = shownRows();
    if (rows.empty()) return;
    const int cur = rowOf(e, g.active >= 0 ? g.active : rows.front());
    std::size_t pos = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i] == cur) pos = i;
    }
    bool handled = true;
    if (key == "ArrowDown") {
        if (pos + 1 < rows.size()) moveTo(rows[pos + 1]);
    } else if (key == "ArrowUp") {
        if (pos > 0) moveTo(rows[pos - 1]);
    } else if (key == "Home") {
        moveTo(rows.front());
    } else if (key == "End") {
        moveTo(rows.back());
    } else if (key == "Enter" || key == " ") {
        choose(cur);
    } else {
        handled = false;
    }
    if (handled) e.preventDefault();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — List View",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    for (bool& present : g.present) present = true;
    render(-1);

    byId("list")->addEventListener("click", [](kui::Event& e) {
        const int id = rowOf(e, -1);
        if (id >= 0) choose(id);
    });
    byId("list")->addEventListener("keydown", [](kui::Event& e) { onKey(e); });
    byId("filter")->addEventListener("input", [](kui::Event&) { render(-1); });

    for (const char* key : {"name", "role", "status"}) {
        std::string id = std::string("sort") + static_cast<char>(key[0] - 'a' + 'A') + (key + 1);
        const std::string sortKey = key;
        byId(id.c_str())->addEventListener("click", [sortKey](kui::Event&) {
            g.sortKey = sortKey;
            render(-1);
        });
    }
    byId("dirBtn")->addEventListener("click", [](kui::Event&) {
        g.ascending = !g.ascending;
        render(-1);
    });

    // 多选 <-> 单选：回到单选时只保留显示顺序里第一个选中的。
    byId("multi")->addEventListener("change", [](kui::Event&) {
        g.multi = kui::examples::controlChecked(byId("multi"));
        if (!g.multi) {
            int keep = -1;
            for (int i : shownRows()) {
                if (g.selected[i]) { keep = i; break; }
            }
            for (bool& flag : g.selected) flag = false;
            if (keep >= 0) g.selected[keep] = true;
        }
        render(-1);
    });

    byId("selAll")->addEventListener("click", [](kui::Event&) {
        for (int i : shownRows()) g.selected[i] = true;
        render(-1);
    });
    byId("clearSel")->addEventListener("click", [](kui::Event&) {
        for (bool& flag : g.selected) flag = false;
        render(-1);
    });
    byId("removeSel")->addEventListener("click", [](kui::Event&) {
        for (int i : shownRows()) {
            if (!g.selected[i]) continue;
            g.present[i] = false;
            g.selected[i] = false;
            if (g.active == i) g.active = -1;
        }
        render(-1);
    });
    byId("restore")->addEventListener("click", [](kui::Event&) {
        for (bool& present : g.present) present = true;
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
