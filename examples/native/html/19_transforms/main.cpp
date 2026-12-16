// 变换：#box 是舞台中央一个 80 × 80 的方块（左上角有一个小色块 #mark，转动之后一眼能看出朝向），虚线框 #ghost 是它没变换时的位置。右边的滑块与下拉把 translate / rotate / scale /
// skewX、3D 的 perspective + rotateY、transform-origin、变换函数的先后顺序拼成 #box 的 transform 与 transform-origin；宿主把引擎变换之后的真实结果读回来：#box 的包围盒
// （getBoundingClientRect 含变换，相对虚线框左上角）、角上小色块与中心圆点的中心位置，再把刚写进去的 transform 字符串原样显示。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/19_transforms";

struct State {
    kui::Document* doc = nullptr;
    int tx = 0;
    int ty = 0;
    int rot = 0;
    int scale = 100;   // 百分数：50 ～ 200，步长 25
    int skew = 0;
    int rotY = 0;
    std::string origin = "center";
    std::string order = "forward";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string px(int value) { return std::to_string(value) + "px"; }
std::string deg(int value) { return std::to_string(value) + "deg"; }

// 缩放比例的写法：50 → 0.5，75 → 0.75，100 → 1，125 → 1.25，150 → 1.5，175 → 1.75，200 → 2。
std::string scaleText(int percent) {
    switch (percent) {
        case 50: return "0.5";
        case 75: return "0.75";
        case 100: return "1";
        case 125: return "1.25";
        case 150: return "1.5";
        case 175: return "1.75";
        default: return "2";
    }
}

std::string transformText() {
    std::string text;
    if (g.rotY != 0) text += "perspective(240px) rotateY(" + deg(g.rotY) + ") ";
    const std::string translate = "translate(" + px(g.tx) + ", " + px(g.ty) + ")";
    const std::string rotate = "rotate(" + deg(g.rot) + ")";
    const std::string scale = "scale(" + scaleText(g.scale) + ")";
    const std::string skew = "skewX(" + deg(g.skew) + ")";
    if (g.order == "forward") text += translate + " " + rotate + " " + scale + " " + skew;
    else text += skew + " " + scale + " " + rotate + " " + translate;
    return text;
}

// 读引擎变换之后的真实结果（相对虚线框 #ghost 的左上角）。
void refresh() {
    // 引擎缺陷（已登记 T-BUG-GET-BOUNDING-CLIENT-RECT-IGNORES-THE-WHOLE-TRANSFORM-WHEN-IT-CONTAINS-PERSPECTIVE）：transform 里带 perspective 时，
    // 包围盒读回来是没变换的原样，所以 3D 变换（rotateY 不为 0）时三个读数写 n/a，画面与 Chrome 的对照靠用例里的像素点。
    if (g.rotY != 0) {
        setText("rBounds", "n/a (3D)");
        setText("rMark", "n/a (3D)");
        setText("rCore", "n/a (3D)");
        return;
    }
    const kui::Rect ghost = byId("ghost")->boundingClientRect();
    const kui::Rect box = byId("box")->boundingClientRect();
    const kui::Rect mark = byId("mark")->boundingClientRect();
    const kui::Rect core = byId("core")->boundingClientRect();
    setText("rBounds", std::to_string(rounded(box.x - ghost.x)) + ", " + std::to_string(rounded(box.y - ghost.y)) + " · " +
                           std::to_string(rounded(box.width)) + " × " + std::to_string(rounded(box.height)));
    setText("rMark", std::to_string(rounded(mark.x + mark.width / 2 - ghost.x)) + ", " + std::to_string(rounded(mark.y + mark.height / 2 - ghost.y)));
    setText("rCore", std::to_string(rounded(core.x + core.width / 2 - ghost.x)) + ", " + std::to_string(rounded(core.y + core.height / 2 - ghost.y)));
}

// 把状态拼成 #box 的 transform 与 transform-origin，再读回来。
void update() {
    auto* box = byId("box");
    const std::string transform = transformText();
    box->style()->setProperty("transform", transform);
    box->style()->setProperty("transform-origin", g.origin);
    setText("css", "transform: " + transform + "; transform-origin: " + g.origin);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Transforms",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("tx")->addEventListener("input", [](kui::Event&) {
        g.tx = std::atoi(kui::examples::controlValue(byId("tx")).c_str());
        setText("txValue", px(g.tx));
        update();
    });
    byId("ty")->addEventListener("input", [](kui::Event&) {
        g.ty = std::atoi(kui::examples::controlValue(byId("ty")).c_str());
        setText("tyValue", px(g.ty));
        update();
    });
    byId("rot")->addEventListener("input", [](kui::Event&) {
        g.rot = std::atoi(kui::examples::controlValue(byId("rot")).c_str());
        setText("rotValue", deg(g.rot));
        update();
    });
    byId("scale")->addEventListener("input", [](kui::Event&) {
        g.scale = std::atoi(kui::examples::controlValue(byId("scale")).c_str());
        setText("scaleValue", scaleText(g.scale));
        update();
    });
    byId("skew")->addEventListener("input", [](kui::Event&) {
        g.skew = std::atoi(kui::examples::controlValue(byId("skew")).c_str());
        setText("skewValue", deg(g.skew));
        update();
    });
    byId("rotY")->addEventListener("input", [](kui::Event&) {
        g.rotY = std::atoi(kui::examples::controlValue(byId("rotY")).c_str());
        setText("rotYValue", deg(g.rotY));
        update();
    });
    byId("origin")->addEventListener("change", [](kui::Event&) {
        g.origin = kui::examples::controlValue(byId("origin"));
        update();
    });
    byId("order")->addEventListener("change", [](kui::Event&) {
        g.order = kui::examples::controlValue(byId("order"));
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
