// 滚动：页面里有两个能滚动的容器——#list（overflow-y: auto，50 个条目，标题行 position: sticky）与 #wide（overflow: auto，640px 宽的内容，横向加纵向都能滚）。
// 两个容器都带 tabindex（键盘能聚焦）。宿主在两个容器上听 scroll 事件、数各收到几个，读 scrollTop / scrollLeft 与最大滚动位置写进读数；
// 底下的按钮用代码滚动：回到顶部、把 Item 25 滚到标题行下面、到底、再滚 100px、宽容器横向到头 / 回来。滚轮、拖滚动条、键盘滚动也会更新读数。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/15_scroll";

struct State {
    kui::Document* doc = nullptr;
    int listEvents = 0;
    int wideEvents = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// 读两个容器的滚动位置与最大滚动位置（scrollHeight - clientHeight / scrollWidth - clientWidth）。
void refresh() {
    auto* list = byId("list");
    auto* wide = byId("wide");
    setText("vList", std::to_string(rounded(list->scrollTop())) + " / " + std::to_string(rounded(list->scrollHeight() - list->clientHeight())));
    setText("vWide", std::to_string(rounded(wide->scrollLeft())) + " / " + std::to_string(rounded(wide->scrollWidth() - wide->clientWidth())) + " · " +
                         std::to_string(rounded(wide->scrollTop())) + " / " + std::to_string(rounded(wide->scrollHeight() - wide->clientHeight())));
    setText("vEvents", "list " + std::to_string(g.listEvents) + " · wide " + std::to_string(g.wideEvents));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Scroll",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    refresh();

    byId("list")->addEventListener("scroll", [](kui::Event&) {
        ++g.listEvents;
        refresh();
    });
    byId("wide")->addEventListener("scroll", [](kui::Event&) {
        ++g.wideEvents;
        refresh();
    });

    // 代码滚动：写完位置立刻读回（滚动事件之后还会再读一次）。
    byId("toTop")->addEventListener("click", [](kui::Event&) {
        byId("list")->setScrollTop(0.0f);
        refresh();
    });
    byId("toItem")->addEventListener("click", [](kui::Event&) {
        // Item 25 在内容里的位置 = 它的视口位置 - 容器的视口位置 + 当前滚动位置；再减去标题行的高度，它就停在标题行下面。
        auto* list = byId("list");
        const float target = byId("i25")->boundingClientRect().y - list->boundingClientRect().y + list->scrollTop() - byId("listHead")->boundingClientRect().height;
        list->setScrollTop(target);
        refresh();
    });
    byId("toBottom")->addEventListener("click", [](kui::Event&) {
        auto* list = byId("list");
        list->setScrollTop(list->scrollHeight());
        refresh();
    });
    byId("plus")->addEventListener("click", [](kui::Event&) {
        auto* list = byId("list");
        list->setScrollTop(list->scrollTop() + 100.0f);
        refresh();
    });
    byId("toLeft")->addEventListener("click", [](kui::Event&) {
        auto* wide = byId("wide");
        wide->scrollTo(0.0f, wide->scrollTop());
        refresh();
    });
    byId("toRight")->addEventListener("click", [](kui::Event&) {
        auto* wide = byId("wide");
        wide->scrollTo(wide->scrollWidth(), wide->scrollTop());
        refresh();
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
