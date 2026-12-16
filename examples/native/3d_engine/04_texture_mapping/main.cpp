// 纹理映射：把程序化生成的贴图（棋盘格、条纹、渐变、噪声、砖墙）贴到 平面 / 立方体 / 球 / 圆柱 上，改 UV 重复次数与采样方式。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 2.6, 4.2) 看原点、夜空、一盏方向光；四个几何体（createPlane / createBox / createSphere / createCylinder，颜色白，金属度 0）
//            都建好，只让 Shape 选中的那个在场景里（addToScene / removeFromScene），其余摘出场景。
//   贴图     Pattern + Colours + Cells 决定贴图：createProceduralTexture(kind, 256, 颜色 A, 颜色 B, 格数)；任何一个改了就先 destroyTexture 旧的、
//            再造新的（所以 Textures 永远是 1，None 时是 0），并 setEntityTexture(实体, 贴图, Repeat U, Repeat V, 采样方式) 给四个几何体都换上；
//            None = clearEntityTexture，几何体回到灰色。Repeat U / V、Sampling（nearest / linear / mipmap）只改 setEntityTexture 的参数，不重新造图。
//   朝向     Yaw 滑块写四元数（绕 Y 轴）经 setEntityTransform；Spin 勾上后每 33 ms 转一点（Yaw 滑块跟着走）。
//   读数     Texture 一行 = getTextureInfo（宽 x 高、mipmap）；Shape 一行 = getEntityKind + getEntityTransform；Textures / In scene / Frames = getSceneStats。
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

constexpr const char* kEntryId = "native/3d_engine/04_texture_mapping";
constexpr double kPi = 3.14159265358979323846;
constexpr int kTextureSize = 256;

struct Palette { const char* id; double a[3]; double b[3]; };
constexpr Palette kPalettes[] = {
    {"blue", {0.15, 0.4, 0.9}, {0.95, 0.95, 0.95}},
    {"red", {0.85, 0.15, 0.1}, {0.95, 0.85, 0.2}},
    {"green", {0.2, 0.7, 0.3}, {0.05, 0.05, 0.05}},
};

struct Shape { const char* id; const char* method; double sx, sy, sz; double y; };
constexpr Shape kShapes[] = {
    {"plane", "createPlane", 3.0, 3.0, 3.0, 0.0},
    {"box", "createBox", 1.6, 1.6, 1.6, 0.0},
    {"sphere", "createSphere", 2.0, 2.0, 2.0, 0.0},
    {"cylinder", "createCylinder", 1.4, 2.0, 1.4, 0.0},
};
constexpr int kShapeCount = 4;

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t entities[kShapeCount] = {0, 0, 0, 0};
    std::int64_t texture = 0;
    double yaw = 30.0;
    std::chrono::steady_clock::time_point last;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }
std::string selected(const char* id) { return kui::examples::controlValue(byId(id)); }

int currentShape() {
    const std::string chosen = selected("shape");
    for (int i = 0; i < kShapeCount; ++i) {
        if (chosen == kShapes[i].id) return i;
    }
    return 0;
}

void applyTransform() {
    const int index = currentShape();
    const auto& shape = kShapes[index];
    double q[4];
    axisAngle(0.0, 1.0, 0.0, g.yaw * kPi / 180.0, q);
    setTransform(g.view, g.entities[index], 0.0, shape.y, 0.0, q, shape.sx, shape.sy, shape.sz);
    setText(*g.doc, "yawVal", format("%.0f°", g.yaw));
    kui::examples::setControlValue(byId("yaw"), std::to_string(static_cast<int>(std::lround(g.yaw)) % 360));
}

void applyShapeVisibility() {
    const int index = currentShape();
    for (int i = 0; i < kShapeCount; ++i) {
        g.view.call(i == index ? "addToScene" : "removeFromScene", {integer(g.entities[i])});
    }
    applyTransform();
}

// 重新造贴图并贴到四个几何体上；None 清掉贴图。
void applyTexture() {
    if (g.texture) {
        for (int i = 0; i < kShapeCount; ++i) g.view.call("clearEntityTexture", {integer(g.entities[i])});
        g.view.call("destroyTexture", {integer(g.texture)});
        g.texture = 0;
    }
    const std::string kind = selected("kind");
    if (kind != "none") {
        const std::string palette = selected("palette");
        const Palette* p = &kPalettes[0];
        for (const auto& candidate : kPalettes) {
            if (palette == candidate.id) p = &candidate;
        }
        g.texture = g.view.id("createProceduralTexture", {text(kind), integer(kTextureSize), num(p->a[0]), num(p->a[1]), num(p->a[2]),
                                                          num(p->b[0]), num(p->b[1]), num(p->b[2]), num(sliderValue("cells"))});
    }
    for (int i = 0; i < kShapeCount; ++i) {
        if (g.texture) {
            g.view.call("setMaterialProperties", {integer(g.entities[i]), num(1.0), num(1.0), num(1.0), num(0.0), num(0.6)});
            g.view.call("setEntityTexture", {integer(g.entities[i]), integer(g.texture), num(sliderValue("repeatU")), num(sliderValue("repeatV")),
                                             integer(static_cast<int>(sliderValue("filter")))});
        } else {
            g.view.call("setMaterialProperties", {integer(g.entities[i]), num(0.7), num(0.7), num(0.7), num(0.0), num(0.6)});
        }
    }
}

// 只改 UV 重复与采样（不重新造图）。
void applySampling() {
    if (!g.texture) return;
    for (int i = 0; i < kShapeCount; ++i) {
        g.view.call("setEntityTexture", {integer(g.entities[i]), integer(g.texture), num(sliderValue("repeatU")), num(sliderValue("repeatV")),
                                         integer(static_cast<int>(sliderValue("filter")))});
    }
}

void refresh() {
    setText(*g.doc, "cellsVal", format("%.0f", sliderValue("cells")));
    setText(*g.doc, "repeatUVal", format("%.0f", sliderValue("repeatU")));
    setText(*g.doc, "repeatVVal", format("%.0f", sliderValue("repeatV")));
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "textures", std::to_string(intAt(stats, 6)));
    setText(*g.doc, "inScene", std::to_string(intAt(stats, 1)));
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    if (g.texture) {
        const auto info = g.view.call("getTextureInfo", {integer(g.texture)}, 3);
        if (info.size() >= 3) {
            setText(*g.doc, "texInfo", format("%.0f x %.0f · %s", numberAt(info, 0), numberAt(info, 1), intAt(info, 2) ? "mipmapped" : "no mipmaps"));
        } else {
            setText(*g.doc, "texInfo", "—");
        }
    } else {
        setText(*g.doc, "texInfo", "none");
    }
    const int index = currentShape();
    const auto xf = g.view.call("getEntityTransform", {integer(g.entities[index])}, 10);
    const std::string kind = stringAt(g.view.call("getEntityKind", {integer(g.entities[index])}, 1), 0);
    if (xf.size() >= 10) {
        setText(*g.doc, "shapeInfo", format("%s · scale %.1f %.1f %.1f · qy %.2f", kind.c_str(), numberAt(xf, 7), numberAt(xf, 8), numberAt(xf, 9), numberAt(xf, 4)));
    }
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Texture Mapping",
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
    g.view.call("setCameraLookAt", {num(0.0), num(2.6), num(4.2), num(0.0), num(0.0), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(60000.0), num(-0.4), num(-1.0), num(-0.6)});
    for (int i = 0; i < kShapeCount; ++i) g.entities[i] = g.view.id(kShapes[i].method, {num(1.0), num(1.0), num(1.0)});
    applyTexture();
    applyShapeVisibility();
    g.last = std::chrono::steady_clock::now();
    refresh();

    byId("shape")->addEventListener("change", [](kui::Event&) { applyShapeVisibility(); refresh(); });
    for (const char* id : {"kind", "palette"}) {
        byId(id)->addEventListener("change", [](kui::Event&) { applyTexture(); refresh(); });
    }
    byId("cells")->addEventListener("input", [](kui::Event&) { applyTexture(); refresh(); });
    for (const char* id : {"repeatU", "repeatV"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { applySampling(); refresh(); });
    }
    byId("filter")->addEventListener("change", [](kui::Event&) { applySampling(); refresh(); });
    byId("yaw")->addEventListener("input", [](kui::Event&) {
        g.yaw = sliderValue("yaw");
        applyTransform();
        refresh();
    });

    kui::Platform::setInterval([]() {
        const auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - g.last).count();
        g.last = now;
        if (dt > 0.1) dt = 0.1;
        if (kui::examples::controlChecked(byId("spin"))) {
            g.yaw = std::fmod(g.yaw + 45.0 * dt, 360.0);
            applyTransform();
        }
        refresh();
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
