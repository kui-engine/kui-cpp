// 盒模型：页面里的 #target 有四层——content、padding、border、margin，宿主用右边的控件改它的 margin / border-width / padding / box-sizing / border-style（内联样式），
// 每改一次就把引擎排好版之后的真实盒子读回来：margin 盒 = #mlayer 的 getBoundingClientRect（它正好包住 #target 的外边距），border 盒 = #target 的 getBoundingClientRect，
// padding 盒 / content 盒 = border 盒各减去计算样式里的 border-left-width / padding-left 的两倍。表里的尺寸都是读出来的，不是公式推出来的；
// 同一个 width: 160px 在 content-box 里量的是 content 盒（border 盒 = 160 + 2 × (padding + border)），在 border-box 里量的是 border 盒（content 盒被挤小）。
// 每次改动记一行日志（最新在上，留 3 行）。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/01_box_model";
constexpr std::size_t kLogLines = 3;

struct State {
    kui::Document* doc = nullptr;
    int seq = 1;                  // 日志行的序号（#1 start）
    std::vector<std::string> log;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 日志最新的在最上面，只留最近 kLogLines 行。
void pushLog(const std::string& reason) {
    g.log.insert(g.log.begin(), "#" + std::to_string(++g.seq) + " " + reason);
    if (g.log.size() > kLogLines) g.log.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g.log.size(); ++i) joined += (i ? "\n" : "") + g.log[i];
    setText("log", joined);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string sizeText(int w, int h) { return std::to_string(w) + " \xC3\x97 " + std::to_string(h); }

// 计算样式里的像素值（"8px" → 8）。
int pixels(const std::string& value) { return std::atoi(value.c_str()); }

void setStyle(const char* property, const std::string& value) {
    if (auto* target = byId("target")) target->style()->setProperty(property, value);
}

// 把引擎排好版之后的真实盒子读回来写进表里，#content 里写它自己的大小。
void measure() {
    auto* target = byId("target");
    auto* layer = byId("mlayer");
    if (!target || !layer) return;
    const kui::Rect margin = layer->boundingClientRect();
    const kui::Rect border = target->boundingClientRect();
    const int borderWidth = pixels(std::string(target->computedStylePropertyValue("border-left-width")));
    const int padding = pixels(std::string(target->computedStylePropertyValue("padding-left")));
    const int mW = rounded(margin.width), mH = rounded(margin.height);
    const int bW = rounded(border.width), bH = rounded(border.height);
    const int pW = bW - 2 * borderWidth, pH = bH - 2 * borderWidth;
    const int cW = pW - 2 * padding, cH = pH - 2 * padding;
    setText("mBox", sizeText(mW, mH));
    setText("bBox", sizeText(bW, bH));
    setText("pBox", sizeText(pW, pH));
    setText("cBox", sizeText(cW, cH));
    setText("content", sizeText(cW, cH));
}

// width: 160px 量的是哪一层，跟着 box-sizing 变。
void showSizing(const std::string& sizing) {
    const bool contentBox = sizing == "content-box";
    setText("bHow", contentBox ? "width + padding + border" : "width: 160px is this box");
    setText("cHow", contentBox ? "width: 160px is this box" : "border box - padding - border");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Box Model",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");
    measure();

    // 三个滑块：margin / border-width / padding，单位 px，每次改动都重新量。
    const struct { const char* id; const char* valueId; const char* property; } sliders[] = {
        {"margin", "marginValue", "margin"},
        {"border", "borderValue", "border-width"},
        {"padding", "paddingValue", "padding"},
    };
    for (const auto& slider : sliders) {
        doc->getElementById(slider.id)->addEventListener("input", [slider](kui::Event&) {
            const std::string px = kui::examples::controlValue(byId(slider.id)) + "px";
            setStyle(slider.property, px);
            setText(slider.valueId, px);
            measure();
            pushLog(std::string(slider.property) + ": " + px);
        });
    }

    doc->getElementById("sizing")->addEventListener("change", [](kui::Event&) {
        const std::string sizing = kui::examples::controlValue(byId("sizing"));
        setStyle("box-sizing", sizing);
        showSizing(sizing);
        measure();
        pushLog("box-sizing: " + sizing);
    });

    doc->getElementById("style")->addEventListener("change", [](kui::Event&) {
        const std::string style = kui::examples::controlValue(byId("style"));
        setStyle("border-style", style);
        measure();
        pushLog("border-style: " + style);
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 与页面里的 --bm-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
        pushLog(std::string("theme: ") + (dark ? "light" : "dark"));
    });

    return kui::Platform::run();
}
