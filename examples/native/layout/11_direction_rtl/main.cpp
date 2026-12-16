// direction：#rt 是样例容器，下拉改它的 direction（ltr / rtl），所有演示都继承它：#fx 弹性行里的三个项 A / B / C、#gd 三列等宽的网格、#ib 一行里的三个行内块、
// #tx 一段 text-align 取默认值（start）的文字（下拉选西文 / 阿拉伯文 / 希伯来文 / 混排，选项的值就是那一句文字，#txs 是文字的行内框）、#mi 带 margin-inline-start: 40px 的块。
// 宿主把 direction 写成 #rt 的内联样式，再读引擎排好版之后的真实位置：每个演示里各项（或文字、块）离容器左边的距离。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/11_direction_rtl";

struct State {
    kui::Document* doc = nullptr;
    std::string dir = "ltr";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string num(int value) { return std::to_string(value); }

// 三个项离容器左边的距离："<a> · <b> · <c> px"，· 是 U+00B7。
std::string offsets(const char* container, const char* a, const char* b, const char* c) {
    const kui::Rect box = byId(container)->boundingClientRect();
    const kui::Rect ra = byId(a)->boundingClientRect();
    const kui::Rect rb = byId(b)->boundingClientRect();
    const kui::Rect rc = byId(c)->boundingClientRect();
    return num(rounded(ra.x - box.x)) + " \xC2\xB7 " + num(rounded(rb.x - box.x)) + " \xC2\xB7 " + num(rounded(rc.x - box.x)) + " px";
}

// 读引擎排好版之后的真实位置。
void refresh() {
    setText("rFlex", offsets("fx", "fa", "fb", "fc"));
    setText("rGrid", offsets("gd", "g1", "g2", "g3"));
    setText("rInline", offsets("ib", "i1", "i2", "i3"));

    // 文字从哪一边起排：看文字的行内框离段落左 / 右边哪个近。
    const kui::Rect line = byId("tx")->boundingClientRect();
    const kui::Rect text = byId("txs")->boundingClientRect();
    const float leftGap = text.x - line.x;
    const float rightGap = (line.x + line.width) - (text.x + text.width);
    setText("rText", leftGap < rightGap ? "left" : "right");

    // 逻辑外边距落在哪一边：块左 / 右两边的空隙。
    const kui::Rect wrap = byId("miw")->boundingClientRect();
    const kui::Rect block = byId("mi")->boundingClientRect();
    setText("rMargin", num(rounded(block.x - wrap.x)) + " / " + num(rounded((wrap.x + wrap.width) - (block.x + block.width))) + " px");
}

// 把状态写成容器的内联样式，再读回来。
void update() {
    byId("rt")->style()->setProperty("direction", g.dir);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — RTL Direction",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("dir")->addEventListener("change", [](kui::Event&) {
        g.dir = kui::examples::controlValue(byId("dir"));
        update();
    });
    byId("text")->addEventListener("change", [](kui::Event&) {
        setText("txs", kui::examples::controlValue(byId("text")));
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
