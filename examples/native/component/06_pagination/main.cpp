// 分页组件：87 条发票（宿主按下标算出编号、客户、金额与状态，没有存储）分页显示。每页条数可选 5 / 10 / 25（换每页条数时保持页首那一条仍在页内：
// 新页码 = 页首条目的下标 / 新每页条数 + 1），页码带省略号——总页数 ≤ 7 时全画，否则固定画 7 个位置：靠前（页码 ≤ 4）是 1～5 … 末页，靠后是 1 … 末 5 页，
// 中间是 1 … 当前页 ±1 … 末页；Prev / Next 在两端带 disabled，当前页的按钮带 aria-current="page"，每个页码按钮有 aria-label="Page N"。点击用事件委托
// （#pager 上一个 click 监听，目标 closest(".pg") 再读 data-page）；点完后页码按钮被重画了，焦点回到新当前页的按钮。右边：State 读回页码 / 当前显示的区间 /
// 每页条数，Rows per page 是三个 aria-pressed 的分段按钮，Jump to page 在输入框里写页码、点 Go 或回车（超出范围夹到两端，不是数字就提示）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cctype>
#include <cstdio>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/06_pagination";
constexpr int kTotal = 87;
constexpr int kSizes[] = {5, 10, 25};
const char* const kCustomers[] = {"Acme Corp", "Globex", "Initech", "Umbrella", "Hooli", "Stark Ind"};
const char* const kStatuses[] = {"Paid", "Pending", "Overdue"};
const char* const kStatusClasses[] = {"kx-tag-success", "kx-tag-warning", "kx-tag-danger"};

struct State {
    kui::Document* doc = nullptr;
    int page = 1;
    int size = 10;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

int pageCount() { return (kTotal + g.size - 1) / g.size; }

// 第 n 条（从 1 起）的一行：序号、发票号、客户、金额、状态标签。
std::string rowHtml(int n) {
    char invoice[16];
    std::snprintf(invoice, sizeof invoice, "INV-%04d", n);
    const int amount = (n * 37) % 900 + 100;
    const int status = n % 3;
    return "<div class=\"row\"><span class=\"num\">#" + std::to_string(n) + "</span><span class=\"name\">" + invoice +
           "</span><span class=\"who\">" + kCustomers[n % 6] + "</span><span class=\"amt\">$" + std::to_string(amount) +
           "</span><span class=\"kx-tag " + kStatusClasses[status] + "\">" + kStatuses[status] + "</span></div>";
}

std::string pageButton(int page, const char* label, const char* ariaLabel, bool current, bool disabled) {
    std::string html = "<button class=\"kx-btn kx-btn-sm pg\" type=\"button\" data-page=\"" + std::to_string(page) + "\" aria-label=\"" + ariaLabel + "\"";
    if (current) html += " aria-current=\"page\"";
    if (disabled) html += " disabled";
    return html + ">" + label + "</button>";
}

// 页码窗口：≤ 7 页全画；否则固定 7 个位置（0 表示省略号）。
std::vector<int> pageWindow(int page, int pages) {
    std::vector<int> items;
    if (pages <= 7) {
        for (int i = 1; i <= pages; ++i) items.push_back(i);
    } else if (page <= 4) {
        items = {1, 2, 3, 4, 5, 0, pages};
    } else if (page >= pages - 3) {
        items = {1, 0, pages - 4, pages - 3, pages - 2, pages - 1, pages};
    } else {
        items = {1, 0, page - 1, page, page + 1, 0, pages};
    }
    return items;
}

void render() {
    const int pages = pageCount();
    if (g.page < 1) g.page = 1;
    if (g.page > pages) g.page = pages;
    const int first = (g.page - 1) * g.size + 1;
    const int last = first + g.size - 1 > kTotal ? kTotal : first + g.size - 1;

    std::string rows;
    for (int n = first; n <= last; ++n) rows += rowHtml(n);
    byId("rows")->setInnerHTML(rows);

    std::string pager = pageButton(g.page - 1, "\xE2\x80\xB9", "Previous page", false, g.page <= 1);   // ‹
    for (int item : pageWindow(g.page, pages)) {
        if (item == 0) pager += "<span class=\"gap\" aria-hidden=\"true\">\xE2\x80\xA6</span>";          // …
        else pager += pageButton(item, std::to_string(item).c_str(), ("Page " + std::to_string(item)).c_str(), item == g.page, false);
    }
    pager += pageButton(g.page + 1, "\xE2\x80\xBA", "Next page", false, g.page >= pages);               // ›
    byId("pager")->setInnerHTML(pager);

    setText("pageInfo", "Page " + std::to_string(g.page) + " of " + std::to_string(pages));
    setText("showing", std::to_string(first) + "-" + std::to_string(last) + " of " + std::to_string(kTotal));
    setText("sizeInfo", std::to_string(g.size));
    for (int size : kSizes) {
        byId(("size" + std::to_string(size)).c_str())->setAttribute("aria-pressed", size == g.size ? "true" : "false");
    }
}

// 去第 page 页（夹在 1..总页数里）；fromPager 为真时把焦点还给新当前页的按钮（旧按钮已经被重画掉了）。
void goTo(int page, bool fromPager) {
    g.page = page;
    render();
    if (!fromPager) return;
    if (auto* current = byId("pager")->querySelector("[aria-current=\"page\"]")) current->focus();
}

// Jump to page：输入框里的内容 → 页码。
void jump() {
    const std::string text = kui::examples::controlValue(byId("jump"));
    const int pages = pageCount();
    std::string digits;
    for (char c : text) {
        if (!std::isspace(static_cast<unsigned char>(c))) digits += c;
    }
    bool numeric = !digits.empty();
    for (char c : digits) {
        if (!std::isdigit(static_cast<unsigned char>(c))) numeric = false;
    }
    if (!numeric || digits.size() > 6) {
        setText("jumpMsg", "Enter a number from 1 to " + std::to_string(pages));
        return;
    }
    const int wanted = std::stoi(digits);
    const int page = wanted < 1 ? 1 : wanted > pages ? pages : wanted;
    goTo(page, false);
    setText("jumpMsg", (page == wanted ? "Went to page " : "Clamped to page ") + std::to_string(page));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Pagination",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    render();

    // 点页码：事件委托，目标往上找最近的 .pg（Prev / Next / 数字都是），读 data-page。
    byId("pager")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* button = target ? target->closest(".pg") : nullptr;
        if (!button || !button->hasAttribute("data-page") || button->hasAttribute("disabled")) return;
        goTo(std::stoi(std::string(button->getAttribute("data-page"))), true);
    });

    for (int size : kSizes) {
        byId(("size" + std::to_string(size)).c_str())->addEventListener("click", [size](kui::Event&) {
            if (size == g.size) return;
            const int firstIndex = (g.page - 1) * g.size;   // 页首那一条的下标（从 0 起）
            g.size = size;
            g.page = firstIndex / size + 1;                 // 换了每页条数，页首那条仍在页内
            render();
        });
    }

    byId("goBtn")->addEventListener("click", [](kui::Event&) { jump(); });
    byId("jump")->addEventListener("keydown", [](kui::Event& e) {
        if (static_cast<kui::KeyboardEvent&>(e).key() == "Enter") jump();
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
