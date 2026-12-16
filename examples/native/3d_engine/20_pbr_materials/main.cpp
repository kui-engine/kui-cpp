// PBR 材质：3 行 x 5 列 15 个球，行是金属度、列是粗糙度，同一个底色、同一片天空下并排比较。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 0, 7.6) 看 (0, 0, 0)，竖直视角 36°；15 个球（createSphere，32 x 64 细分，半径 0.5）放在 x = (列 - 2) x 1.2、y = (1 - 行) x 1.2；
//            第 r 行金属度 = {0, 0.5, 1}[r]，第 c 列粗糙度 = {0, 0.25, 0.5, 0.75, 1}[c]。一盏方向光（主光）从相机左上方照过来，照射方向 (0.45, -0.55, -0.7)。
//   环境     Environment：Day / Sunset 是程序化 cubemap 天空（setSkyboxCubemap，太阳放在主光的反方向，金属球表面能看到它的亮斑），Studio 是纯色背景（setSkyboxColor，环境光回到扩展缺省的均匀光）；
//            Ambient（25～200 %）走 setSkyboxIntensity，Key light（0～150 klx）走 setLightProperties 原地改主光强度。
//   选中     点画面：click 事件的 offsetX / offsetY（相对 <kui-3d-view> 的左上角）交给 pickEntity，命中哪个球就选中它；Previous / Next 按行优先顺序循环选。
//            Metallic / Roughness 两个滑块（0～1，步长 0.05）只改选中的那个球；Reset sphere 让它回到格子里的值；Base colour 换全部 15 个球的底色，各球保持自己当前的金属度与粗糙度。
//   读数     全部向扩展现读：Spheres / Lights / Frames = getSceneStats，Row 1～3 = 该行第一列与最后一列两个球的 getMaterialProperties（金属度、粗糙度），
//            Selected = getEntityKind + getMaterialProperties（扩展把粗糙度夹到 0.04～1，所以拖到 0 读回 0.04），Scene 一行 = getSkyboxInfo 的种类与环境倍率、getLightInfo 的主光强度。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/20_pbr_materials";
constexpr int kRows = 3;
constexpr int kCols = 5;
constexpr int kCount = kRows * kCols;
constexpr double kMetal[kRows] = {0.0, 0.5, 1.0};
constexpr double kRough[kCols] = {0.0, 0.25, 0.5, 0.75, 1.0};
constexpr double kSpacing = 1.2;
// 主光的照射方向；天空里的太阳放在它的反方向（指向太阳）。
constexpr double kLightDir[3] = {0.45, -0.55, -0.7};

struct Colour {
    const char* id;
    double rgb[3];
};
constexpr Colour kColours[] = {
    {"gold", {1.0, 0.78, 0.34}},
    {"copper", {0.95, 0.64, 0.54}},
    {"red", {0.75, 0.08, 0.06}},
    {"white", {0.92, 0.92, 0.92}},
};

struct Sky {
    const char* id;
    bool cubemap;
    double top[3], horizon[3], bottom[3];
    double sunSize, sunPower;
};
constexpr Sky kSkies[] = {
    {"day", true, {0.15, 0.35, 0.85}, {0.65, 0.75, 0.90}, {0.25, 0.22, 0.20}, 6.0, 20.0},
    {"sunset", true, {0.10, 0.12, 0.30}, {0.95, 0.45, 0.15}, {0.10, 0.06, 0.05}, 10.0, 30.0},
    {"studio", false, {0.16, 0.17, 0.19}, {0.16, 0.17, 0.19}, {0.16, 0.17, 0.19}, 0.0, 0.0},
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t sphere[kCount] = {};
    double metallic[kCount] = {};
    double roughness[kCount] = {};
    int selected = 7;  // 第 2 行第 3 列（金属度 0.5、粗糙度 0.5）
    std::int64_t light = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

const Colour& currentColour() {
    const std::string chosen = kui::examples::controlValue(byId("baseColour"));
    for (const auto& c : kColours) {
        if (chosen == c.id) return c;
    }
    return kColours[0];
}

const Sky& currentSky() {
    const std::string chosen = kui::examples::controlValue(byId("environment"));
    for (const auto& s : kSkies) {
        if (chosen == s.id) return s;
    }
    return kSkies[0];
}

// 滑块值 -> 物理量：Ambient = 值 x 25 %，Key light = 值 x 10 klx，Metallic / Roughness = 值 x 0.05。
double ambientScale() { return sliderValue("ambient") * 0.25; }
double keyLux() { return sliderValue("keyLight") * 10000.0; }

void applyMaterial(int i) {
    const Colour& c = currentColour();
    g.view.call("setMaterialProperties", {integer(g.sphere[i]), num(c.rgb[0]), num(c.rgb[1]), num(c.rgb[2]), num(g.metallic[i]), num(g.roughness[i])});
}

void applyEnvironment() {
    const Sky& s = currentSky();
    if (s.cubemap) {
        const double len = std::sqrt(kLightDir[0] * kLightDir[0] + kLightDir[1] * kLightDir[1] + kLightDir[2] * kLightDir[2]);
        g.view.call("setSkyboxCubemap", {num(s.top[0]), num(s.top[1]), num(s.top[2]), num(s.horizon[0]), num(s.horizon[1]), num(s.horizon[2]),
                                         num(s.bottom[0]), num(s.bottom[1]), num(s.bottom[2]),
                                         num(-kLightDir[0] / len), num(-kLightDir[1] / len), num(-kLightDir[2] / len), num(s.sunSize), num(s.sunPower), num(256.0)});
    } else {
        g.view.call("setSkyboxColor", {num(s.top[0]), num(s.top[1]), num(s.top[2])});
    }
    g.view.call("setSkyboxIntensity", {num(ambientScale())});
}

void applyLight() {
    g.view.call("setLightProperties", {integer(g.light), num(1.0), num(0.97), num(0.92), num(keyLux()), num(kLightDir[0]), num(kLightDir[1]), num(kLightDir[2])});
}

void showValues() {
    setText(*g.doc, "ambientVal", format("%.0f %%", ambientScale() * 100.0));
    setText(*g.doc, "keyLightVal", format("%.0f klx", keyLux() / 1000.0));
    setText(*g.doc, "metallicVal", format("%.2f", sliderValue("metallic") * 0.05));
    setText(*g.doc, "roughnessVal", format("%.2f", sliderValue("roughness") * 0.05));
}

void refresh() {
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "spheres", std::to_string(intAt(stats, 0)));
    setText(*g.doc, "lights", std::to_string(intAt(stats, 2)));
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    const char* rowIds[kRows] = {"row1", "row2", "row3"};
    for (int r = 0; r < kRows; ++r) {
        const auto first = g.view.call("getMaterialProperties", {integer(g.sphere[r * kCols])}, 5);
        const auto last = g.view.call("getMaterialProperties", {integer(g.sphere[r * kCols + kCols - 1])}, 5);
        if (first.size() >= 5 && last.size() >= 5) {
            setText(*g.doc, rowIds[r], format("metallic %.2f · roughness %.2f to %.2f", numberAt(first, 3), numberAt(first, 4), numberAt(last, 4)));
        }
    }
    const int i = g.selected;
    const auto kind = g.view.call("getEntityKind", {integer(g.sphere[i])}, 1);
    setText(*g.doc, "selInfo", format("row %d · column %d · %s", i / kCols + 1, i % kCols + 1, stringAt(kind, 0).c_str()));
    const auto mat = g.view.call("getMaterialProperties", {integer(g.sphere[i])}, 5);
    if (mat.size() >= 5) {
        setText(*g.doc, "selMat", format("rgb %.2f %.2f %.2f · metallic %.2f · roughness %.2f", numberAt(mat, 0), numberAt(mat, 1), numberAt(mat, 2),
                                         numberAt(mat, 3), numberAt(mat, 4)));
    }
    const auto sky = g.view.call("getSkyboxInfo", {}, 16);
    const auto light = g.view.call("getLightInfo", {integer(g.light)}, 9);
    setText(*g.doc, "sceneInfo", format("sky %s · ambient %.2f · key light %.0f lux", stringAt(sky, 0).c_str(), numberAt(sky, 1), numberAt(light, 4)));
}

// 选中的球变了：两个滑块显示它当前的金属度与粗糙度。
void showSelected() {
    kui::examples::setControlValue(byId("metallic"), std::to_string(static_cast<int>(std::lround(g.metallic[g.selected] / 0.05))));
    kui::examples::setControlValue(byId("roughness"), std::to_string(static_cast<int>(std::lround(g.roughness[g.selected] / 0.05))));
    showValues();
    refresh();
}

void select(int index, const std::string& message) {
    g.selected = (index % kCount + kCount) % kCount;
    setText(*g.doc, "msg", message);
    showSelected();
}

std::string pickedMessage(int i) { return format("Picked row %d, column %d.", i / kCols + 1, i % kCols + 1); }

void onPick(kui::Event& event) {
    auto* mouse = dynamic_cast<kui::MouseEvent*>(&event);
    if (!mouse) return;
    const auto hit = g.view.call("pickEntity", {num(mouse->offsetX()), num(mouse->offsetY())}, 5);
    const std::int64_t id = intAt(hit, 0);
    for (int i = 0; i < kCount; ++i) {
        if (id != 0 && g.sphere[i] == id) {
            select(i, pickedMessage(i));
            return;
        }
    }
    setText(*g.doc, "msg", "No sphere under the pointer.");
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — PBR Materials",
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

    g.view.call("setCameraProjection", {num(36.0), num(0.1), num(100.0)});
    g.view.call("setCameraLookAt", {num(0.0), num(0.0), num(7.6), num(0.0), num(0.0), num(0.0)});
    g.light = g.view.id("createDirectionalLight", {num(1.0), num(0.97), num(0.92), num(keyLux()), num(kLightDir[0]), num(kLightDir[1]), num(kLightDir[2])});
    const Colour& colour = currentColour();
    for (int i = 0; i < kCount; ++i) {
        const int r = i / kCols, c = i % kCols;
        g.sphere[i] = g.view.id("createSphere", {num(colour.rgb[0]), num(colour.rgb[1]), num(colour.rgb[2]), num(1.0), integer(32), integer(64)});
        g.view.call("setEntityPosition", {integer(g.sphere[i]), num((c - 2) * kSpacing), num((1 - r) * kSpacing), num(0.0)});
        g.metallic[i] = kMetal[r];
        g.roughness[i] = kRough[c];
        applyMaterial(i);
    }
    applyEnvironment();
    showSelected();

    byId("baseColour")->addEventListener("change", [](kui::Event&) {
        for (int i = 0; i < kCount; ++i) applyMaterial(i);
        refresh();
    });
    byId("environment")->addEventListener("change", [](kui::Event&) { applyEnvironment(); refresh(); });
    byId("ambient")->addEventListener("input", [](kui::Event&) { showValues(); applyEnvironment(); refresh(); });
    byId("keyLight")->addEventListener("input", [](kui::Event&) { showValues(); applyLight(); refresh(); });
    byId("metallic")->addEventListener("input", [](kui::Event&) {
        g.metallic[g.selected] = sliderValue("metallic") * 0.05;
        applyMaterial(g.selected);
        showValues();
        refresh();
    });
    byId("roughness")->addEventListener("input", [](kui::Event&) {
        g.roughness[g.selected] = sliderValue("roughness") * 0.05;
        applyMaterial(g.selected);
        showValues();
        refresh();
    });
    byId("prev")->addEventListener("click", [](kui::Event&) { select(g.selected - 1, "Selected the previous sphere."); });
    byId("next")->addEventListener("click", [](kui::Event&) { select(g.selected + 1, "Selected the next sphere."); });
    byId("resetSphere")->addEventListener("click", [](kui::Event&) {
        const int i = g.selected;
        g.metallic[i] = kMetal[i / kCols];
        g.roughness[i] = kRough[i % kCols];
        applyMaterial(i);
        setText(*g.doc, "msg", "Sphere back to its grid values.");
        showSelected();
    });
    g.view.element->addEventListener("click", [](kui::Event& event) { onPick(event); });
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
