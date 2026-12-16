// 旋转立方体：宿主每一帧把「绕某根轴转了多少度」换成四元数，经 setEntityTransform 写给扩展里的立方体（createBox）。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机（3.2, 2.4, 4.4）看原点、夜空、一盏方向光、地面（createPlane）、立方体（createBox，蓝 / 橙 / 绿三种颜色）。
//   旋转     33 ms 一帧：运行时角度 += 速度 x 经过的时间（单位 度/秒，超过 360 回绕并数一圈）；暂停后 Angle 滑块可以手动拨角度、
//            Step 15° 一步 15°；Axis 选 Y / X / Z / 对角线（1, 1, 1）；Reset 回到 0°。
//   读数     Angle / Full turns 是宿主的角度；Quaternion 是向扩展读回的世界变换（getEntityTransform）——宿主写进去的是
//            (轴 x sin(角/2), cos(角/2))，读回的是扩展 / Filament 实际存的值（w 规范化为非负），两者对得上才说明写入生效；
//            Frames 来自 getSceneStats（扩展已渲染的帧数，一直涨）。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <chrono>
#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/02_rotating_cube";
constexpr double kPi = 3.14159265358979323846;

struct Colour { const char* id; double r, g, b; };
constexpr Colour kColours[] = {{"blue", 0.18, 0.55, 0.95}, {"orange", 0.95, 0.5, 0.15}, {"green", 0.2, 0.75, 0.35}};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t cube = 0;
    double angle = 0.0;     // 度，[0, 360)
    long turns = 0;
    bool running = true;
    std::chrono::steady_clock::time_point last;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

void axisVector(double out[3]) {
    const std::string axis = kui::examples::controlValue(byId("axis"));
    out[0] = axis == "x" || axis == "d" ? 1.0 : 0.0;
    out[1] = axis == "y" || axis == "d" ? 1.0 : 0.0;
    out[2] = axis == "z" || axis == "d" ? 1.0 : 0.0;
}

// 把当前角度 / 轴 / 大小写给扩展，再把扩展读回的状态写到页面上。
void apply() {
    double axis[3];
    axisVector(axis);
    double q[4];
    axisAngle(axis[0], axis[1], axis[2], g.angle * kPi / 180.0, q);
    const double size = sliderValue("size") / 100.0;
    setTransform(g.view, g.cube, 0.0, 0.0, 0.0, q, size, size, size);

    const auto xf = g.view.call("getEntityTransform", {integer(g.cube)}, 10);
    if (xf.size() >= 10) {
        setText(*g.doc, "quat", format("%.2f %.2f %.2f %.2f", numberAt(xf, 3), numberAt(xf, 4), numberAt(xf, 5), numberAt(xf, 6)));
    }
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    setText(*g.doc, "angle", format("%.0f°", g.angle));
    setText(*g.doc, "turns", std::to_string(g.turns));
    setText(*g.doc, "angleVal", format("%.0f°", g.angle));
    setText(*g.doc, "sizeVal", format("%.2f", size));
    kui::examples::setControlValue(byId("angleRange"), std::to_string(static_cast<int>(g.angle + 0.5)));
}

void applyColour() {
    const std::string chosen = kui::examples::controlValue(byId("color"));
    for (const auto& c : kColours) {
        if (chosen == c.id) g.view.call("setMaterialProperties", {integer(g.cube), num(c.r), num(c.g), num(c.b), num(0.0), num(0.45)});
    }
}

void setRunning(bool running) {
    g.running = running;
    g.last = std::chrono::steady_clock::now();
    setText(*g.doc, "toggle", running ? "Pause" : "Play");
    setText(*g.doc, "state", running ? "Rotating" : "Paused");
    byId("state")->setClassName(running ? "kx-tag kx-tag-success" : "kx-tag kx-tag-warning");
    auto setDisabled = [](const char* id, bool disabled) {
        if (disabled) byId(id)->setAttribute("disabled", ""); else byId(id)->removeAttribute("disabled");
    };
    setDisabled("step", running);
    setDisabled("angleRange", running);
}

void advance(double degrees) {
    g.angle += degrees;
    while (g.angle >= 360.0) { g.angle -= 360.0; ++g.turns; }
    while (g.angle < 0.0) { g.angle += 360.0; }
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Rotating Cube",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    doc->initExtensions(kui_examples_internal::findExtensionsDir("kui_ext_3d"));
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.view.doc = doc;
    g.view.element = byId("view3d");
    auto* manager = doc->extensionManager();
    if (!manager || !manager->isExtensionLoaded("kui-3d-view") || !g.view.element) {
        byId("state")->setClassName("kx-tag kx-tag-danger");
        setText(*doc, "state", "Not loaded");
        return kui::Platform::run();
    }

    // 搭场景：相机、天空、灯、地面、立方体。
    g.view.call("setCameraProjection", {num(50.0), num(0.1), num(300.0)});
    g.view.call("setCameraLookAt", {num(3.2), num(2.4), num(4.4), num(0.0), num(0.0), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(60000.0), num(-0.8), num(-1.0), num(-0.5)});
    const std::int64_t ground = g.view.id("createPlane", {num(0.08), num(0.1), num(0.16)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, ground, 0.0, -1.3, 0.0, identity, 8.0, 8.0, 8.0);
    g.cube = g.view.id("createBox", {num(0.18), num(0.55), num(0.95)});
    applyColour();
    g.last = std::chrono::steady_clock::now();
    apply();

    byId("toggle")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) { advance(15.0); apply(); });
    byId("reset")->addEventListener("click", [](kui::Event&) {
        g.angle = 0.0;
        g.turns = 0;
        apply();
    });
    byId("angleRange")->addEventListener("input", [](kui::Event&) {
        g.angle = sliderValue("angleRange");
        apply();
    });
    byId("speed")->addEventListener("input", [](kui::Event&) {
        setText(*g.doc, "speedVal", format("%.0f°/s", sliderValue("speed")));
    });
    byId("axis")->addEventListener("change", [](kui::Event&) { apply(); });
    byId("size")->addEventListener("input", [](kui::Event&) { apply(); });
    byId("color")->addEventListener("change", [](kui::Event&) { applyColour(); });

    kui::Platform::setInterval([]() {
        const auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - g.last).count();
        g.last = now;
        if (dt > 0.1) dt = 0.1;
        if (g.running) advance(sliderValue("speed") * dt);
        apply();
    }, 33);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText(*g.doc, "themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
