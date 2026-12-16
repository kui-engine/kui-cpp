// 阴影：一盏方向光照着一个蓝盒和一个红球，地面接收影子；阴影开关、贴图分辨率、类型、柔和度、每个物体的「投影 / 接收」、光的方位与仰角都能改。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (5.5, 3.3, 7.5) 看 (0, -0.2, 0)、夜空、地面（createPlane 缩放 8.5，y = -0.7，只接收阴影）、蓝盒 (-1.35, -0.05, 0) 与红球 (1.35, -0.05, 0)（缩放 1.3，缺省投影也接收）、
//            一盏方向光（100000 lux），环境光倍率压到 0.35（setSkyboxIntensity）。光「来自」方位 Azimuth（0～345°）、仰角 Elevation（20～80°）：指向光源的单位向量 L = (cos 仰角 x sin 方位, sin 仰角, cos 仰角 x cos 方位)，
//            经 setLightProperties 写成照射方向 -L。
//   阴影     Shadows on = setShadowsEnabled；Map size / Type / Softness = configureShadows(mapSize, softness, type)（type 0 PCF / 1 VSM / 2 DPCF / 3 PCSS）；
//            Box / Sphere casts、Ground receives = setEntityShadow(实体, 投影, 接收)（地面只接收、不投影）。每次改动后三组设置一起重新写给扩展，保证与控件一致。
//   读数     Shadows / Map size / Type / Settings 是 getShadowSettings 读回的真实设置（开关、贴图边长、类型、柔和度、偏移），Light 是 getLightInfo 读回的单位照射方向，
//            Frames 来自 getSceneStats。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/08_shadows";
constexpr double kPi = 3.14159265358979323846;
constexpr const char* kTypeNames[] = {"PCF", "VSM", "DPCF", "PCSS"};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t ground = 0, box = 0, sphere = 0, light = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }
bool checked(const char* id) { return kui::examples::controlChecked(byId(id)); }

// 两位小数、没有 "-0.00"：先四舍五入到两位，-0 并成 +0。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

int typeIndex() {
    const std::string chosen = kui::examples::controlValue(byId("type"));
    if (chosen == "vsm") return 1;
    if (chosen == "dpcf") return 2;
    if (chosen == "pcss") return 3;
    return 0;
}

// 把控件上的全部阴影设置与光的方向写给扩展，再把扩展读回的设置写到页面上。
void apply() {
    const double el = sliderValue("lightEl") * kPi / 180.0, az = sliderValue("lightAz") * kPi / 180.0;
    const double lx = std::cos(el) * std::sin(az), ly = std::sin(el), lz = std::cos(el) * std::cos(az);
    g.view.call("setLightProperties", {integer(g.light), num(1.0), num(0.95), num(0.88), num(100000.0), num(-lx), num(-ly), num(-lz)});
    g.view.call("setShadowsEnabled", {flag(checked("shadows"))});
    g.view.call("configureShadows", {num(std::atof(kui::examples::controlValue(byId("mapSize")).c_str())), num(sliderValue("softness")), integer(typeIndex())});
    g.view.call("setEntityShadow", {integer(g.box), flag(checked("boxCasts")), flag(true)});
    g.view.call("setEntityShadow", {integer(g.sphere), flag(checked("sphereCasts")), flag(true)});
    g.view.call("setEntityShadow", {integer(g.ground), flag(false), flag(checked("groundReceives"))});

    const auto s = g.view.call("getShadowSettings", {}, 5);
    if (s.size() >= 5) {
        setText(*g.doc, "stEnabled", intAt(s, 0) ? "On" : "Off");
        setText(*g.doc, "stMap", std::to_string(intAt(s, 1)));
        const int type = static_cast<int>(intAt(s, 3));
        setText(*g.doc, "stType", type >= 0 && type < 4 ? kTypeNames[type] : "?");
        setText(*g.doc, "softInfo", format("softness %.1f · bias %.4f", numberAt(s, 2), numberAt(s, 4)));
    }
    const auto info = g.view.call("getLightInfo", {integer(g.light)}, 9);
    if (info.size() >= 8) {
        setText(*g.doc, "lightInfo", format("%.2f, %.2f, %.2f", clean2(numberAt(info, 5)), clean2(numberAt(info, 6)), clean2(numberAt(info, 7))));
    }
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    setText(*g.doc, "softnessVal", format("%.1f", sliderValue("softness")));
    setText(*g.doc, "lightAzVal", format("%.0f°", sliderValue("lightAz")));
    setText(*g.doc, "lightElVal", format("%.0f°", sliderValue("lightEl")));
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Shadows",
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

    g.view.call("setCameraProjection", {num(50.0), num(0.1), num(40.0)});   // 远平面收近：阴影贴图覆盖的范围跟着缩小，影子更清晰
    g.view.call("setCameraLookAt", {num(5.5), num(3.3), num(7.5), num(0.0), num(-0.2), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("setSkyboxIntensity", {num(0.35)});    // 压低环境光，影子里才暗得下来
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    g.ground = g.view.id("createPlane", {num(0.50), num(0.55), num(0.62)});
    setTransform(g.view, g.ground, 0.0, -0.7, 0.0, identity, 8.5, 8.5, 8.5);
    g.box = g.view.id("createBox", {num(0.18), num(0.58), num(0.98)});
    setTransform(g.view, g.box, -1.35, -0.05, 0.0, identity, 1.3, 1.3, 1.3);
    g.sphere = g.view.id("createSphere", {num(0.98), num(0.32), num(0.16)});
    setTransform(g.view, g.sphere, 1.35, -0.05, 0.0, identity, 1.3, 1.3, 1.3);
    g.light = g.view.id("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(100000.0), num(0.5), num(-0.6), num(-0.5)});
    apply();

    for (const char* id : {"shadows", "boxCasts", "sphereCasts", "groundReceives"}) {
        byId(id)->addEventListener("change", [](kui::Event&) { apply(); });
    }
    for (const char* id : {"mapSize", "type"}) {
        byId(id)->addEventListener("change", [](kui::Event&) { apply(); });
    }
    for (const char* id : {"softness", "lightAz", "lightEl"}) {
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
