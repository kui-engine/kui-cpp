// 后处理：同一个场景上叠 Bloom（亮处泛光）、色调映射和距离雾。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 2.2, 8) 看 (0, 0.3, -1)、夜空、一盏很亮的方向光（450000 lux，亮到白色物体超过 Bloom 的阈值）、暗色地面（createPlane 缩放 30，y = -0.5）、三排亮色的盒子和球（x = -2.4 / 0 / 2.4，z = -4 / -1.5 / 1 三排，盒与球交替，边长 1.2）。
//   Bloom    Enabled 勾选 = configureBloom(强度, 6 层, 阈值)（它同时把 Bloom 打开）/ setBloomEnabled(false)；Strength = 滑块值 x 0.1（0.1～1.0）；Threshold 下拉 10 / 100 / 1000（扩展把阈值夹到不低于 10）。
//   色调映射 setToneMapping(0 Linear / 1 ACES legacy / 2 ACES)。
//   雾       Enabled 勾选 = configureFog(密度, 起雾距离 1, 最大不透明度 1, 雾色 rgb, 高度衰减 0, 类型 0) / setFogEnabled(false)；Density = 滑块值 x 0.01（0.01～0.15）；Colour 下拉 Slate / Warm / White。
//   读数     全部向扩展现读：Bloom / Tone map / Fog 三行 = getPostProcessInfo 读回的真实设置（扩展对参数的夹取也反映在里面），Objects / Lights = getSceneStats 的渲染实体数与灯数。
//            Reset effects 把所有控件放回初始（Bloom 开 0.40 / 阈值 10，ACES legacy，雾关 0.06 / Slate）并重新应用。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/19_post_processing";

struct FogColour { const char* id; double r, g, b; };
constexpr FogColour kFogColours[3] = {{"slate", 0.12, 0.18, 0.32}, {"warm", 0.85, 0.55, 0.35}, {"white", 0.90, 0.90, 0.95}};
constexpr const char* kToneNames[3] = {"Linear", "ACES legacy", "ACES"};

struct State {
    kui::Document* doc = nullptr;
    View view;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }
bool checked(const char* id) { return kui::examples::controlChecked(byId(id)); }

double strength() { return sliderValue("bloomStrength") * 0.1; }
double density() { return sliderValue("fogDensity") * 0.01; }

void showValues() {
    setText(*g.doc, "bloomStrengthVal", format("%.2f", strength()));
    setText(*g.doc, "fogDensityVal", format("%.2f", density()));
}

void applyBloom() {
    if (checked("bloomOn")) {
        g.view.call("configureBloom", {num(strength()), integer(6), num(sliderValue("bloomThreshold"))});
    } else {
        g.view.call("setBloomEnabled", {flag(false)});
    }
}

void applyTone() { g.view.call("setToneMapping", {integer(static_cast<std::int64_t>(sliderValue("toneMap")))}); }

void applyFog() {
    if (checked("fogOn")) {
        const std::string id = kui::examples::controlValue(byId("fogColour"));
        FogColour colour = kFogColours[0];
        for (const auto& c : kFogColours) {
            if (id == c.id) colour = c;
        }
        g.view.call("configureFog", {num(density()), num(1.0), num(1.0), num(colour.r), num(colour.g), num(colour.b), num(0.0), integer(0)});
    } else {
        g.view.call("setFogEnabled", {flag(false)});
    }
}

void refresh() {
    const auto info = g.view.call("getPostProcessInfo", {}, 13);
    if (info.size() >= 13) {
        setText(*g.doc, "bloomInfo", intAt(info, 0) ? format("on · strength %.2f · %d levels · threshold %.0f", numberAt(info, 1), static_cast<int>(intAt(info, 2)), numberAt(info, 3)) : std::string("off"));
        const int tone = static_cast<int>(intAt(info, 4));
        setText(*g.doc, "toneInfo", tone >= 0 && tone < 3 ? kToneNames[tone] : "?");
        setText(*g.doc, "fogInfo", intAt(info, 5) ? format("on · density %.2f · colour %.2f, %.2f, %.2f", numberAt(info, 6), numberAt(info, 9), numberAt(info, 10), numberAt(info, 11)) : std::string("off"));
    }
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "objects", std::to_string(intAt(stats, 0)));
    setText(*g.doc, "lights", std::to_string(intAt(stats, 2)));
}

void applyAll() {
    showValues();
    applyBloom();
    applyTone();
    applyFog();
    refresh();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Post Processing",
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
    g.view.call("setCameraLookAt", {num(0.0), num(2.2), num(8.0), num(0.0), num(0.3), num(-1.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(450000.0), num(-0.5), num(-1.0), num(-0.6)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.03), num(0.035), num(0.045)});
    setTransform(g.view, ground, 0.0, -0.5, 0.0, identity, 30.0, 30.0, 30.0);
    const double colours[9][3] = {{1.00, 0.18, 0.08}, {1.00, 0.85, 0.10}, {0.28, 1.00, 0.30},
                                  {0.08, 0.88, 1.00}, {1.00, 1.00, 1.00}, {1.00, 0.16, 0.58},
                                  {1.00, 0.55, 0.10}, {0.20, 0.42, 1.00}, {0.74, 0.20, 1.00}};
    for (int i = 0; i < 9; ++i) {
        const std::int64_t entity = g.view.id(i % 2 ? "createSphere" : "createBox", {num(colours[i][0]), num(colours[i][1]), num(colours[i][2])});
        const double x = -2.4 + 2.4 * (i % 3), z = -4.0 + 2.5 * (i / 3);
        setTransform(g.view, entity, x, 0.0, z, identity, 1.2, 1.2, 1.2);
    }
    applyAll();

    byId("bloomOn")->addEventListener("change", [](kui::Event&) { applyBloom(); refresh(); });
    byId("bloomStrength")->addEventListener("input", [](kui::Event&) { showValues(); applyBloom(); refresh(); });
    byId("bloomThreshold")->addEventListener("change", [](kui::Event&) { applyBloom(); refresh(); });
    byId("toneMap")->addEventListener("change", [](kui::Event&) { applyTone(); refresh(); });
    byId("fogOn")->addEventListener("change", [](kui::Event&) { applyFog(); refresh(); });
    byId("fogDensity")->addEventListener("input", [](kui::Event&) { showValues(); applyFog(); refresh(); });
    byId("fogColour")->addEventListener("change", [](kui::Event&) { applyFog(); refresh(); });
    byId("reset")->addEventListener("click", [](kui::Event&) {
        kui::examples::setControlChecked(byId("bloomOn"), true);
        kui::examples::setControlValue(byId("bloomStrength"), "4");
        kui::examples::setControlValue(byId("bloomThreshold"), "10");
        kui::examples::setControlValue(byId("toneMap"), "1");
        kui::examples::setControlChecked(byId("fogOn"), false);
        kui::examples::setControlValue(byId("fogDensity"), "6");
        kui::examples::setControlValue(byId("fogColour"), "slate");
        applyAll();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText(*g.doc, "themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
