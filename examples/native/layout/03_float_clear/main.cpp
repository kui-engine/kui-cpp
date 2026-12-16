// 浮动与清除：#fbox 是容器，里面是一个可调的浮动盒 #fl（蓝色：左 / 右 / 不浮动，边长可调）、一个固定在右边的浮动盒 #fr 和一段文字 #fp；#after 是容器后面的块。
// 下拉写 #fl 的 float 与 #after 的 clear，滑块写 #fl 的边长，复选框把容器的 display 在 block 与 flow-root 之间切（flow-root 让容器包住浮动）；
// 宿主把引擎排好版之后的真实结果读回来（位置都相对容器）：容器高度、蓝色浮动盒的位置、段落的上沿（蓝盒不浮动时它在正常流里把段落推下去）、后面那个块的上沿。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/03_float_clear";

struct State {
    kui::Document* doc = nullptr;
    std::string side = "left";
    int size = 80;
    bool contain = false;
    std::string clear = "none";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string px(int value) { return std::to_string(value) + " px"; }

// 读引擎排好版之后的真实结果。
void refresh() {
    const kui::Rect box = byId("fbox")->boundingClientRect();
    const kui::Rect blue = byId("fl")->boundingClientRect();
    const kui::Rect text = byId("fp")->boundingClientRect();
    const kui::Rect after = byId("after")->boundingClientRect();
    setText("rHeight", px(rounded(box.height)));
    setText("rBlue", std::to_string(rounded(blue.x) - rounded(box.x)) + " · " + std::to_string(rounded(blue.y) - rounded(box.y)));
    setText("rText", px(rounded(text.y) - rounded(box.y)));
    setText("rAfter", px(rounded(after.y) - rounded(box.y)));
}

// 把状态写成各个盒子的内联样式，再读回来。
void update() {
    auto* blue = byId("fl");
    blue->style()->setProperty("float", g.side);
    blue->style()->setProperty("width", std::to_string(g.size) + "px");
    blue->style()->setProperty("height", std::to_string(g.size) + "px");
    byId("fbox")->style()->setProperty("display", g.contain ? "flow-root" : "block");
    byId("after")->style()->setProperty("clear", g.clear);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Float & Clear",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("side")->addEventListener("change", [](kui::Event&) {
        g.side = kui::examples::controlValue(byId("side"));
        update();
    });
    byId("size")->addEventListener("input", [](kui::Event&) {
        g.size = std::atoi(kui::examples::controlValue(byId("size")).c_str());
        setText("sizeValue", std::to_string(g.size) + "px");
        update();
    });
    byId("contain")->addEventListener("change", [](kui::Event&) {
        g.contain = kui::examples::controlChecked(byId("contain"));
        update();
    });
    byId("clear")->addEventListener("change", [](kui::Event&) {
        g.clear = kui::examples::controlValue(byId("clear"));
        update();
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
