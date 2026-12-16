// 字体栈试验场：#fs 是样例文字，下拉把 font-family 写成它的内联样式（缺字回退、通用族兜底各有一项），滑块改字号、复选框切粗体；
// #ref1 ～ #ref6 是同一句话、同样的字号字重、各自只写一个固定字体的参照（看不见，只用来量宽度）。宿主读引擎排出的宽度：样例的宽度，
// 以及六个参照的宽度——宽度相同的参照就是样例实际用到的字体（栈里前面的字体没装，就落到后面的）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/02_font_stacks";

struct State {
    kui::Document* doc = nullptr;
    std::string stack = "'Segoe UI', sans-serif";
    int size = 20;
    bool bold = false;
};

State g;

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id.c_str()); }

void setText(const std::string& id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string px(double width) { return std::to_string(std::lround(width)) + " px"; }

// 读引擎排好版之后的真实宽度：样例的宽度，以及六个参照各自的宽度；宽度相同的参照就是样例用到的字体。
void refresh() {
    static const char* const kNames[6] = {"Segoe UI", "Times New Roman", "Consolas", "serif", "sans-serif", "monospace"};
    const double sample = byId("fs")->boundingClientRect().width;
    setText("rWidth", px(sample));
    std::string like;
    for (int i = 0; i < 6; ++i) {
        const double width = byId("ref" + std::to_string(i + 1))->boundingClientRect().width;
        setText("w" + std::to_string(i + 1), px(width));
        if (std::fabs(width - sample) < 0.05) {
            if (!like.empty()) like += ", ";
            like += kNames[i];
        }
    }
    setText("rLike", like.empty() ? "none of the six" : like);
}

// 把状态写成样例与参照的内联样式，再读回来。
void update() {
    const std::string size = std::to_string(g.size) + "px";
    const char* weight = g.bold ? "700" : "400";
    auto* fs = byId("fs");
    fs->style()->setProperty("font-family", g.stack);
    fs->style()->setProperty("font-size", size);
    fs->style()->setProperty("font-weight", weight);
    for (int i = 1; i <= 6; ++i) {
        auto* ref = byId("ref" + std::to_string(i));
        ref->style()->setProperty("font-size", size);
        ref->style()->setProperty("font-weight", weight);
    }
    setText("stackText", "font-family: " + g.stack);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Font Stacks",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("stack")->addEventListener("change", [](kui::Event&) {
        g.stack = kui::examples::controlValue(byId("stack"));
        update();
    });
    byId("size")->addEventListener("input", [](kui::Event&) {
        g.size = std::atoi(kui::examples::controlValue(byId("size")).c_str());
        setText("sizeValue", std::to_string(g.size) + "px");
        update();
    });
    byId("bold")->addEventListener("change", [](kui::Event&) {
        g.bold = kui::examples::controlChecked(byId("bold"));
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
