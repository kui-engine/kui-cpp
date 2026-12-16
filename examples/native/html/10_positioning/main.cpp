// 定位：页面里有一个能滚动的容器 #sc（高 240px），里面一块 position: relative 的 #track，被摆放的方块 #subject 在 #track 里，
// 它后面紧跟着一个正常流里的 #marker。右边的下拉与滑块把 position（static / relative / absolute / fixed / sticky）、top、left 写成 #subject 的内联样式，
// 再把 #sc 滚到指定位置；宿主把引擎排好版之后的真实位置读回来：方块相对滚动容器、相对窗口的位置，#marker 在容器里的位置
// （方块脱离了流，#marker 就会往上顶），以及滚动位置与最大滚动位置。容器自己滚动（滚轮 / 拖滚动条）时也会重新读。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/10_positioning";

struct State {
    kui::Document* doc = nullptr;
    std::string position = "static";
    int top = 20;
    int left = 20;
    int scrollTo = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string pair(int x, int y) { return "x " + std::to_string(x) + "  y " + std::to_string(y); }

// 读引擎排好版之后的位置。
void refresh() {
    const kui::Rect box = byId("sc")->boundingClientRect();
    const kui::Rect subject = byId("subject")->boundingClientRect();
    const kui::Rect marker = byId("marker")->boundingClientRect();
    setText("inBox", pair(rounded(subject.x - box.x), rounded(subject.y - box.y)));
    setText("inWin", pair(rounded(subject.x), rounded(subject.y)));
    setText("markerY", std::to_string(rounded(marker.y - box.y)));
    auto* scroller = byId("sc");
    const int maxScroll = rounded(scroller->scrollHeight() - scroller->clientHeight());
    setText("scroll", std::to_string(rounded(scroller->scrollTop())) + " / " + std::to_string(maxScroll));
}

// 把状态写成方块的内联样式，滚动容器滚到位置，再读回来。
void update() {
    auto* subject = byId("subject");
    subject->style()->setProperty("position", g.position);
    subject->style()->setProperty("top", std::to_string(g.top) + "px");
    subject->style()->setProperty("left", std::to_string(g.left) + "px");
    setText("css", "position: " + g.position + (g.position == "static" ? "" : "; top: " + std::to_string(g.top) + "px; left: " + std::to_string(g.left) + "px"));
    byId("sc")->setScrollTop(static_cast<float>(g.scrollTo));
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Positioning",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("position")->addEventListener("change", [](kui::Event&) {
        g.position = kui::examples::controlValue(byId("position"));
        update();
    });
    byId("top")->addEventListener("input", [](kui::Event&) {
        g.top = std::atoi(kui::examples::controlValue(byId("top")).c_str());
        setText("topValue", std::to_string(g.top) + "px");
        update();
    });
    byId("left")->addEventListener("input", [](kui::Event&) {
        g.left = std::atoi(kui::examples::controlValue(byId("left")).c_str());
        setText("leftValue", std::to_string(g.left) + "px");
        update();
    });
    byId("scrollTo")->addEventListener("input", [](kui::Event&) {
        g.scrollTo = std::atoi(kui::examples::controlValue(byId("scrollTo")).c_str());
        setText("scrollValue", std::to_string(g.scrollTo) + "px");
        update();
    });
    // 用户自己滚动（滚轮 / 拖滚动条）：读数跟着变。
    byId("sc")->addEventListener("scroll", [](kui::Event&) { refresh(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 与页面里的 --po-ink 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
