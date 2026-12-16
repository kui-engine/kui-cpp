// 「看不见」的几种办法：#vC 是被切换的红色方块，#vA 在它前面、#vD 在它后面，三个并排；下拉让 #vC 变成 visibility: hidden / display: none / opacity: 0 / opacity: 0.5，
// 复选框让下面一行里 visibility: hidden 的外层 #pv 里那个自己写了 visibility: visible 的子块 #pk 单独显示出来。
// 宿主把这些写成内联样式，再读引擎排好版之后的真实结果：C 占多大、D 从哪里开始、C 中心点下面是哪个元素（命中测试）、点击 C 有没有触发 click。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/05_visibility";

struct State {
    kui::Document* doc = nullptr;
    std::string mode = "visible";
    bool parentHidden = false;
    int clicks = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// 读引擎排好版之后的真实结果。
void refresh() {
    const kui::Rect c = byId("vC")->boundingClientRect();
    const kui::Rect d = byId("vD")->boundingClientRect();
    const kui::Rect row = byId("row")->boundingClientRect();
    const bool hasBox = c.width > 0.0f || c.height > 0.0f;
    setText("rSize", std::to_string(rounded(c.width)) + " \xC3\x97 " + std::to_string(rounded(c.height)) + " px" + (hasBox ? "" : " (no box)"));
    setText("rD", std::to_string(rounded(d.x - row.x)) + " px");
    if (!hasBox) {
        setText("rHit", "none (no box)");
        return;
    }
    // C 中心点下面是哪个元素：visibility: hidden 的方块不接收命中，点透到下面的 #row；opacity: 0 的方块仍然接收。
    kui::Element* hit = g.doc->elementFromPoint(c.x + c.width / 2.0f, c.y + c.height / 2.0f);
    setText("rHit", hit ? hit->getAttribute("id") : std::string("none"));
}

// 把状态写成内联样式，再读回来。
void update() {
    auto* c = byId("vC");
    c->style()->setProperty("visibility", g.mode == "vis" ? "hidden" : "visible");
    c->style()->setProperty("display", g.mode == "none" ? "none" : "flex");
    c->style()->setProperty("opacity", g.mode == "op0" ? "0" : (g.mode == "op5" ? "0.5" : "1"));
    byId("pv")->style()->setProperty("visibility", g.parentHidden ? "hidden" : "visible");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Visibility",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("mode")->addEventListener("change", [](kui::Event&) {
        g.mode = kui::examples::controlValue(byId("mode"));
        update();
    });
    byId("ph")->addEventListener("change", [](kui::Event&) {
        g.parentHidden = kui::examples::controlChecked(byId("ph"));
        update();
    });
    byId("vC")->addEventListener("click", [](kui::Event&) {
        ++g.clicks;
        setText("rClicks", std::to_string(g.clicks));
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
