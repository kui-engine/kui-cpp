// 最小的 3D 场景：一台相机、一盏方向光、一个程序化三角形（扩展 kui_ext_3d 的 <kui-3d-view>，Filament 渲染）。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   搭场景   宿主先 initExtensions(kui_ext_3d 所在目录) 再加载页面；然后经扩展的方法搭场景：setCameraProjection / setCameraLookAt、
//            setSkyboxColor、createDirectionalLight、createTriangle（返回实体 id）、setMaterialProperties、setEntityTransform。
//   控件     Visible = addToScene / removeFromScene；Red / Green / Blue = setMaterialProperties（颜色）；Scale = setEntityTransform；
//            Distance / FOV = 相机的 setCameraLookAt（眼睛在 (0, 0.2, 距离)、看原点）/ setCameraProjection；
//            Sky = setSkyboxColor（三种颜色）；Directional light = createDirectionalLight / destroyEntity；Reset scene 全部回到初始值。
//   读数     页面上所有数都是向扩展现读的真实状态，不是宿主记的账：getSceneStats（渲染实体数、在场景里的个数、灯数、已渲染帧数）、
//            getCameraInfo（相机眼睛 / fov）、getEntityTransform（三角形的世界变换）、getMaterialProperties（三角形的材质颜色）。
//            每 250 ms 读一次，改了设置也立刻读一次。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/01_hello_triangle";

// 初始值（Reset scene 回到这里）。
constexpr double kRed = 0.15, kGreen = 0.65, kBlue = 1.0;
constexpr double kScale = 1.25;
constexpr double kDistance = 4.0;
constexpr double kFov = 55.0;

struct Sky { const char* id; double r, g, b; };
constexpr Sky kSkies[] = {{"night", 0.02, 0.035, 0.08}, {"dusk", 0.32, 0.12, 0.2}, {"day", 0.3, 0.55, 0.9}};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t triangle = 0;
    std::int64_t light = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

void applyCamera() {
    const double distance = sliderValue("distance");
    g.view.call("setCameraProjection", {num(sliderValue("fov")), num(0.1), num(300.0)});
    g.view.call("setCameraLookAt", {num(0.0), num(0.2), num(distance), num(0.0), num(0.0), num(0.0)});
    setText(*g.doc, "distanceVal", format("%.1f", distance));
    setText(*g.doc, "fovVal", format("%.0f°", sliderValue("fov")));
}

void applyTriangle() {
    const double r = sliderValue("red") / 100.0, gr = sliderValue("green") / 100.0, b = sliderValue("blue") / 100.0;
    const double scale = sliderValue("scale") / 100.0;
    g.view.call("setMaterialProperties", {integer(g.triangle), num(r), num(gr), num(b), num(0.0), num(0.5)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, g.triangle, 0.0, 0.0, 0.0, identity, scale, scale, scale);
    setText(*g.doc, "redVal", format("%.2f", r));
    setText(*g.doc, "greenVal", format("%.2f", gr));
    setText(*g.doc, "blueVal", format("%.2f", b));
    setText(*g.doc, "scaleVal", format("%.2f", scale));
}

void applySky() {
    const std::string chosen = kui::examples::controlValue(byId("sky"));
    for (const auto& sky : kSkies) {
        if (chosen == sky.id) g.view.call("setSkyboxColor", {num(sky.r), num(sky.g), num(sky.b)});
    }
}

void applyLight(bool on) {
    if (on && !g.light) {
        g.light = g.view.id("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(110000.0), num(-0.8), num(-1.0), num(-0.5)});
    } else if (!on && g.light) {
        g.view.call("destroyEntity", {integer(g.light)});
        g.light = 0;
    }
}

// 向扩展现读一遍真实状态写到页面上。
void refresh() {
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "renderables", std::to_string(intAt(stats, 0)));
    setText(*g.doc, "inScene", std::to_string(intAt(stats, 1)));
    setText(*g.doc, "lights", std::to_string(intAt(stats, 2)));
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));

    const auto cam = g.view.call("getCameraInfo", {}, 12);
    if (cam.size() >= 12) {
        setText(*g.doc, "camera", format("eye (%.1f, %.1f, %.1f), fov %.0f°", numberAt(cam, 0), numberAt(cam, 1), numberAt(cam, 2),
                                         numberAt(cam, 9)));
    }
    const auto xf = g.view.call("getEntityTransform", {integer(g.triangle)}, 10);
    const auto mat = g.view.call("getMaterialProperties", {integer(g.triangle)}, 5);
    if (xf.size() >= 10 && mat.size() >= 5) {
        setText(*g.doc, "triangle", format("colour %.2f %.2f %.2f, scale %.2f", numberAt(mat, 0), numberAt(mat, 1), numberAt(mat, 2), numberAt(xf, 7)));
    }
}

void resetControls() {
    kui::examples::setControlValue(byId("red"), std::to_string(static_cast<int>(kRed * 100 + 0.5)));
    kui::examples::setControlValue(byId("green"), std::to_string(static_cast<int>(kGreen * 100 + 0.5)));
    kui::examples::setControlValue(byId("blue"), std::to_string(static_cast<int>(kBlue * 100 + 0.5)));
    kui::examples::setControlValue(byId("scale"), std::to_string(static_cast<int>(kScale * 100 + 0.5)));
    kui::examples::setControlValue(byId("distance"), std::to_string(static_cast<int>(kDistance)));
    kui::examples::setControlValue(byId("fov"), std::to_string(static_cast<int>(kFov)));
    kui::examples::setControlValue(byId("sky"), "night");
    kui::examples::setControlChecked(byId("visible"), true);
    kui::examples::setControlChecked(byId("light"), true);
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Minimal 3D Scene",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    // 扩展先装、页面后载：解析 <kui-3d-view> 时注册表里已经有它的定义。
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

    // 搭场景：相机、天空、灯、三角形。
    applyCamera();
    applySky();
    applyLight(true);
    g.triangle = g.view.id("createTriangle", {num(kRed), num(kGreen), num(kBlue)});
    applyTriangle();
    refresh();

    byId("visible")->addEventListener("change", [](kui::Event&) {
        g.view.call(kui::examples::controlChecked(byId("visible")) ? "addToScene" : "removeFromScene", {integer(g.triangle)});
        refresh();
    });
    for (const char* id : {"red", "green", "blue", "scale"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { applyTriangle(); refresh(); });
    }
    for (const char* id : {"distance", "fov"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { applyCamera(); refresh(); });
    }
    byId("sky")->addEventListener("change", [](kui::Event&) { applySky(); });
    byId("light")->addEventListener("change", [](kui::Event&) {
        applyLight(kui::examples::controlChecked(byId("light")));
        refresh();
    });
    byId("reset")->addEventListener("click", [](kui::Event&) {
        resetControls();
        applyCamera();
        applySky();
        applyLight(true);
        g.view.call("addToScene", {integer(g.triangle)});
        applyTriangle();
        refresh();
    });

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
