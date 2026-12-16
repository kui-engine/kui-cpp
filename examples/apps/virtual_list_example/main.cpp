// Virtual List Example：两个虚拟化组件撑大数据量。
// 左边 VirtualList：十万行（每行 32px、视口外各多渲染 5 行），只有视口附近的几十行在 DOM 里，滚动时回收复用；
// 按钮在开头 / 中间 / 结尾各插入 1000 行、在中间删掉 1000 行（行号整体顺延，行文字就是行号），Index 框 + Go 跳到任意行，
// 「Jump to 50,000」与 Top 是固定跳转。右上「VirtualList state」是宿主读回的组件状态与真实 DOM：总行数、渲染区间、
// DOM 里的行数（数 .vrow）、回收池、总高度、滚动位置、首次建表耗时与最近一次增删（耗时只作参考，随机器变）。
// 右下 ListView：五万项单选（图标字母 + 两行文字，每 50 项一个禁用项点不动），选中项写在列表下面；Clear 清掉选中。
// ListView 组件自己不处理键盘，宿主在列表上接 keydown：↑ / ↓ 跳过禁用项移动选中并保证可见，Enter「打开」选中项。
// 两个组件的行色都跟主题：VirtualList 的行只加类（样式在 page.html），ListView 把 var(--kx-…) 传进组件配置。
// 与 native/advanced/05_virtual_list 的分工：那边是一万行的焦点 / 键盘 / 激活模型，这里是规模、批量增删的耗时与 ListView。
#include <kui/kui.h>
#include <kui/component/list_view.h>
#include <kui/component/virtual_list.h>

#include <chrono>
#include <cstdio>
#include <functional>
#include <string>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/virtual_list_example";
constexpr kui::u32 kRows = 100000;
constexpr kui::u32 kBatch = 1000;
constexpr kui::u32 kItems = 50000;
constexpr float kRowHeight = 32.0f;
constexpr float kItemHeight = 36.0f;
const char* const kKinds[] = {"Document", "Folder", "Tool", "Package", "Web", "Power"};

kui::Document* g_doc = nullptr;
kui::VirtualList g_vlist;
kui::ListView g_lview;
double g_setupMs = 0.0;
int g_changes = 0;
std::string g_lastChange = "none";
int g_selected = -1;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

double nowMs() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

std::string fixed2(double value) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.2f", value);
    return buf;
}

// querySelectorAll 的返回值在原生 API 里是 RefPtr<NodeList>、在 Wrapper 里是 vector<RefPtr<Element>>：这里只数个数。
std::size_t countRows() {
    auto list = byId("vlist")->querySelectorAll(".vrow");
#ifdef KUI_CPP_WRAPPER
    return list.size();
#else
    return list->length();
#endif
}

int roundPx(float value) { return static_cast<int>(value + 0.5f); }

void refreshStats() {
    setText("stats", "Total items   " + std::to_string(g_vlist.totalItems()) + "\n" +
                     "Rendered      [" + std::to_string(g_vlist.visibleStart()) + ", " + std::to_string(g_vlist.visibleEnd()) + ")\n" +
                     "DOM rows      " + std::to_string(countRows()) + "\n" +
                     "Recycle pool  " + std::to_string(g_vlist.recyclePoolSize()) + "\n" +
                     "Total height  " + std::to_string(roundPx(g_vlist.totalHeight())) + " px\n" +
                     "Scroll top    " + std::to_string(roundPx(byId("vlist")->scrollTop())) + " px\n" +
                     "Setup         " + fixed2(g_setupMs) + " ms\n" +
                     "Last change   " + g_lastChange);
}

std::string rowText(kui::u32 index) {
    std::string text = "Item #" + std::to_string(index);
    if (index % 1000 == 0) text += "  ** milestone **";
    if (index % 10000 == 0) text += "  >>> MAJOR <<<";
    return text;
}

kui::RefPtr<kui::Element> renderRow(kui::Document* doc, kui::u32 index) {
    auto row = doc->createElement("div");
    std::string cls = index % 2 == 0 ? "vrow even" : "vrow odd";
    if (index % 10000 == 0) cls += " major";
    else if (index % 1000 == 0) cls += " milestone";
    row->setClassName(cls);
    row->setAttribute("data-i", std::to_string(index));
    row->style()->setProperty("height", "32px");
    auto idx = doc->createElement("span");
    idx->setClassName("idx");
    idx->setTextContent(std::to_string(index));
    auto txt = doc->createElement("span");
    txt->setClassName("txt");
    txt->setTextContent(rowText(index));
    auto par = doc->createElement("span");
    par->setClassName("par");
    par->setTextContent(index % 2 == 0 ? "even" : "odd");
    row->appendChild(idx);
    row->appendChild(txt);
    row->appendChild(par);
    return row;
}

// 一次增删：计时、记下「第几次 · 增删了什么」，再刷新读数。
void change(bool insert, kui::u32 at) {
    const double t0 = nowMs();
    if (insert) g_vlist.insertItems(at, kBatch);
    else g_vlist.removeItems(at, kBatch);
    const double ms = nowMs() - t0;
    ++g_changes;
    g_lastChange = "#" + std::to_string(g_changes) + (insert ? " +" : " -") + std::to_string(kBatch) + " at " +
                   std::to_string(at) + " (" + fixed2(ms) + " ms)";
    setText("vmsg", std::string(insert ? "Inserted " : "Removed ") + std::to_string(kBatch) + " rows at " + std::to_string(at));
    refreshStats();
}

// Index 框：只收 0..总行数-1 的整数（前后空格忽略），否则 -1。
long long parseIndex(const std::string& text) {
    const auto a = text.find_first_not_of(' ');
    if (a == std::string::npos) return -1;
    const auto b = text.find_last_not_of(' ');
    long long value = 0;
    for (std::size_t i = a; i <= b; ++i) {
        const char c = text[i];
        if (c < '0' || c > '9') return -1;
        value = value * 10 + (c - '0');
        if (value > 100000000LL) return -1;
    }
    return value < static_cast<long long>(g_vlist.totalItems()) ? value : -1;
}

// 跳到第 index 行（滚到顶对齐）。最后一屏里的行滚不到顶，改用 scrollToBottom：绕开 VirtualList::scrollToIndex 按没收紧的目标位置
// 算渲染区间、容器却停在最大滚动量，结果视口顶上那一行没渲染（空一行，见工作日志）。
void jumpTo(kui::u32 index) {
    const float maxTop = g_vlist.totalHeight() - byId("vlist")->clientHeight();
    if (static_cast<float>(index) * kRowHeight > maxTop) g_vlist.scrollToBottom();
    else g_vlist.scrollToIndex(index);
    setText("vmsg", "Scrolled to row " + std::to_string(index));
    refreshStats();
}

// ---- ListView ----

kui::ListViewItem provideItem(kui::u32 index) {
    kui::ListViewItem item;
    const char* kind = kKinds[index % 6];
    item.icon = std::string(1, kind[0]);
    item.text = "List item " + std::to_string(index);
    item.disabled = index % 50 == 49;
    item.subtitle = std::string(kind) + (item.disabled ? " · disabled" : "");
    return item;
}

bool itemDisabled(int index) { return index % 50 == 49; }

void showSelected() {
    setText("lvRead", g_selected < 0 ? std::string("Selected: none")
                                     : "Selected: #" + std::to_string(g_selected) + " · List item " + std::to_string(g_selected));
}

// 让第 index 项完整可见：在视口上面就滚到顶对齐，在下面就让它贴着底边。
void revealItem(int index) {
    auto* box = byId("lview");
    const float top = box->scrollTop();
    const float height = box->clientHeight();
    const float itemTop = static_cast<float>(index) * kItemHeight;
    if (itemTop < top) g_lview.scrollToIndex(static_cast<kui::u32>(index));
    else if (itemTop + kItemHeight > top + height) box->scrollTo(0.0f, itemTop + kItemHeight - height);
}

void on(const char* id, const char* event, std::function<void()> fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event&) { fn(); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Virtual List Example",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();
    g_doc = doc;

    kui::VirtualListConfig vconfig;
    vconfig.totalItems = kRows;
    vconfig.itemHeight = kRowHeight;
    vconfig.overscan = 5;
    vconfig.renderItem = renderRow;
    const double t0 = nowMs();
    g_vlist.setup(byId("vlist"), vconfig);
    g_setupMs = nowMs() - t0;

    // ListView 的行色是组件配置里的颜色串；传共享样式的变量，切主题时不用重建组件。
    kui::ListViewConfig lconfig;
    lconfig.itemCount = kItems;
    lconfig.itemHeight = kItemHeight;
    lconfig.overscan = 5;
    lconfig.selectionMode = kui::ListViewConfig::Single;
    lconfig.itemBg = "transparent";
    lconfig.itemHoverBg = "var(--kx-accent-soft)";
    lconfig.itemSelectedBg = "var(--kx-accent)";
    lconfig.itemTextColor = "var(--kx-text)";
    lconfig.itemSubColor = "var(--kx-muted)";
    lconfig.itemProvider = provideItem;
    lconfig.onSelect = [](kui::u32 index) {
        g_selected = static_cast<int>(index);
        showSelected();
    };
    g_lview.setup(byId("lview"), lconfig);
    refreshStats();

    on("vlist", "scroll", [] { refreshStats(); });
    on("insStart", "click", [] { change(true, 0); });
    on("insMid", "click", [] { change(true, g_vlist.totalItems() / 2); });
    on("insEnd", "click", [] { change(true, g_vlist.totalItems()); });
    on("remMid", "click", [] {
        if (g_vlist.totalItems() < kBatch) return;
        change(false, g_vlist.totalItems() / 2);
    });
    on("goBtn", "click", [] {
        const long long index = parseIndex(kui::examples::controlValue(byId("indexInput")));
        if (index < 0) {
            setText("vmsg", "Enter an index from 0 to " + std::to_string(g_vlist.totalItems() - 1));
            return;
        }
        jumpTo(static_cast<kui::u32>(index));
    });
    on("jumpBtn", "click", [] { jumpTo(50000); });
    on("topBtn", "click", [] { jumpTo(0); });

    on("clearBtn", "click", [] {
        g_lview.clearSelection();
        g_selected = -1;
        showSelected();
    });
    // ListView 组件不处理键盘：宿主在列表容器上接 ↑ / ↓（跳过禁用项）与 Enter。
    byId("lview")->addEventListener("keydown", [](kui::Event& e) {
        const std::string key = static_cast<kui::KeyboardEvent&>(e).key();
        if (key == "Enter") {
            if (g_selected >= 0) setText("lvRead", "Opened: List item " + std::to_string(g_selected));
            e.preventDefault();
            return;
        }
        const int step = key == "ArrowDown" ? 1 : key == "ArrowUp" ? -1 : 0;
        if (step == 0) return;
        e.preventDefault();
        int next = g_selected < 0 ? (step > 0 ? 0 : static_cast<int>(kItems) - 1) : g_selected + step;
        while (next >= 0 && next < static_cast<int>(kItems) && itemDisabled(next)) next += step;
        if (next < 0 || next >= static_cast<int>(kItems)) return;
        g_selected = next;
        g_lview.select(static_cast<kui::u32>(next));
        revealItem(next);
        showSelected();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值（ListView 的行色也是变量）。
    on("themeBtn", "click", [] {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
