// clip-path 试验场：#shape 是被演示的盒子（168 × 168，带 8px 琥珀色边框与 8px 内边距，底色是一条蓝到紫的渐变）。下拉选一个形状（圆、椭圆、内缩矩形、多边形、SVG 路径），
// 第二个下拉选参照盒（border-box / padding-box / content-box：决定百分比与圆心是相对哪一层盒子算的，也决定琥珀色边框是否留在形状里），复选框显示元素原来的布局盒（虚线框）。
// 宿主把「形状 + 参照盒」写成 #shape 的内联 clip-path，再读盒子的布局尺寸（clip-path 只裁画面，不改布局）；形状实际画成什么样由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/effects/04_clip_path";

struct State {
    kui::Document* doc = nullptr;
    std::string kind = "circle(50%)";
    std::string ref = "border-box";
    bool ghost = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 读引擎排好版之后的真实结果：盒子的布局尺寸（形状不改它）。
void refresh() {
    const kui::Rect box = byId("shape")->boundingClientRect();
    setText("rBox", std::to_string(std::lround(box.width)) + " \xC3\x97 " + std::to_string(std::lround(box.height)) + " px");
}

// 把状态写成 #shape 的内联 clip-path，再读回来。
void update() {
    const std::string text = g.kind + " " + g.ref;
    byId("shape")->style()->setProperty("clip-path", text);
    byId("ghost")->setAttribute("class", g.ghost ? "ghost show" : "ghost");
    setText("rWrote", "clip-path: " + text);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Clip Path",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("kind")->addEventListener("change", [](kui::Event&) {
        g.kind = kui::examples::controlValue(byId("kind"));
        update();
    });
    byId("ref")->addEventListener("change", [](kui::Event&) {
        g.ref = kui::examples::controlValue(byId("ref"));
        update();
    });
    byId("ghostOn")->addEventListener("change", [](kui::Event&) {
        g.ghost = kui::examples::controlChecked(byId("ghostOn"));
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
