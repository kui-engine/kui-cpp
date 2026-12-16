// 看板：宿主持有全部卡片（编号、标题、说明、标签、优先级、所在列，列表顺序就是列内顺序），四列与每张卡片都由这份数据现算。
// 拖放：卡片是 draggable="true"，dragstart 把卡片编号放进 DataTransfer、卡片变淡；列在 dragenter / dragover 里接受（preventDefault）并高亮，drop 时读回编号：
// 落在某张卡片上就插到它前面，落在列标题 / 空白处就排到列尾；落在自己身上、或结果与原来一样，什么也不改。「In Progress」最多 3 张（WIP 限制）：满了的列上会变红，
// drop 被拒绝并在状态行说明（列内换位不受限）。键盘：聚焦一张卡片，← / → 换到相邻的列（排到列尾，同样受 WIP 限制）、↑ / ↓ 在列内换位，换完焦点留在这张卡片上。
// 「In Progress」的计数写成 n/3。顶部输入框 + 标签下拉 + Add card（回车也行）往 Todo 里加一张卡片；卡片右上角的 × 删除它。每列的计数、总数与完成百分比（整数除法）、进度条随之更新，状态行写最近一次动作。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/showcase/06_kanban_board";
constexpr int kCols = 4;
constexpr int kDoing = 1;
constexpr int kWipLimit = 3;

const char* const kColIds[kCols] = {"todo", "doing", "review", "done"};
const char* const kColNames[kCols] = {"Todo", "In Progress", "Review", "Done"};
const char* const kTagValues[3] = {"feature", "bug", "docs"};
const char* const kTagLabels[3] = {"Feature", "Bug", "Docs"};
const char* const kTagClasses[3] = {"t-feat", "t-bug", "t-docs"};
const char* const kPrioLabels[3] = {"High", "Medium", "Low"};

struct Card {
    int id;
    std::string title;
    std::string desc;
    int tag;   // 0 Feature / 1 Bug / 2 Docs
    int prio;  // 0 High / 1 Medium / 2 Low
    int col;
};

struct State {
    kui::Document* doc = nullptr;
    std::vector<Card> cards;
    int nextId = 9;
    int dragId = -1;  // 正在拖的卡片（浏览器在 dragover 里读不到 DataTransfer 的数据，高亮要靠宿主自己记）
    std::string status = "Drag a card to another column, or focus it and use the arrow keys.";
};

State g;

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id); }

void setText(const std::string& id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

std::string trim(const std::string& text) {
    std::size_t a = 0;
    std::size_t b = text.size();
    while (a < b && (text[a] == ' ' || text[a] == '\t')) ++a;
    while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t')) --b;
    return text.substr(a, b - a);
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

int indexOfCard(int id) {
    for (std::size_t i = 0; i < g.cards.size(); ++i) {
        if (g.cards[i].id == id) return static_cast<int>(i);
    }
    return -1;
}

std::vector<int> idsIn(int col) {
    std::vector<int> ids;
    for (const Card& card : g.cards) {
        if (card.col == col) ids.push_back(card.id);
    }
    return ids;
}

int countIn(int col) { return static_cast<int>(idsIn(col).size()); }

int colOfName(const std::string& id) {
    for (int c = 0; c < kCols; ++c) {
        if (id == kColIds[c]) return c;
    }
    return -1;
}

std::string columnClass(int col, bool over, bool full) {
    std::string cls = "column";
    if (col == kDoing && countIn(kDoing) >= kWipLimit) cls += " at-limit";
    if (over) cls += full ? " over full" : " over";
    return cls;
}

std::string quoteTitle(const std::string& title) { return "\"" + title + "\""; }

// 把整份状态推回页面：四列的卡片、计数、满员样式，顶部的总数 / 完成百分比 / 进度条，状态行。
void render() {
    for (int c = 0; c < kCols; ++c) {
        std::string html;
        int count = 0;
        for (const Card& card : g.cards) {
            if (card.col != c) continue;
            ++count;
            const std::string id = std::to_string(card.id);
            html += "<div class=\"task\" id=\"card-" + id + "\" data-id=\"" + id + "\" draggable=\"true\" tabindex=\"0\" role=\"listitem\">";
            html += "<div class=\"task-top\"><h4>" + escapeHtml(card.title) + "</h4><button class=\"task-del\" type=\"button\" data-id=\"" + id +
                    "\" aria-label=\"Delete " + escapeHtml(card.title) + "\">×</button></div>";
            html += "<p>" + escapeHtml(card.desc) + "</p>";
            html += std::string("<div class=\"task-meta\"><span class=\"kx-tag ") + kTagClasses[card.tag] + "\">" + kTagLabels[card.tag] +
                    "</span><span class=\"priority\">" + kPrioLabels[card.prio] + "</span></div></div>";
        }
        if (count == 0) html = "<div class=\"empty\">Drop a card here</div>";
        byId(std::string("cards-") + kColIds[c])->setInnerHTML(html);
        setText(std::string("count-") + kColIds[c], c == kDoing ? std::to_string(count) + "/" + std::to_string(kWipLimit) : std::to_string(count));
        byId(std::string("col-") + kColIds[c])->setClassName(columnClass(c, false, false));
    }
    const int total = static_cast<int>(g.cards.size());
    const int done = countIn(3);
    const int percent = total == 0 ? 0 : done * 100 / total;
    setText("summary", std::to_string(total) + (total == 1 ? " card" : " cards") + " · " + std::to_string(done) + " done (" + std::to_string(percent) + "%)");
    byId("barFill")->setAttribute("style", "width: " + std::to_string(percent) + "%");
    setText("status", g.status);
}

// 把卡片 id 移到 toCol：beforeId >= 0 时插到那张卡片前面，否则排到列尾。返回「列里的顺序变了」。被 WIP 限制拒绝时只改状态行（不重画）。
bool moveCard(int id, int toCol, int beforeId) {
    const int index = indexOfCard(id);
    if (index < 0) return false;
    Card card = g.cards[static_cast<std::size_t>(index)];
    if (beforeId == id) return false;
    if (toCol == kDoing && card.col != kDoing && countIn(kDoing) >= kWipLimit) {
        g.status = std::string(kColNames[kDoing]) + " is full (" + std::to_string(kWipLimit) + " cards max).";
        setText("status", g.status);
        return false;
    }
    const bool sameColumn = card.col == toCol;
    const std::vector<int> before = idsIn(toCol);
    g.cards.erase(g.cards.begin() + index);
    card.col = toCol;
    if (beforeId >= 0 && indexOfCard(beforeId) >= 0) g.cards.insert(g.cards.begin() + indexOfCard(beforeId), card);
    else g.cards.push_back(card);
    if (sameColumn && idsIn(toCol) == before) return false;
    g.status = (sameColumn ? "Reordered " : "Moved ") + quoteTitle(card.title) + (sameColumn ? " in " : " to ") + kColNames[toCol];
    return true;
}

void focusCard(int id) {
    if (auto* element = byId("card-" + std::to_string(id))) element->focus();
}

int cardIdOf(kui::Element* element) {
    if (!element || !element->hasAttribute("data-id")) return -1;
    return std::atoi(std::string(element->getAttribute("data-id")).c_str());
}

void addCard() {
    const std::string title = trim(kui::examples::controlValue(byId("newTitle")));
    if (title.empty()) {
        g.status = "Enter a title for the new card.";
        setText("status", g.status);
        byId("newTitle")->focus();
        return;
    }
    const std::string tagValue = kui::examples::controlValue(byId("newTag"));
    int tag = 0;
    for (int i = 0; i < 3; ++i) {
        if (tagValue == kTagValues[i]) tag = i;
    }
    g.cards.push_back({g.nextId++, title, "No description yet.", tag, 1, 0});
    kui::examples::setControlValue(byId("newTitle"), "");
    g.status = "Added " + quoteTitle(title) + " to Todo";
    render();
    byId("newTitle")->focus();
}

// 拖动时列的高亮：只有悬停的那一列带 over，满员的 In Progress（拖的卡片不是它自己的）再带 full。
void highlightColumn(int hovered) {
    const int dragIndex = indexOfCard(g.dragId);
    const bool full = hovered == kDoing && dragIndex >= 0 && g.cards[static_cast<std::size_t>(dragIndex)].col != kDoing && countIn(kDoing) >= kWipLimit;
    for (int c = 0; c < kCols; ++c) byId(std::string("col-") + kColIds[c])->setClassName(columnClass(c, c == hovered, c == hovered && full));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Kanban Board",
        .width  = 1000,
        .height = 650,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.cards = {
        {1, "Implement CSS grid auto-flow", "Add dense packing algorithm for grid layout.", 0, 0, 0},
        {2, "Update API documentation", "Document new Platform methods and examples.", 2, 1, 0},
        {3, "Fix scrollbar overlap", "Scrollbar overlaps content in overflow containers.", 1, 0, 0},
        {4, "Add backdrop-filter support", "Implement CSS backdrop-filter with Skia.", 0, 0, 1},
        {5, "Optimize paint invalidation", "Reduce unnecessary repaints on DOM changes.", 0, 1, 1},
        {6, "Multi-column layout engine", "CSS multi-column with column-span support.", 0, 1, 2},
        {7, "Flexbox gap property", "Added row-gap and column-gap support.", 0, 0, 3},
        {8, "Fix margin collapse bug", "Adjacent margins now collapse correctly.", 1, 0, 3},
    };
    render();

    auto* board = byId("board");

    board->addEventListener("dragstart", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        const int id = cardIdOf(target ? target->closest(".task") : nullptr);
        if (id < 0) return;
        g.dragId = id;
        kui::examples::setDragData(e, "text/plain", std::to_string(id));
        byId("card-" + std::to_string(id))->setClassName("task dragging");
    });
    // dragenter / dragover：落在列里就接受（preventDefault 之后才会有 drop），并高亮这一列。两个事件共用同一个具名 lambda（左值直接传两次）。
    auto acceptDrop = [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* column = target ? target->closest(".column") : nullptr;
        if (!column || g.dragId < 0) return;
        e.preventDefault();
        highlightColumn(colOfName(std::string(column->getAttribute("data-col"))));
    };
    board->addEventListener("dragenter", acceptDrop);
    board->addEventListener("dragover", acceptDrop);
    board->addEventListener("drop", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* column = target ? target->closest(".column") : nullptr;
        if (!column) return;
        e.preventDefault();
        const std::string data = kui::examples::dragData(e, "text/plain");
        const int id = data.empty() ? -1 : std::atoi(data.c_str());
        const int toCol = colOfName(std::string(column->getAttribute("data-col")));
        const int beforeId = cardIdOf(target->closest(".task"));
        g.dragId = -1;
        if (id >= 0 && toCol >= 0) moveCard(id, toCol, beforeId);
        render();
    });
    board->addEventListener("dragend", [](kui::Event&) {
        g.dragId = -1;
        render();
    });

    board->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* button = target ? target->closest("button.task-del") : nullptr;
        const int id = cardIdOf(button);
        const int index = indexOfCard(id);
        if (index < 0) return;
        g.status = "Deleted " + quoteTitle(g.cards[static_cast<std::size_t>(index)].title);
        g.cards.erase(g.cards.begin() + index);
        render();
    });

    board->addEventListener("keydown", [](kui::Event& e) {
        auto& key = static_cast<kui::KeyboardEvent&>(e);
        const std::string name = key.key();
        if (name != "ArrowLeft" && name != "ArrowRight" && name != "ArrowUp" && name != "ArrowDown") return;
        auto* target = kui::examples::eventTarget(e);
        if (!target || !target->hasAttribute("data-id") || target->hasAttribute("aria-label")) return;  // 只处理卡片本身，× 按钮带 aria-label
        const int id = cardIdOf(target);
        const int index = indexOfCard(id);
        if (index < 0) return;
        e.preventDefault();
        const int col = g.cards[static_cast<std::size_t>(index)].col;
        bool changed = false;
        if (name == "ArrowLeft" || name == "ArrowRight") {
            const int toCol = col + (name == "ArrowLeft" ? -1 : 1);
            if (toCol < 0 || toCol >= kCols) return;
            changed = moveCard(id, toCol, -1);
        } else {
            const std::vector<int> ids = idsIn(col);
            int p = 0;
            while (ids[static_cast<std::size_t>(p)] != id) ++p;
            const int n = static_cast<int>(ids.size());
            if (name == "ArrowUp") {
                if (p == 0) return;
                changed = moveCard(id, col, ids[static_cast<std::size_t>(p - 1)]);
            } else {
                if (p == n - 1) return;
                changed = moveCard(id, col, p + 2 < n ? ids[static_cast<std::size_t>(p + 2)] : -1);
            }
        }
        if (!changed) return;
        render();
        focusCard(id);
    });

    byId("addBtn")->addEventListener("click", [](kui::Event&) { addCard(); });
    byId("newTitle")->addEventListener("keydown", [](kui::Event& e) {
        auto& key = static_cast<kui::KeyboardEvent&>(e);
        if (key.key() != "Enter") return;
        e.preventDefault();
        addCard();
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
