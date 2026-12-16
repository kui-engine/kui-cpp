// 阴影：页面里的 #box 是舞台里的卡片，右边的控件（偏移 x / y、模糊、扩展、透明度、颜色、inset）把阴影写成它的 box-shadow 内联样式，
// 下面一行字 #word 的三个滑块（偏移 x / y、模糊）写成 text-shadow（颜色与卡片阴影同色同透明度；三个值都是 0 时写 none）；「Written CSS」是刚写进去的两行声明。
// 阴影画出来是什么样由引擎自己的阴影绘制决定，用例拿同一页在 Chrome 里的像素对照。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/12_shadows";

struct Rgb {
    const char* name;
    int r, g, b;
};

const Rgb kColors[] = {{"black", 0, 0, 0}, {"blue", 59, 130, 246}, {"pink", 236, 72, 153}};

struct State {
    kui::Document* doc = nullptr;
    int bx = 0;
    int by = 10;
    int blur = 10;
    int spread = 0;
    int alpha = 25;
    std::string color = "black";
    bool inset = false;
    int tx = 0;
    int ty = 0;
    int tblur = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int sliderValue(const char* id) { return std::atoi(kui::examples::controlValue(byId(id)).c_str()); }

// 透明度滑块（0、25、50、75、100）对应的 CSS 数字。
std::string alphaText(int percent) {
    switch (percent) {
    case 0: return "0";
    case 25: return "0.25";
    case 50: return "0.5";
    case 75: return "0.75";
    default: return "1";
    }
}

std::string rgba() {
    const Rgb* chosen = &kColors[0];
    for (const auto& color : kColors) {
        if (g.color == color.name) chosen = &color;
    }
    return "rgba(" + std::to_string(chosen->r) + ", " + std::to_string(chosen->g) + ", " + std::to_string(chosen->b) + ", " + alphaText(g.alpha) + ")";
}

// 把状态写成 #box 的 box-shadow 与 #word 的 text-shadow，并刷新 Written CSS。
void update() {
    const std::string color = rgba();
    const std::string box = std::string(g.inset ? "inset " : "") + std::to_string(g.bx) + "px " + std::to_string(g.by) + "px " + std::to_string(g.blur) + "px " +
                            std::to_string(g.spread) + "px " + color;
    const bool noText = g.tx == 0 && g.ty == 0 && g.tblur == 0;
    const std::string text = noText ? "none" : std::to_string(g.tx) + "px " + std::to_string(g.ty) + "px " + std::to_string(g.tblur) + "px " + color;
    byId("box")->style()->setProperty("box-shadow", box);
    byId("word")->style()->setProperty("text-shadow", text);
    setText("css", "box-shadow: " + box + "\ntext-shadow: " + text);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Shadows",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    // 七个滑块 / 下拉 / 复选框：值写进状态、旁边的标签跟着变、再 update()。
    const struct { const char* id; const char* label; int State::*field; } sliders[] = {
        {"bx", "bxValue", &State::bx}, {"by", "byValue", &State::by}, {"blur", "blurValue", &State::blur}, {"spread", "spreadValue", &State::spread},
        {"tx", "txValue", &State::tx}, {"ty", "tyValue", &State::ty}, {"tblur", "tblurValue", &State::tblur},
    };
    for (const auto& slider : sliders) {
        byId(slider.id)->addEventListener("input", [slider](kui::Event&) {
            g.*(slider.field) = sliderValue(slider.id);
            setText(slider.label, std::to_string(g.*(slider.field)) + "px");
            update();
        });
    }
    byId("alpha")->addEventListener("input", [](kui::Event&) {
        g.alpha = sliderValue("alpha");
        setText("alphaValue", alphaText(g.alpha));
        update();
    });
    byId("color")->addEventListener("change", [](kui::Event&) {
        g.color = kui::examples::controlValue(byId("color"));
        update();
    });
    byId("inset")->addEventListener("change", [](kui::Event&) {
        g.inset = kui::examples::controlChecked(byId("inset"));
        update();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 与页面里的 --sh-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
