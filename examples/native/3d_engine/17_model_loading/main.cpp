// 模型加载：用 loadGltf 把一个 .glb 读进场景。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   素材     stylized_tank.glb（带贴图的坦克，650 KB）与页面放在同一个目录，随示例分发（页面旁素材：运行期在 assets/<条目 id>/ 下）；Path 输入框里写相对页面目录的文件名（也可以写绝对路径）。
//   场景     相机 (7, 4.5, 9) 看 (0, 1.5, 0.3)、夜空、一盏方向光，没有地面。启动时先把 Path 里的坦克加载进来。
//   加载     Load：先 loadGltf 新模型，成功了才 destroyAsset 旧的（失败：loadGltf 返回 0，原来的模型不受影响）；Unload：destroyAsset。
//   摆放     setAssetTransform(句柄, 位置 (Offset X, 0, 0), 绕 Y 转 Yaw 的四元数, 缩放 Scale)：Yaw = 滑块值 x 15 度，Scale = 值 x 0.25，Offset X = 值 x 0.5 米。Frame 用读回的包围盒算出相机位置：
//            中心 + 方向 (0.5, 0.35, 0.8) 的单位向量 x (包围球半径 / sin(fov/2) x 1.1)，看向中心（fov 50 度）。
//   读数     全部向扩展现读：Assets = getSceneStats 的资产数（与宿主记的句柄、getAssetAnimationCount 的剪辑数一起写在一行），Size / Center = getAssetBounds 读回的世界包围盒
//            （含 Yaw / Scale / Offset X 的摆放），Camera = getCameraInfo 的眼睛位置。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/17_model_loading";
constexpr double kPi = 3.14159265358979323846;
using Values = std::vector<kui::ExtensionValue>;

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::filesystem::path baseDir;  // 页面（与随它分发的模型）所在目录
    std::int64_t asset = 0;
    std::string loadedPath;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 两位小数、没有 "-0.00"。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

// 滑块值 -> 摆放：Yaw = 值 x 15 度，Scale = 值 x 0.25，Offset X = 值 x 0.5 米。
double yawDeg() { return sliderValue("yaw") * 15.0; }
double scaleValue() { return sliderValue("scale") * 0.25; }
double offsetX() { return sliderValue("offset") * 0.5; }

void showValues() {
    setText(*g.doc, "yawVal", format("%.0f°", yawDeg()));
    setText(*g.doc, "scaleVal", format("%.2f", scaleValue()));
    setText(*g.doc, "offsetVal", format("%.1f m", offsetX()));
}

void applyTransform() {
    if (!g.asset) return;
    double q[4];
    axisAngle(0.0, 1.0, 0.0, yawDeg() * kPi / 180.0, q);
    const double s = scaleValue();
    g.view.call("setAssetTransform", {integer(g.asset), num(offsetX()), num(0.0), num(0.0), num(q[0]), num(q[1]), num(q[2]), num(q[3]), num(s), num(s), num(s)});
}

// Path 框里的文字 -> 文件：绝对路径照用，相对路径按页面所在目录。
std::string resolvePath(const std::string& typed) {
    const std::filesystem::path path(typed);
    return kui::examples::utf8PathText(path.is_absolute() ? path : g.baseDir / path);
}

std::string trimmed(std::string text) {
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.pop_back();
    std::size_t start = 0;
    while (start < text.size() && (text[start] == ' ' || text[start] == '\t')) ++start;
    return text.substr(start);
}

void refresh() {
    const auto stats = g.view.call("getSceneStats", {}, 8);
    const auto clips = g.asset ? g.view.call("getAssetAnimationCount", {integer(g.asset)}, 1) : Values{};
    setText(*g.doc, "assetsInfo", format("%d loaded · handle %s · %d clips", static_cast<int>(intAt(stats, 3)), g.asset ? std::to_string(g.asset).c_str() : "—", static_cast<int>(intAt(clips, 0))));
    setText(*g.doc, "modelInfo", g.asset ? g.loadedPath : std::string("none"));
    const auto bounds = g.asset ? g.view.call("getAssetBounds", {integer(g.asset)}, 6) : Values{};
    if (bounds.size() >= 6) {
        setText(*g.doc, "sizeInfo", format("%.2f x %.2f x %.2f m", clean2(numberAt(bounds, 3) - numberAt(bounds, 0)), clean2(numberAt(bounds, 4) - numberAt(bounds, 1)), clean2(numberAt(bounds, 5) - numberAt(bounds, 2))));
        setText(*g.doc, "centerInfo", format("x %.2f · y %.2f · z %.2f", clean2((numberAt(bounds, 0) + numberAt(bounds, 3)) / 2), clean2((numberAt(bounds, 1) + numberAt(bounds, 4)) / 2),
                                              clean2((numberAt(bounds, 2) + numberAt(bounds, 5)) / 2)));
    } else {
        setText(*g.doc, "sizeInfo", "—");
        setText(*g.doc, "centerInfo", "—");
    }
    const auto camera = g.view.call("getCameraInfo", {}, 12);
    if (camera.size() >= 3) setText(*g.doc, "cameraInfo", format("eye (%.2f, %.2f, %.2f)", clean2(numberAt(camera, 0)), clean2(numberAt(camera, 1)), clean2(numberAt(camera, 2))));
}

void load() {
    const std::string typed = trimmed(kui::examples::controlValue(byId("modelPath")));
    const std::int64_t handle = typed.empty() ? 0 : g.view.id("loadGltf", {text(resolvePath(typed))});
    if (!handle) {
        setText(*g.doc, "msg", format("Could not load %s (loadGltf returned 0).", typed.c_str()));
        refresh();
        return;
    }
    if (g.asset) g.view.call("destroyAsset", {integer(g.asset)}, 1);
    g.asset = handle;
    g.loadedPath = typed;
    applyTransform();
    setText(*g.doc, "msg", format("Loaded %s as asset %lld.", typed.c_str(), static_cast<long long>(handle)));
    refresh();
}

void unload() {
    if (!g.asset) {
        setText(*g.doc, "msg", "No model is loaded.");
        refresh();
        return;
    }
    g.view.call("destroyAsset", {integer(g.asset)}, 1);
    setText(*g.doc, "msg", format("Unloaded asset %lld.", static_cast<long long>(g.asset)));
    g.asset = 0;
    refresh();
}

// 用读回的包围盒把相机对准模型。
void frameModel() {
    const auto b = g.asset ? g.view.call("getAssetBounds", {integer(g.asset)}, 6) : Values{};
    if (b.size() < 6) {
        setText(*g.doc, "msg", "Nothing to frame.");
        return;
    }
    const double cx = (numberAt(b, 0) + numberAt(b, 3)) / 2, cy = (numberAt(b, 1) + numberAt(b, 4)) / 2, cz = (numberAt(b, 2) + numberAt(b, 5)) / 2;
    const double sx = numberAt(b, 3) - numberAt(b, 0), sy = numberAt(b, 4) - numberAt(b, 1), sz = numberAt(b, 5) - numberAt(b, 2);
    const double radius = 0.5 * std::sqrt(sx * sx + sy * sy + sz * sz);
    const double distance = radius / std::sin(25.0 * kPi / 180.0) * 1.1;
    const double dx = 0.5, dy = 0.35, dz = 0.8;
    const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
    g.view.call("setCameraLookAt", {num(cx + dx / len * distance), num(cy + dy / len * distance), num(cz + dz / len * distance), num(cx), num(cy), num(cz)});
    setText(*g.doc, "msg", "Camera framed on the model.");
    refresh();
}

void resetPlacement() {
    kui::examples::setControlValue(byId("yaw"), "0");
    kui::examples::setControlValue(byId("scale"), "4");
    kui::examples::setControlValue(byId("offset"), "0");
    showValues();
    applyTransform();
    refresh();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Model Loading",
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
    g.baseDir = kui::examples::findRuntimeAsset(std::filesystem::path(kEntryId) / "stylized_tank.glb").parent_path();

    g.view.call("setCameraProjection", {num(50.0), num(0.1), num(300.0)});
    g.view.call("setCameraLookAt", {num(7.0), num(4.5), num(9.0), num(0.0), num(1.5), num(0.3)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    showValues();
    load();

    byId("load")->addEventListener("click", [](kui::Event&) { load(); });
    byId("unload")->addEventListener("click", [](kui::Event&) { unload(); });
    byId("frame")->addEventListener("click", [](kui::Event&) { frameModel(); });
    byId("reset")->addEventListener("click", [](kui::Event&) { resetPlacement(); });
    for (const char* id : {"yaw", "scale", "offset"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { showValues(); applyTransform(); refresh(); });
    }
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
