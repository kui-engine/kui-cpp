// 排版：页面里的 #sample 是一段可以改样式的文字，右边的控件改它的 font-size（12～32）、line-height（1～2.5 倍）、letter-spacing（0～6px）、font-weight、text-align、
// text-decoration、text-transform（内联样式）；舞台固定高度并 overflow: hidden，字大了多出来的行被裁掉，所以读数不看画面、看引擎排好版的结果：
// 段落包围盒的宽 × 高（getBoundingClientRect）、计算出来的 font-size、一行有多高（同样字体设置的不可见单字母段落 #probe 的高度），以及据此数出来的行数（包围盒高 / 一行的高，取整）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/05_typography";

kui::Document* g_doc = nullptr;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 写给 #sample；影响一行高度与字宽的四个属性同时写给不可见的 #probe（单字母段落），读数用它量「一行有多高」。
void setSample(const char* property, const std::string& value) {
    if (auto* sample = byId("sample")) sample->style()->setProperty(property, value);
    const std::string name = property;
    if (name == "font-size" || name == "line-height" || name == "letter-spacing" || name == "font-weight") {
        if (auto* probe = byId("probe")) probe->style()->setProperty(property, value);
    }
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string sizeText(int w, int h) { return std::to_string(w) + " \xC3\x97 " + std::to_string(h); }

// 引擎排好版之后的读数：段落的包围盒、计算出来的 font-size / line-height、据此数出的行数。
void measure() {
    auto* sample = byId("sample");
    const kui::Rect box = sample->boundingClientRect();
    const float lineHeight = byId("probe")->boundingClientRect().height;   // 一行有多高：不可见的单字母段落的高度
    const std::string fontSize = std::string(sample->computedStylePropertyValue("font-size"));
    const int lines = lineHeight > 0 ? rounded(box.height / lineHeight) : 0;
    setText("boxSize", sizeText(rounded(box.width), rounded(box.height)));
    setText("fontSize", std::to_string(std::atoi(fontSize.c_str())) + " px");
    setText("lineHeight", std::to_string(rounded(lineHeight)) + " px");
    setText("lineCount", std::to_string(lines));
    setText("lines", "Lines: " + std::to_string(lines));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Typography",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    measure();

    // 三个滑块：值 + 单位写成 #sample 的内联样式，标签里同步显示。
    const struct { const char* id; const char* valueId; const char* property; const char* unit; } sliders[] = {
        {"size", "sizeValue", "font-size", "px"},
        {"lh", "lhValue", "line-height", ""},
        {"ls", "lsValue", "letter-spacing", "px"},
    };
    for (const auto& slider : sliders) {
        doc->getElementById(slider.id)->addEventListener("input", [slider](kui::Event&) {
            const std::string value = kui::examples::controlValue(byId(slider.id)) + slider.unit;
            setSample(slider.property, value);
            setText(slider.valueId, value);
            measure();
        });
    }

    // 四个下拉：值就是 CSS 关键字 / 数字，原样写进 #sample。
    const struct { const char* id; const char* property; } selects[] = {
        {"weight", "font-weight"}, {"align", "text-align"}, {"deco", "text-decoration"}, {"transform", "text-transform"},
    };
    for (const auto& select : selects) {
        doc->getElementById(select.id)->addEventListener("change", [select](kui::Event&) {
            setSample(select.property, kui::examples::controlValue(byId(select.id)));
            measure();
        });
    }

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
