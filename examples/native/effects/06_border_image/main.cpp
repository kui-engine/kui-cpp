// border-image 试验场：#bi 是被演示的盒子，边框用页面旁边随示例分发的 frame.png（90 × 90 的九宫格，图片地址写在页面样式表里）画。下拉选四条边的铺法
// （stretch / repeat / space / round），两个滑块给切法（border-image-slice，10～40px）与边框粗细（border-width，10～40px），复选框加上 fill（把图片中间那块也画出来）。
// 宿主把它们写成 #bi 的内联样式，读引擎给出的 border-image-slice / border-top-width / border-image-repeat 计算值，再读内容区 #ct 的布局尺寸
// （边框越粗，内容区被挤得越小）；图片实际贴成什么样由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/effects/06_border_image";

struct State {
    kui::Document* doc = nullptr;
    std::string repeat = "stretch";
    int slice = 30;
    int width = 30;
    bool fill = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 读引擎排好版之后的真实结果：border-image 三个属性与边框粗细的计算值、内容区的布局尺寸。
void refresh() {
    auto* bi = byId("bi");
    setText("rSlice", bi->computedStylePropertyValue("border-image-slice"));
    setText("rWidth", bi->computedStylePropertyValue("border-top-width"));
    setText("rRepeat", bi->computedStylePropertyValue("border-image-repeat"));
    const kui::Rect content = byId("ct")->boundingClientRect();
    setText("rContent", std::to_string(std::lround(content.width)) + " \xC3\x97 " + std::to_string(std::lround(content.height)) + " px");
}

// 把状态写成 #bi 的内联样式，再读回来。
void update() {
    auto* bi = byId("bi");
    bi->style()->setProperty("border-width", std::to_string(g.width) + "px");
    // 先删再写：KUI 里 `border-image-slice: 30` 压不掉前面写过的 `30 fill`（fill 标记留在样式里，已登记），删掉旧声明再写才会清掉。
    bi->style()->removeProperty("border-image-slice");
    bi->style()->setProperty("border-image-slice", std::to_string(g.slice) + (g.fill ? " fill" : ""));
    bi->style()->setProperty("border-image-repeat", g.repeat);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Border Image",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("repeat")->addEventListener("change", [](kui::Event&) {
        g.repeat = kui::examples::controlValue(byId("repeat"));
        update();
    });
    byId("slice")->addEventListener("input", [](kui::Event&) {
        g.slice = std::atoi(kui::examples::controlValue(byId("slice")).c_str());
        setText("sliceValue", std::to_string(g.slice));
        update();
    });
    byId("width")->addEventListener("input", [](kui::Event&) {
        g.width = std::atoi(kui::examples::controlValue(byId("width")).c_str());
        setText("widthValue", std::to_string(g.width));
        update();
    });
    byId("fill")->addEventListener("change", [](kui::Event&) {
        g.fill = kui::examples::controlChecked(byId("fill"));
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
