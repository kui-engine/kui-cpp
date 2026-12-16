// 相机环绕：相机绕一个点转圈，宿主每帧把「方位角、半径、高度」换成眼睛位置，经 setCameraLookAt 写给扩展，视野经 setCameraProjection。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     夜空、一盏方向光、地面（createPlane）、红球 (1.4, 0.05, 0)、蓝盒 (-1.4, -0.075, 0)、绿圆柱 (0, -0.1, -2.2)。
//   环绕     眼睛 = 中心 + (半径 x sin 方位角, 高度, 半径 x cos 方位角)；中心由 Orbit around 选：原点 / 红球 / 蓝盒（相机始终看向中心）。
//            33 ms 一帧：运行时方位角 += 速度 x 经过的时间（超过 360 回绕）；暂停后 Azimuth 滑块可以手动拨、Step 15° 一步；Reset 方位角回 0。
//   读数     Eye / Target / Lens / Distance 全是向扩展读回的相机状态（getCameraInfo：眼睛 xyz、目标 xyz、up、fov、near、far），
//            Distance 由读回的眼睛与目标算出；Azimuth 是宿主的角度；Frames 来自 getSceneStats。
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

constexpr const char* kEntryId = "native/3d_engine/05_camera_orbit";
constexpr double kPi = 3.14159265358979323846;

struct Center { const char* id; double x, y, z; };
constexpr Center kCenters[] = {{"origin", 0.0, 0.0, 0.0}, {"sphere", 1.4, 0.05, 0.0}, {"box", -1.4, -0.075, 0.0}};

struct State {
    kui::Document* doc = nullptr;
    View view;
    double azimuth = 0.0;   // 度，[0, 360)
    bool running = true;
    std::chrono::steady_clock::time_point last;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 两位小数、没有 "-0.00"：先四舍五入到两位，-0 并成 +0。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

const Center& currentCenter() {
    const std::string chosen = kui::examples::controlValue(byId("center"));
    for (const auto& c : kCenters) {
        if (chosen == c.id) return c;
    }
    return kCenters[0];
}

// 按当前控件算出眼睛，写给扩展的相机，再把扩展读回的相机状态写到页面上。
void apply() {
    const Center& center = currentCenter();
    const double radius = sliderValue("radius"), height = sliderValue("height"), az = g.azimuth * kPi / 180.0;
    g.view.call("setCameraProjection", {num(sliderValue("fov")), num(0.1), num(300.0)});
    g.view.call("setCameraLookAt", {num(center.x + radius * std::sin(az)), num(center.y + height), num(center.z + radius * std::cos(az)),
                                    num(center.x), num(center.y), num(center.z)});

    const auto cam = g.view.call("getCameraInfo", {}, 12);
    if (cam.size() >= 12) {
        setText(*g.doc, "eye", format("%.2f, %.2f, %.2f", clean2(numberAt(cam, 0)), clean2(numberAt(cam, 1)), clean2(numberAt(cam, 2))));
        setText(*g.doc, "target", format("%.2f, %.2f, %.2f", clean2(numberAt(cam, 3)), clean2(numberAt(cam, 4)), clean2(numberAt(cam, 5))));
        setText(*g.doc, "lens", format("fov %.0f° · near %.1f · far %.0f", numberAt(cam, 9), numberAt(cam, 10), numberAt(cam, 11)));
        const double dx = numberAt(cam, 0) - numberAt(cam, 3), dy = numberAt(cam, 1) - numberAt(cam, 4), dz = numberAt(cam, 2) - numberAt(cam, 5);
        setText(*g.doc, "distance", format("%.2f", std::sqrt(dx * dx + dy * dy + dz * dz)));
    }
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    setText(*g.doc, "azimuth", format("%.0f°", g.azimuth));
    setText(*g.doc, "azimuthVal", format("%.0f°", g.azimuth));
    setText(*g.doc, "radiusVal", format("%.1f", radius));
    setText(*g.doc, "heightVal", format("%.1f", height));
    setText(*g.doc, "fovVal", format("%.0f°", sliderValue("fov")));
    kui::examples::setControlValue(byId("azimuthRange"), std::to_string(static_cast<int>(std::lround(g.azimuth)) % 360));
}

void setRunning(bool running) {
    g.running = running;
    g.last = std::chrono::steady_clock::now();
    setText(*g.doc, "toggle", running ? "Pause" : "Play");
    setText(*g.doc, "state", running ? "Orbiting" : "Paused");
    byId("state")->setClassName(running ? "kx-tag kx-tag-success" : "kx-tag kx-tag-warning");
    auto setDisabled = [](const char* id, bool disabled) {
        if (disabled) byId(id)->setAttribute("disabled", ""); else byId(id)->removeAttribute("disabled");
    };
    setDisabled("step", running);
    setDisabled("azimuthRange", running);
}

void advance(double degrees) {
    g.azimuth = std::fmod(g.azimuth + degrees, 360.0);
    if (g.azimuth < 0.0) g.azimuth += 360.0;
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Camera Orbit",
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

    // 搭场景：天空、灯、地面、三个物体；相机由 apply() 每帧写。
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.8), num(-1.0), num(-0.5)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.18), num(0.22), num(0.3)});
    setTransform(g.view, ground, 0.0, -0.7, 0.0, identity, 8.0, 8.0, 8.0);
    const std::int64_t sphere = g.view.id("createSphere", {num(0.9), num(0.35), num(0.18)});
    setTransform(g.view, sphere, 1.4, 0.05, 0.0, identity, 1.5, 1.5, 1.5);
    const std::int64_t box = g.view.id("createBox", {num(0.2), num(0.55), num(0.95)});
    setTransform(g.view, box, -1.4, -0.075, 0.0, identity, 1.25, 1.25, 1.25);
    const std::int64_t cylinder = g.view.id("createCylinder", {num(0.2), num(0.75), num(0.35)});
    setTransform(g.view, cylinder, 0.0, -0.1, -2.2, identity, 1.0, 1.2, 1.0);
    g.last = std::chrono::steady_clock::now();
    apply();

    byId("toggle")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) { advance(15.0); apply(); });
    byId("reset")->addEventListener("click", [](kui::Event&) {
        g.azimuth = 0.0;
        apply();
    });
    byId("azimuthRange")->addEventListener("input", [](kui::Event&) {
        g.azimuth = sliderValue("azimuthRange");
        apply();
    });
    byId("speed")->addEventListener("input", [](kui::Event&) {
        setText(*g.doc, "speedVal", format("%.0f°/s", sliderValue("speed")));
    });
    byId("center")->addEventListener("change", [](kui::Event&) { apply(); });
    for (const char* id : {"radius", "height", "fov"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { apply(); });
    }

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
