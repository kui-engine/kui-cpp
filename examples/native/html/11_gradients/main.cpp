// 渐变：页面里 #preview 是一块定高的底板，右边的控件把渐变的类型（linear / radial / conic / repeating-linear / repeating-radial / repeating-conic）、角度、
// 圆心位置（径向与圆锥）、调色板、中间色标的位置、「硬色标」写成它的 background-image（内联样式）；「Written CSS」是刚写进去的那一行，
// 三个色板是当前调色板的三个色标颜色。不适用的控件（径向没有角度、线性没有圆心）会被禁用。画出来的渐变就是引擎自己的渐变绘制结果。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/11_gradients";

struct Palette {
    const char* name;
    const char* a;
    const char* b;
    const char* c;
};

const Palette kPalettes[] = {
    {"sunset", "#f12711", "#f5af19", "#fff3b0"},
    {"ocean", "#00c6ff", "#0072ff", "#e0f7ff"},
    {"forest", "#11998e", "#38ef7d", "#f1ffd8"},
    {"violet", "#667eea", "#764ba2", "#fbc2eb"},
};

struct State {
    kui::Document* doc = nullptr;
    std::string type = "linear";
    std::string palette = "sunset";
    int angle = 135;
    std::string origin = "50% 50%";
    int mid = 50;
    bool hard = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

const Palette& currentPalette() {
    for (const auto& palette : kPalettes) {
        if (g.palette == palette.name) return palette;
    }
    return kPalettes[0];
}

// 色标位置：普通渐变用百分比；repeating 渐变一个周期是 40px（线性 / 径向）或 60deg（圆锥），位置按周期的百分比折算。
std::string stopAt(bool repeating, const std::string& kind, int percent) {
    if (!repeating) return std::to_string(percent) + "%";
    if (kind == "conic") return std::to_string(percent * 60 / 100) + "deg";
    return std::to_string(percent * 40 / 100) + "px";
}

std::string buildCss() {
    const Palette& palette = currentPalette();
    const bool repeating = g.type.rfind("repeating-", 0) == 0;
    const std::string kind = repeating ? g.type.substr(10) : g.type;
    const std::string a = palette.a, b = palette.b, c = palette.c;
    std::string stops;
    if (g.hard) {
        stops = a + " " + stopAt(repeating, kind, 0) + ", " + a + " " + stopAt(repeating, kind, g.mid) + ", " + b + " " + stopAt(repeating, kind, g.mid) + ", " + b + " " +
                stopAt(repeating, kind, 100);
    } else {
        stops = a + " " + stopAt(repeating, kind, 0) + ", " + b + " " + stopAt(repeating, kind, g.mid) + ", " + c + " " + stopAt(repeating, kind, 100);
    }
    std::string head;
    if (kind == "linear") head = std::to_string(g.angle) + "deg";
    else if (kind == "radial") head = "circle at " + g.origin;
    else head = "from " + std::to_string(g.angle) + "deg at " + g.origin;
    return g.type + "-gradient(" + head + ", " + stops + ")";
}

void setDisabled(const char* id, bool disabled) {
    auto* element = byId(id);
    if (!element) return;
    if (disabled) element->setAttribute("disabled", "");
    else element->removeAttribute("disabled");
}

// 把状态写成预览底板的 background-image，并刷新 Written CSS、色板与控件的可用状态。
void update() {
    const Palette& palette = currentPalette();
    const std::string css = buildCss();
    byId("preview")->style()->setProperty("background-image", css);
    setText("css", css);
    setText("kind", g.type);
    setText("hexA", palette.a);
    setText("hexB", palette.b);
    setText("hexC", palette.c);
    byId("chipA")->style()->setProperty("background-color", palette.a);
    byId("chipB")->style()->setProperty("background-color", palette.b);
    byId("chipC")->style()->setProperty("background-color", palette.c);
    setDisabled("angle", g.type == "radial" || g.type == "repeating-radial");
    setDisabled("origin", g.type == "linear" || g.type == "repeating-linear");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Gradients",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("type")->addEventListener("change", [](kui::Event&) {
        g.type = kui::examples::controlValue(byId("type"));
        update();
    });
    byId("palette")->addEventListener("change", [](kui::Event&) {
        g.palette = kui::examples::controlValue(byId("palette"));
        update();
    });
    byId("origin")->addEventListener("change", [](kui::Event&) {
        g.origin = kui::examples::controlValue(byId("origin"));
        update();
    });
    byId("angle")->addEventListener("input", [](kui::Event&) {
        g.angle = std::atoi(kui::examples::controlValue(byId("angle")).c_str());
        setText("angleValue", std::to_string(g.angle) + "\xC2\xB0");
        update();
    });
    byId("mid")->addEventListener("input", [](kui::Event&) {
        g.mid = std::atoi(kui::examples::controlValue(byId("mid")).c_str());
        setText("midValue", std::to_string(g.mid) + "%");
        update();
    });
    byId("hard")->addEventListener("change", [](kui::Event&) {
        g.hard = kui::examples::controlChecked(byId("hard"));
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
