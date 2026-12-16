// 灯光：一盏方向光（太阳）与两盏点光照三个材质不同的球（哑光红、金属蓝、粗糙绿）和一块地面。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (5.5, 2.8, 7.2) 看 (0, 0.5, 0)、夜空；地面（createPlane 缩放 9，y = -0.7）与三个球（createSphere 缩放 1.3，x = -2 / 0 / 2），
//            三个球的材质经 setMaterialProperties：哑光（金属度 0、粗糙度 0.85）、金属（0.95 / 滑块）、粗糙（0.15 / 0.55）。
//   灯       太阳 createDirectionalLight（强度 = 滑块 x 1000 lux，方向由 Azimuth 滑块决定：斜 45° 向下、水平方向绕 Y 轴转）、
//            点光 A（蓝）/ B（橙）createPointLight（强度 = 滑块 x 1000 流明）。改强度 / 方位走 setLightProperties 原地更新，
//            On 复选框取消勾选 = destroyEntity、重新勾上 = 再 create 一盏。
//   读数     每盏灯下面的一行是向扩展读回的 getLightInfo（种类、强度、方向 / 位置）；Matte / Metal / Rough 三行是 getMaterialProperties（颜色 · m 金属度 · r 粗糙度）；
//            Lights / Renderables / Frames 是 getSceneStats。每 250 ms 读一次，改了设置也立刻读一次。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/03_lighting";
constexpr double kPi = 3.14159265358979323846;

struct Light {
    std::int64_t id = 0;
    bool directional = false;
    double r = 1, g = 1, b = 1;
    double x = 0, y = 0, z = 0;   // 点光的位置
    double range = 10;
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t matte = 0, metal = 0, rough = 0;
    Light sun, a, b;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }
bool checked(const char* id) { return kui::examples::controlChecked(byId(id)); }

// 太阳的方向：向下 45°、水平方向由方位角决定（0° 从 +Z 方向照过来，朝 -Z；90° 从 +X 照过来朝 -X）。
void sunDirection(double out[3]) {
    const double az = sliderValue("sunAz") * kPi / 180.0;
    const double h = std::cos(kPi / 4.0), v = std::sin(kPi / 4.0);
    out[0] = -h * std::sin(az);
    out[1] = -v;
    out[2] = -h * std::cos(az);
}

// 创建（或销毁）一盏灯，强度 / 方向取自滑块。
void syncLight(Light& light, const char* onId, const char* intId) {
    if (!checked(onId)) {
        if (light.id) {
            g.view.call("destroyEntity", {integer(light.id)});
            light.id = 0;
        }
        return;
    }
    const double intensity = sliderValue(intId) * 1000.0;
    double dir[3] = {0, 0, 0};
    if (light.directional) sunDirection(dir);
    const double x = light.directional ? dir[0] : light.x, y = light.directional ? dir[1] : light.y, z = light.directional ? dir[2] : light.z;
    if (!light.id) {
        if (light.directional) {
            light.id = g.view.id("createDirectionalLight", {num(light.r), num(light.g), num(light.b), num(intensity), num(x), num(y), num(z)});
        } else {
            light.id = g.view.id("createPointLight", {num(light.r), num(light.g), num(light.b), num(intensity), num(x), num(y), num(z), num(light.range)});
        }
    } else {
        g.view.call("setLightProperties", {integer(light.id), num(light.r), num(light.g), num(light.b), num(intensity), num(x), num(y), num(z), num(light.range)});
    }
}

void syncAll() {
    syncLight(g.sun, "sunOn", "sunInt");
    syncLight(g.a, "aOn", "aInt");
    syncLight(g.b, "bOn", "bInt");
}

void applyMetal() {
    const double roughness = sliderValue("rough") / 100.0;
    g.view.call("setMaterialProperties", {integer(g.metal), num(0.18), num(0.55), num(0.95), num(0.95), num(roughness)});
}

void showLight(const char* readId, const Light& light) {
    if (!light.id) {
        setText(*g.doc, readId, "off");
        return;
    }
    const auto info = g.view.call("getLightInfo", {integer(light.id)}, 9);
    if (info.size() < 9) {
        setText(*g.doc, readId, "—");
        return;
    }
    const std::string kind = stringAt(info, 0);
    if (kind == "directional") {
        setText(*g.doc, readId, format("%s · %.0f lux · %.2f %.2f %.2f", kind.c_str(), numberAt(info, 4), numberAt(info, 5), numberAt(info, 6), numberAt(info, 7)));
    } else {
        setText(*g.doc, readId, format("%s · %.0f lm · %.1f %.1f %.1f", kind.c_str(), numberAt(info, 4), numberAt(info, 5), numberAt(info, 6), numberAt(info, 7)));
    }
}

void showMaterial(const char* id, std::int64_t entity) {
    const auto m = g.view.call("getMaterialProperties", {integer(entity)}, 5);
    if (m.size() >= 5) {
        setText(*g.doc, id, format("%.2f %.2f %.2f · m %.2f · r %.2f", numberAt(m, 0), numberAt(m, 1), numberAt(m, 2), numberAt(m, 3), numberAt(m, 4)));
    }
}

void refresh() {
    setText(*g.doc, "sunIntVal", format("%.0fk", sliderValue("sunInt")));
    setText(*g.doc, "sunAzVal", format("%.0f°", sliderValue("sunAz")));
    setText(*g.doc, "aIntVal", format("%.0fk", sliderValue("aInt")));
    setText(*g.doc, "bIntVal", format("%.0fk", sliderValue("bInt")));
    setText(*g.doc, "roughVal", format("%.2f", sliderValue("rough") / 100.0));
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "lights", std::to_string(intAt(stats, 2)));
    setText(*g.doc, "renderables", std::to_string(intAt(stats, 0)));
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    showLight("sunRead", g.sun);
    showLight("aRead", g.a);
    showLight("bRead", g.b);
    showMaterial("matMatte", g.matte);
    showMaterial("matMetal", g.metal);
    showMaterial("matRough", g.rough);
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Lighting",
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

    // 场景：相机、天空、地面、三个球。
    g.view.call("setCameraProjection", {num(55.0), num(0.1), num(300.0)});
    g.view.call("setCameraLookAt", {num(5.5), num(2.8), num(7.2), num(0.0), num(0.5), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.18), num(0.2), num(0.25)});
    setTransform(g.view, ground, 0.0, -0.7, 0.0, identity, 9.0, 9.0, 9.0);
    auto sphere = [&](double x, double r, double gr, double b, double metallic, double roughness) {
        const std::int64_t id = g.view.id("createSphere", {num(r), num(gr), num(b)});
        setTransform(g.view, id, x, -0.05, 0.0, identity, 1.3, 1.3, 1.3);
        g.view.call("setMaterialProperties", {integer(id), num(r), num(gr), num(b), num(metallic), num(roughness)});
        return id;
    };
    g.matte = sphere(-2.0, 0.85, 0.18, 0.12, 0.0, 0.85);
    g.metal = sphere(0.0, 0.18, 0.55, 0.95, 0.95, 0.2);
    g.rough = sphere(2.0, 0.25, 0.9, 0.4, 0.15, 0.55);
    applyMetal();

    g.sun.directional = true;
    g.sun.r = 1.0; g.sun.g = 0.95; g.sun.b = 0.88;
    g.a.r = 0.25; g.a.g = 0.5; g.a.b = 1.0; g.a.x = -2.5; g.a.y = 3.5; g.a.z = 2.0; g.a.range = 12.0;
    g.b.r = 1.0; g.b.g = 0.3; g.b.b = 0.15; g.b.x = 2.5; g.b.y = 2.5; g.b.z = -1.0; g.b.range = 10.0;
    syncAll();
    refresh();

    for (const char* id : {"sunOn", "aOn", "bOn"}) {
        byId(id)->addEventListener("change", [](kui::Event&) { syncAll(); refresh(); });
    }
    for (const char* id : {"sunInt", "sunAz", "aInt", "bInt"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { syncAll(); refresh(); });
    }
    byId("rough")->addEventListener("input", [](kui::Event&) { applyMetal(); refresh(); });

    kui::Platform::setInterval([]() { refresh(); }, 250);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText(*g.doc, "themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
