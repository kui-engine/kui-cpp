// 地形：程序化高度场 + 贴地的探针小球 + 水面。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 8.5, 12) 看 (0, 0.3, 0)，竖直视角 45°；淡蓝色纯色天空、一盏方向光。
//            地形 = createTerrain(64, 64, 10, 10, Height, Seed, Octaves, 低处绿, 高处浅棕)：64 x 64 格、10 x 10 米、以原点为中心，高度 ∈ [0, Height)；
//            Seed / Octaves / Height 任何一项变了就 destroyEntity 旧地形、按新参数重建（地形保持单位变换，getTerrainHeight 的局部坐标就是世界坐标）。
//   探针     小球（createSphere，缩放 0.6，半径 0.3）放在 (Probe X, 地面高度 + 0.15, Probe Z)，地面高度向扩展读（getTerrainHeight）；地形重建后重新放一次。
//   水面     蓝色平面（createPlane，缩放 10 x 10）放在 y = Height x Sea level；Sea level 为 0 % 时 removeFromScene 把它拿掉，再调回来时 addToScene。
//   读数     全部向扩展现读：Objects / In scene / Frames = getSceneStats；Mesh = getTerrainInfo 的格子 / 顶点 / 三角形数；Heights = getTerrainInfo 的最低 / 最高点；
//            Probe = getTerrainHeight 的地面高度与探针 getEntityTransform 的 y；水面一行 = 水面 isEntityInScene 与 getEntityTransform 的 y，探针在水上还是水下由这两个读数比较得出。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/21_terrain";
constexpr int kCells = 64;
constexpr double kSize = 10.0;
constexpr double kProbeRadius = 0.3;

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t terrain = 0;
    std::int64_t probe = 0;
    std::int64_t water = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 滑块值 -> 物理量：Height = 值 x 0.25 米，Probe X / Z = 值 x 0.5 米，Sea level = 值 x 10 %。
int seed() { return std::atoi(kui::examples::controlValue(byId("seed")).c_str()); }
int octaves() { return static_cast<int>(sliderValue("octaves")); }
double heightScale() { return sliderValue("height") * 0.25; }
double probeX() { return sliderValue("probeX") * 0.5; }
double probeZ() { return sliderValue("probeZ") * 0.5; }
double seaFraction() { return sliderValue("sea") * 0.1; }

// 两位 / 一位小数、没有 "-0.0"。
double clean(double v, double scale) {
    v = std::round(v * scale) / scale;
    return v == 0.0 ? 0.0 : v;
}

void showValues() {
    setText(*g.doc, "octavesVal", std::to_string(octaves()));
    setText(*g.doc, "heightVal", format("%.2f m", heightScale()));
    setText(*g.doc, "probeXVal", format("%.1f m", clean(probeX(), 10.0)));
    setText(*g.doc, "probeZVal", format("%.1f m", clean(probeZ(), 10.0)));
    setText(*g.doc, "seaVal", format("%.0f %%", seaFraction() * 100.0));
}

void buildTerrain() {
    if (g.terrain) g.view.call("destroyEntity", {integer(g.terrain)});
    g.terrain = g.view.id("createTerrain", {integer(kCells), integer(kCells), num(kSize), num(kSize), num(heightScale()), integer(seed()), integer(octaves()),
                                            num(0.20), num(0.45), num(0.16), num(0.86), num(0.78), num(0.62)});
}

// 探针贴地：地面高度向扩展读，球心放在地面上方一个半径处。
void placeProbe() {
    const double ground = numberAt(g.view.call("getTerrainHeight", {integer(g.terrain), num(probeX()), num(probeZ())}, 1), 0);
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, g.probe, probeX(), ground + kProbeRadius, probeZ(), identity, 2.0 * kProbeRadius, 2.0 * kProbeRadius, 2.0 * kProbeRadius);
}

void placeWater() {
    if (seaFraction() <= 0.0) {
        g.view.call("removeFromScene", {integer(g.water)});
        return;
    }
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, g.water, 0.0, heightScale() * seaFraction(), 0.0, identity, kSize, 1.0, kSize);
    if (intAt(g.view.call("isEntityInScene", {integer(g.water)}, 1), 0) == 0) g.view.call("addToScene", {integer(g.water)});
}

void refresh() {
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "objects", std::to_string(intAt(stats, 0)));
    setText(*g.doc, "inScene", std::to_string(intAt(stats, 1)));
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    const auto info = g.view.call("getTerrainInfo", {integer(g.terrain)}, 6);
    if (info.size() >= 6) {
        setText(*g.doc, "meshInfo", format("%d x %d cells · %d verts · %d tris", static_cast<int>(intAt(info, 0)), static_cast<int>(intAt(info, 1)),
                                           static_cast<int>(intAt(info, 2)), static_cast<int>(intAt(info, 3))));
        setText(*g.doc, "heightInfo", format("min %.2f m · max %.2f m", numberAt(info, 4), numberAt(info, 5)));
    }
    const double ground = numberAt(g.view.call("getTerrainHeight", {integer(g.terrain), num(probeX()), num(probeZ())}, 1), 0);
    const auto probe = g.view.call("getEntityTransform", {integer(g.probe)}, 10);
    setText(*g.doc, "probeInfo", format("ground %.2f m · ball y %.2f m", ground, numberAt(probe, 1)));
    const bool wet = intAt(g.view.call("isEntityInScene", {integer(g.water)}, 1), 0) != 0;
    if (wet) {
        const double level = numberAt(g.view.call("getEntityTransform", {integer(g.water)}, 10), 1);
        setText(*g.doc, "waterInfo", format("water at %.2f m · ground %s water", level, ground < level ? "under" : "above"));
    } else {
        setText(*g.doc, "waterInfo", "no water (plane removed from the scene)");
    }
}

void rebuild() {
    showValues();
    buildTerrain();
    placeProbe();
    placeWater();
    refresh();
}

void defaults() {
    kui::examples::setControlValue(byId("seed"), "1234");
    kui::examples::setControlValue(byId("octaves"), "5");
    kui::examples::setControlValue(byId("height"), "8");
    kui::examples::setControlValue(byId("probeX"), "0");
    kui::examples::setControlValue(byId("probeZ"), "0");
    kui::examples::setControlValue(byId("sea"), "3");
    rebuild();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Terrain",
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

    g.view.call("setCameraProjection", {num(45.0), num(0.1), num(100.0)});
    g.view.call("setCameraLookAt", {num(0.0), num(8.5), num(12.0), num(0.0), num(0.3), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.42), num(0.62), num(0.86)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.96), num(0.9), num(90000.0), num(-0.45), num(-1.0), num(-0.35)});
    g.probe = g.view.id("createSphere", {num(0.95), num(0.28), num(0.18)});
    g.water = g.view.id("createPlane", {num(0.12), num(0.36), num(0.72)});
    defaults();

    byId("seed")->addEventListener("change", [](kui::Event&) { rebuild(); });
    byId("octaves")->addEventListener("input", [](kui::Event&) { rebuild(); });
    byId("height")->addEventListener("input", [](kui::Event&) { rebuild(); });
    byId("probeX")->addEventListener("input", [](kui::Event&) { showValues(); placeProbe(); refresh(); });
    byId("probeZ")->addEventListener("input", [](kui::Event&) { showValues(); placeProbe(); refresh(); });
    byId("sea")->addEventListener("input", [](kui::Event&) { showValues(); placeWater(); refresh(); });
    byId("reset")->addEventListener("click", [](kui::Event&) { defaults(); });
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
