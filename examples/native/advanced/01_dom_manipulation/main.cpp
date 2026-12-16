// DOM 编辑：#container 里是一排编号卡片，宿主用 createElement + appendChild 追加（Append）、insertBefore 插到最前（Prepend）、
// cloneNode(true) 克隆最后一张（Clone last，克隆出来的带 clone 类）、对已经在树里的节点再 appendChild 把它移到末尾
// （Move first to end）、removeChild 删掉选中的卡片、innerHTML = "" 清空；点卡片选中它（事件委托：只在 #container 上挂一个
// click 监听，用 closest(".card") 找到被点的卡片）。右边的读回区每次操作后都从 DOM 里重新读：子元素个数
// （childElementCount）、首尾卡片（firstElementChild / lastElementChild）、选中项、按 nextElementSibling 走一遍得到的顺序。
// 编号不回退：清空之后再 Append 仍从上一个编号往后数；克隆体沿用原卡片的编号（data-n），只多一个 clone 类。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/01_dom_manipulation";
constexpr std::size_t kLogLines = 6;

struct State {
    kui::Document* doc = nullptr;
    int nextId = 1;                // 下一张新卡片的编号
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

kui::Element* container() { return g.doc->getElementById("container"); }

// 卡片的显示名："Item #<编号>"，编号取自 data-n。
std::string labelOf(kui::Element* card) { return "Item #" + std::string(card->getAttribute("data-n")); }

// 新卡片：class=card，data-n 是编号，data-hue（编号 % 5）决定左边色条的颜色。
kui::RefPtr<kui::Element> makeCard(int n) {
    auto card = g.doc->createElement("div");
    card->setClassName("card");
    card->setAttribute("data-n", std::to_string(n));
    card->setAttribute("data-hue", std::to_string(n % 5));
    card->setTextContent("Item #" + std::to_string(n));
    return card;
}

// 右边的读回区：全部从 DOM 里重新读，不靠宿主自己记的数字。
void refresh() {
    auto* box = container();
    setText("counter", "Elements: " + std::to_string(box->childElementCount()));
    auto* first = box->firstElementChild();
    auto* last = box->lastElementChild();
    setText("first", first ? labelOf(first) : std::string("none"));
    setText("last", last ? labelOf(last) : std::string("none"));
    auto* selected = box->querySelector(".sel");
    setText("selected", selected ? labelOf(selected) : std::string("none"));
    std::string order;
    for (auto* child = first; child; child = child->nextElementSibling()) {
        order += (order.empty() ? "" : " > ") + std::string(child->getAttribute("data-n"));
    }
    setText("order", order.empty() ? std::string("(empty)") : order);
}

void select(kui::Element* card) {
    auto* box = container();
    if (auto* previous = box->querySelector(".sel")) {
        if (previous == card) return;
        previous->removeClass("sel");
    }
    card->addClass("sel");
    refresh();
    pushLog("select " + labelOf(card));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — DOM Manipulation",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");
    g.nextId = static_cast<int>(container()->childElementCount()) + 1;
    refresh();

    // 点卡片：只在容器上挂一个监听（事件委托），目标往上找最近的 .card。
    container()->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* card = target ? target->closest(".card") : nullptr;
        if (card) select(card);
    });

    doc->getElementById("addBtn")->addEventListener("click", [](kui::Event&) {
        auto card = makeCard(g.nextId++);
        container()->appendChild(card);
        refresh();
        pushLog("appendChild " + labelOf(card.get()));
    });

    doc->getElementById("prependBtn")->addEventListener("click", [](kui::Event&) {
        auto card = makeCard(g.nextId++);
        container()->insertBefore(card, container()->firstElementChild());
        refresh();
        pushLog("insertBefore " + labelOf(card.get()) + " (first)");
    });

    doc->getElementById("cloneBtn")->addEventListener("click", [](kui::Event&) {
        auto* last = container()->lastElementChild();
        if (!last) {
            pushLog("cloneNode: nothing to clone");
            return;
        }
        auto copy = last->cloneNode(true);                       // 原生返回 RefPtr<Node>，Wrapper 返回 RefPtr<Element>
        auto* element = static_cast<kui::Element*>(copy.get());
        element->removeClass("sel");                              // 选中状态不跟着复制
        element->addClass("clone");
        container()->appendChild(copy);
        refresh();
        pushLog("cloneNode " + labelOf(element));
    });

    // 对一个已经在树里的节点再 appendChild，就是把它移到末尾（不是复制）。
    doc->getElementById("rotateBtn")->addEventListener("click", [](kui::Event&) {
        auto* first = container()->firstElementChild();
        if (!first || first == container()->lastElementChild()) {
            pushLog("appendChild: need two cards to move one");
            return;
        }
        const std::string label = labelOf(first);
        container()->appendChild(kui::RefPtr<kui::Element>(first));
        refresh();
        pushLog("appendChild moved " + label + " to the end");
    });

    doc->getElementById("removeBtn")->addEventListener("click", [](kui::Event&) {
        auto* selected = container()->querySelector(".sel");
        if (!selected) {
            pushLog("removeChild: select a card first");
            return;
        }
        const std::string label = labelOf(selected);
        container()->removeChild(selected);
        refresh();
        pushLog("removeChild " + label);
    });

    doc->getElementById("clearBtn")->addEventListener("click", [](kui::Event&) {
        container()->setInnerHTML("");
        refresh();
        pushLog("innerHTML = \"\"");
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
