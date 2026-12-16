// 天空盒：程序化 cubemap 天空 + 太阳，金属球反射天空、哑光球被它照亮。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 1.2, 7) 看 (0, 1.4, 0)（略微仰视，上半是天空）、地面、左边全金属球（metallic 1、roughness 0.12，橙色）、右边哑光蓝球（metallic 0、roughness 0.72）、
//            一盏方向光（太阳光：方向取 -太阳方向，强度 = 太阳 Power x 3000 lux）。
//   天空     Preset 选一套天顶 / 地平线 / 地底三色加太阳的默认值（Day / Sunset / Night / Overcast 走 setSkyboxCubemap；Solid colour 走 setSkyboxColor；None 走 clearSkybox），
//            Elevation（0～60°）/ Azimuth（0～345°）/ Size（太阳角直径 0～20°）/ Power（太阳亮度 0～50）在 cubemap 天空上改太阳（每面 256 像素，太阳边缘才不糊），也驱动那盏方向光；选了预设之后四个滑块回到该预设的默认值。
//            太阳方向 = (cos 仰角 x sin 方位, sin 仰角, cos 仰角 x cos 方位)，方位 180° 正对相机朝向。
//            Ambient（25～200 %）走 setSkyboxIntensity：环境光、反射与 cubemap 背景一起变亮 / 变暗。每次改动后都重新调一次 setSkyboxIntensity（换天空不重置它，但要确保与滑块一致）。
//   读数     Sky / Ambient / Sun / Top / Horizon 全是向扩展读回的天空状态（getSkyboxInfo：种类、环境倍率、太阳角直径与亮度、单位化的太阳方向、三组颜色），Frames 来自 getSceneStats。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/07_skybox";
constexpr double kPi = 3.14159265358979323846;

struct Preset {
    const char* id;
    int mode;                 // 0 cubemap，1 纯色，2 没有天空
    double top[3], horizon[3], bottom[3];
    int elevation, azimuth, size, power;
};
constexpr Preset kPresets[] = {
    {"day", 0, {0.15, 0.35, 0.85}, {0.65, 0.75, 0.90}, {0.25, 0.22, 0.20}, 20, 165, 6, 20},
    {"sunset", 0, {0.10, 0.12, 0.30}, {0.95, 0.45, 0.15}, {0.10, 0.06, 0.05}, 5, 195, 12, 30},
    {"night", 0, {0.005, 0.01, 0.04}, {0.02, 0.03, 0.08}, {0.005, 0.005, 0.01}, 15, 150, 0, 0},
    {"overcast", 0, {0.45, 0.47, 0.50}, {0.60, 0.62, 0.65}, {0.30, 0.30, 0.30}, 40, 180, 0, 0},
    {"solid", 1, {0.22, 0.38, 0.55}, {0.22, 0.38, 0.55}, {0.22, 0.38, 0.55}, 20, 165, 6, 20},
    {"none", 2, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 20, 165, 6, 20},
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t light = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 两位小数、没有 "-0.00"：先四舍五入到两位，-0 并成 +0。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

const Preset& currentPreset() {
    const std::string chosen = kui::examples::controlValue(byId("preset"));
    for (const auto& p : kPresets) {
        if (chosen == p.id) return p;
    }
    return kPresets[0];
}

// 按当前预设与四个滑块把天空、环境倍率和太阳光写给扩展，再把读回的天空状态写到页面上。
void apply() {
    const Preset& p = currentPreset();
    const double el = sliderValue("elevation") * kPi / 180.0, az = sliderValue("azimuth") * kPi / 180.0;
    const double dx = std::cos(el) * std::sin(az), dy = std::sin(el), dz = std::cos(el) * std::cos(az);
    const double size = sliderValue("size"), power = sliderValue("power");
    if (p.mode == 0) {
        g.view.call("setSkyboxCubemap", {num(p.top[0]), num(p.top[1]), num(p.top[2]), num(p.horizon[0]), num(p.horizon[1]), num(p.horizon[2]),
                                         num(p.bottom[0]), num(p.bottom[1]), num(p.bottom[2]), num(dx), num(dy), num(dz), num(size), num(power), num(256.0)});
    } else if (p.mode == 1) {
        g.view.call("setSkyboxColor", {num(p.top[0]), num(p.top[1]), num(p.top[2])});
    } else {
        g.view.call("clearSkybox");
    }
    g.view.call("setSkyboxIntensity", {num(sliderValue("ambientRange") / 100.0)});
    g.view.call("setLightProperties", {integer(g.light), num(1.0), num(0.95), num(0.85), num(power * 3000.0), num(-dx), num(-dy), num(-dz)});

    const auto info = g.view.call("getSkyboxInfo", {}, 16);
    if (info.size() >= 16) {
        setText(*g.doc, "skyKind", stringAt(info, 0));
        setText(*g.doc, "ambient", format("%.2f", numberAt(info, 1)));
        setText(*g.doc, "sunInfo", format("%.2f, %.2f, %.2f · %.0f° · %.0f", clean2(numberAt(info, 4)), clean2(numberAt(info, 5)), clean2(numberAt(info, 6)),
                                          numberAt(info, 2), numberAt(info, 3)));
        setText(*g.doc, "topInfo", format("%.2f, %.2f, %.2f", clean2(numberAt(info, 7)), clean2(numberAt(info, 8)), clean2(numberAt(info, 9))));
        setText(*g.doc, "horizonInfo", format("%.2f, %.2f, %.2f", clean2(numberAt(info, 10)), clean2(numberAt(info, 11)), clean2(numberAt(info, 12))));
    }
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    setText(*g.doc, "ambientVal", format("%.2f", sliderValue("ambientRange") / 100.0));
    setText(*g.doc, "elevationVal", format("%.0f°", sliderValue("elevation")));
    setText(*g.doc, "azimuthVal", format("%.0f°", sliderValue("azimuth")));
    setText(*g.doc, "sizeVal", format("%.0f°", size));
    setText(*g.doc, "powerVal", format("%.0f", power));
}

// 选了预设：四个太阳滑块回到该预设的默认值，再应用。
void choosePreset() {
    const Preset& p = currentPreset();
    kui::examples::setControlValue(byId("elevation"), std::to_string(p.elevation));
    kui::examples::setControlValue(byId("azimuth"), std::to_string(p.azimuth));
    kui::examples::setControlValue(byId("size"), std::to_string(p.size));
    kui::examples::setControlValue(byId("power"), std::to_string(p.power));
    apply();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Skybox",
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
        byId("status")->setClassName("kx-tag kx-tag-danger");
        setText(*doc, "status", "Not loaded");
        return kui::Platform::run();
    }

    g.view.call("setCameraProjection", {num(50.0), num(0.1), num(300.0)});
    g.view.call("setCameraLookAt", {num(0.0), num(1.2), num(7.0), num(0.0), num(1.4), num(0.0)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.1), num(0.12), num(0.17)});
    setTransform(g.view, ground, 0.0, -0.7, 0.0, identity, 6.5, 6.5, 6.5);
    const std::int64_t mirror = g.view.id("createSphere", {num(0.95), num(0.45), num(0.18)});
    setTransform(g.view, mirror, -1.5, 0.0, 0.0, identity, 1.4, 1.4, 1.4);
    g.view.call("setMaterialProperties", {integer(mirror), num(0.95), num(0.45), num(0.18), num(1.0), num(0.12)});
    const std::int64_t matte = g.view.id("createSphere", {num(0.18), num(0.62), num(0.98)});
    setTransform(g.view, matte, 1.5, 0.0, 0.0, identity, 1.4, 1.4, 1.4);
    g.view.call("setMaterialProperties", {integer(matte), num(0.18), num(0.62), num(0.98), num(0.0), num(0.72)});
    g.light = g.view.id("createDirectionalLight", {num(1.0), num(0.95), num(0.85), num(60000.0), num(-0.5), num(-0.4), num(-0.7)});
    choosePreset();

    byId("preset")->addEventListener("change", [](kui::Event&) { choosePreset(); });
    for (const char* id : {"ambientRange", "elevation", "azimuth", "size", "power"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { apply(); });
    }
    kui::Platform::setInterval([]() {
        const auto stats = g.view.call("getSceneStats", {}, 8);
        setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    }, 250);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText(*g.doc, "themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
