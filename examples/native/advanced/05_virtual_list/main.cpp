// 虚拟列表：#listContainer 里一万行数据（宿主自己持有的 id 数组），VirtualList 只在视口附近渲染几十个 DOM 行（行高 36px、overscan 5，
// 每行 <span class=idx>#序号</span><span class=name>Item id</span>，带 data-i 与聚焦时的 focus 类）。Top / Row 5000 / Bottom 与
// Go（文本框里的行号）用 scrollToTop / scrollToIndex / scrollToBottom 跳转；Insert 100 at top / Remove 100 from top 用 insertItems /
// removeItems 改数据集（宿主同步改 id 数组，聚焦行会跟着自己的数据移动）；容器 tabindex=0 且开了 enableKeyboard：点一行（click 事件委托 +
// setFocusedIndex）或 Tab 进去后，方向键 / PageUp / PageDown / Home / End 移动焦点行（onFocusChange 里 refresh 让旧 / 新焦点行换样式），
// Enter / 空格触发 onActivate。右边的读回区从 VirtualList 和真实 DOM 里读：总行数（totalItems）、渲染区间（visibleStart / visibleEnd）、
// 容器里真实的 .row 个数（证明 DOM 里只有几十行）、焦点行与最近一次激活的行；另有 250 ms 定时器刷新，滚轮滚动时读回区跟着变。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/component/virtual_list.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/05_virtual_list";
constexpr std::size_t kLogLines = 5;
constexpr kui::u32 kBatch = 100;       // Insert / Remove 一次处理的行数
constexpr std::size_t kMaxRows = 20000;

struct State {
    kui::Document* doc = nullptr;
    kui::VirtualList list;
    std::vector<kui::u32> ids;     // 每一行的 id（行 i 显示 "Item ids[i]"）；Insert 的新行用 nextId 往后编
    kui::u32 nextId = 10001;
    int seq = 1;                   // 日志行的序号（#1 start）
    std::vector<std::string> log;
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 日志最新的在最上面，只留最近 kLogLines 行。
void pushLog(const std::string& reason) {
    g.log.insert(g.log.begin(), "#" + std::to_string(++g.seq) + " " + reason);
    if (g.log.size() > kLogLines) g.log.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g.log.size(); ++i) joined += (i ? "\n" : "") + g.log[i];
    setText("log", joined);
}

kui::Element* container() { return g.doc->getElementById("listContainer"); }

// querySelectorAll 的返回值在原生 API 里是 RefPtr<NodeList>、在 Wrapper 里是 vector<RefPtr<Element>>：这里只数个数。
std::size_t countRows() {
    auto list = container()->querySelectorAll(".row");
#ifdef KUI_CPP_WRAPPER
    return list.size();
#else
    return list->length();
#endif
}

std::string rowLabel(kui::i32 index) {
    return "row #" + std::to_string(index + 1);
}

// 读回区：全部从 VirtualList 与真实 DOM 里读。
void render() {
    setText("total", std::to_string(g.list.totalItems()));
    setText("range", "[" + std::to_string(g.list.visibleStart()) + ", " + std::to_string(g.list.visibleEnd()) + ")");
    setText("domRows", std::to_string(countRows()));
    const kui::i32 focus = g.list.focusedIndex();
    setText("focused", focus < 0 ? std::string("none") : rowLabel(focus) + " (Item " + std::to_string(g.ids[focus]) + ")");
}

kui::RefPtr<kui::Element> renderRow(kui::Document* doc, kui::u32 index) {
    auto row = doc->createElement("div");
    row->setClassName(static_cast<kui::i32>(index) == g.list.focusedIndex() ? "row focus" : "row");
    row->setAttribute("data-i", std::to_string(index));
    row->style()->setProperty("height", "36px");
    row->setInnerHTML("<span class=\"idx\">#" + std::to_string(index + 1) + "</span><span class=\"name\">Item " +
                      std::to_string(g.ids[index]) + "</span>");
    return row;
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Virtual List",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");
    for (kui::u32 i = 1; i <= 10000; ++i) g.ids.push_back(i);

    kui::VirtualListConfig config;
    config.totalItems = 10000;
    config.itemHeight = 36.0f;
    config.overscan = 5;
    config.enableKeyboard = true;
    config.renderItem = renderRow;
    config.onFocusChange = [](kui::i32, kui::i32 now) {
        g.list.refresh();                       // 旧 / 新焦点行换样式（行的 focus 类在渲染时决定）
        if (now >= 0) pushLog("focus " + rowLabel(now));
        render();
    };
    config.onActivate = [](kui::u32 index) {
        setText("activated", rowLabel(static_cast<kui::i32>(index)) + " (Item " + std::to_string(g.ids[index]) + ")");
        pushLog("activate " + rowLabel(static_cast<kui::i32>(index)));
    };
    g.list.setup(container(), config);
    render();

    // 点一行：事件委托，从点到的元素往上找 .row，用它的 data-i 设焦点行。
    container()->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* row = target ? target->closest(".row") : nullptr;
        if (row) g.list.setFocusedIndex(std::atoi(std::string(row->getAttribute("data-i")).c_str()));
    });

    doc->getElementById("topBtn")->addEventListener("click", [](kui::Event&) {
        g.list.scrollToTop();
        pushLog("scrollToTop");
        render();
    });
    doc->getElementById("middleBtn")->addEventListener("click", [](kui::Event&) {
        g.list.scrollToIndex(4999);
        pushLog("scrollToIndex 4999");
        render();
    });
    doc->getElementById("bottomBtn")->addEventListener("click", [](kui::Event&) {
        g.list.scrollToBottom();
        pushLog("scrollToBottom");
        render();
    });

    // Go：文本框里写 1 ～ 总行数的行号；不是数字或越界就提示（越界的夹到范围内）。
    doc->getElementById("goBtn")->addEventListener("click", [](kui::Event&) {
        const std::string text = kui::examples::controlValue(g.doc->getElementById("jump"));
        char* end = nullptr;
        const long number = std::strtol(text.c_str(), &end, 10);
        if (text.empty() || *end != '\0') {
            pushLog("jump: bad row number");
            return;
        }
        const long total = static_cast<long>(g.list.totalItems());
        const long row = number < 1 ? 1 : number > total ? total : number;
        g.list.scrollToIndex(static_cast<kui::u32>(row - 1));
        pushLog("scrollToIndex " + std::to_string(row - 1));
        render();
    });

    doc->getElementById("insertBtn")->addEventListener("click", [](kui::Event&) {
        if (g.ids.size() + kBatch > kMaxRows) {
            pushLog("insert: demo limit " + std::to_string(kMaxRows));
            return;
        }
        std::vector<kui::u32> fresh;
        for (kui::u32 i = 0; i < kBatch; ++i) fresh.push_back(g.nextId++);
        g.ids.insert(g.ids.begin(), fresh.begin(), fresh.end());
        g.list.insertItems(0, kBatch);
        pushLog("insertItems(0, 100)");
        render();
    });
    doc->getElementById("removeBtn")->addEventListener("click", [](kui::Event&) {
        if (g.ids.size() < kBatch) {
            pushLog("remove: fewer than 100 rows");
            return;
        }
        g.ids.erase(g.ids.begin(), g.ids.begin() + kBatch);
        g.list.removeItems(0, kBatch);
        pushLog("removeItems(0, 100)");
        render();
    });

    // 滚轮 / 拖动滚动条时读回区也要跟着变。
    kui::Platform::setInterval([]() { render(); }, 250);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
