// GPU 实例化：同一片「列 x 行」个盒子两种画法对照（一个实例批 / 每个盒子一个实体），宿主逐帧给每个盒子写同一份波浪高度。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 5, 6.5) 看 (0, -0.4, 0)，竖直视角 45°；暗色天空、一盏方向光（关掉阴影，两种画法的画面才逐像素可比）、灰色地面（createBox 缩放 (8, 0.1, 8)，顶面 y = -0.9）。
//   盒子     第 k 个盒子（k = 行 x 列数 + 列）放在 x = (列 - (列数 - 1) / 2) x Spacing、z = (行 - (行数 - 1) / 2) x Spacing，缩放 0.42（单位盒，边长 0.42），不旋转；
//            高度 y = Amplitude x sin(2π x 0.5 Hz x t - 0.8 x (列 + 行))，t = 帧号 / 60 秒。
//            One instanced batch：createInstancedBoxes(列数, 行数, Spacing, 蓝) 建一个实例批（批实体在原点），每一帧对每个实例 setInstanceTransform（实例相对批实体的局部变换）；
//            Separate boxes：每个盒子 createBox 一个实体，每一帧对每个实体 setEntityTransform（世界变换，数值与批模式的局部变换相同），所以两种画法画面相同、渲染实体数不同。
//            Columns / Rows / Spacing / Draw as 任何一项变了就销毁旧的、按新参数重建，再写一次当前帧的高度。
//   帧循环   归宿主：16 毫秒的定时器，Play 时每一拍帧号加 1；Step / Step x10 精确走 1 / 10 帧；Reset 回到第 0 帧、暂停、控件回到初始。
//   读数     全部向扩展现读：Batch = getEntityKind + getInstanceInfo 的实例数与设备上限（独立模式写实体个数）；Bounds = 批的 getEntityBounds（独立模式是各盒子 getEntityBounds 的并集）的宽 / 深 / 高度范围；
//            Heights = 第一个与最后一个盒子的 y（批模式 getInstanceTransform，独立模式 getEntityTransform）；Renderables = getSceneStats 的渲染实体数；Boxes = 列数 x 行数；Wave frame 是宿主推过的帧数。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/22_instancing";
constexpr double kPi = 3.14159265358979323846;
constexpr double kScale = 0.42;
constexpr double kColour[3] = {0.25, 0.55, 0.95};

struct State {
    kui::Document* doc = nullptr;
    View view;
    bool batchMode = true;
    std::int64_t batch = 0;              // 批模式：实例批实体
    std::vector<std::int64_t> boxes;     // 独立模式：每个盒子一个实体
    int cols = 8, rows = 8;
    double spacing = 0.7;
    int frame = 0;
    bool running = true;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 滑块值 -> 物理量：Spacing = 值 x 0.1 米，Amplitude = 值 x 0.1 米。
double amplitude() { return sliderValue("amp") * 0.1; }

double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

void showValues() {
    setText(*g.doc, "colsVal", std::to_string(static_cast<int>(sliderValue("cols"))));
    setText(*g.doc, "rowsVal", std::to_string(static_cast<int>(sliderValue("rows"))));
    setText(*g.doc, "spacingVal", format("%.2f m", sliderValue("spacing") * 0.1));
    setText(*g.doc, "ampVal", format("%.2f m", amplitude()));
}

// 第 k 个盒子当前帧的位置。
void boxPosition(int k, double out[3]) {
    const int col = k % g.cols, row = k / g.cols;
    const double t = g.frame / 60.0;
    out[0] = (col - (g.cols - 1) / 2.0) * g.spacing;
    out[1] = amplitude() * std::sin(2.0 * kPi * 0.5 * t - 0.8 * (col + row));
    out[2] = (row - (g.rows - 1) / 2.0) * g.spacing;
}

void applyWave() {
    const int n = g.cols * g.rows;
    for (int k = 0; k < n; ++k) {
        double p[3];
        boxPosition(k, p);
        std::vector<kui::ExtensionValue> args = {num(p[0]), num(p[1]), num(p[2]), num(0.0), num(0.0), num(0.0), num(1.0), num(kScale), num(kScale), num(kScale)};
        if (g.batchMode) {
            if (!g.batch) return;
            args.insert(args.begin(), {integer(g.batch), integer(k)});
            g.view.call("setInstanceTransform", args, 1);
        } else if (k < static_cast<int>(g.boxes.size())) {
            args.insert(args.begin(), integer(g.boxes[k]));
            g.view.call("setEntityTransform", args, 1);
        }
    }
}

void destroyAll() {
    if (g.batch) g.view.call("destroyEntity", {integer(g.batch)});
    g.batch = 0;
    for (auto id : g.boxes) g.view.call("destroyEntity", {integer(id)});
    g.boxes.clear();
}

void rebuild() {
    destroyAll();
    g.batchMode = kui::examples::controlValue(byId("mode")) == "batch";
    g.cols = static_cast<int>(sliderValue("cols"));
    g.rows = static_cast<int>(sliderValue("rows"));
    g.spacing = sliderValue("spacing") * 0.1;
    if (g.batchMode) {
        g.batch = g.view.id("createInstancedBoxes", {integer(g.cols), integer(g.rows), num(g.spacing), num(kColour[0]), num(kColour[1]), num(kColour[2])});
    } else {
        for (int k = 0; k < g.cols * g.rows; ++k) g.boxes.push_back(g.view.id("createBox", {num(kColour[0]), num(kColour[1]), num(kColour[2])}));
    }
    applyWave();
}

void refresh() {
    const int n = g.cols * g.rows;
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "boxes", std::to_string(n));
    setText(*g.doc, "renderables", std::to_string(intAt(stats, 0)));
    setText(*g.doc, "frame", std::to_string(g.frame));
    double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
    double first = 0.0, last = 0.0;
    if (g.batchMode) {
        if (!g.batch) {
            setText(*g.doc, "batchInfo", "createInstancedBoxes refused this size");
            return;
        }
        const auto kind = g.view.call("getEntityKind", {integer(g.batch)}, 1);
        const auto info = g.view.call("getInstanceInfo", {integer(g.batch)}, 2);
        setText(*g.doc, "batchInfo", format("%s · %d instances · limit %d", stringAt(kind, 0).c_str(), static_cast<int>(intAt(info, 0)), static_cast<int>(intAt(info, 1))));
        const auto b = g.view.call("getEntityBounds", {integer(g.batch)}, 6);
        for (int i = 0; i < 3; ++i) {
            lo[i] = numberAt(b, i);
            hi[i] = numberAt(b, i + 3);
        }
        first = numberAt(g.view.call("getInstanceTransform", {integer(g.batch), integer(0)}, 10), 1);
        last = numberAt(g.view.call("getInstanceTransform", {integer(g.batch), integer(n - 1)}, 10), 1);
    } else {
        setText(*g.doc, "batchInfo", format("separate · %d box entities", static_cast<int>(g.boxes.size())));
        for (std::size_t k = 0; k < g.boxes.size(); ++k) {
            const auto b = g.view.call("getEntityBounds", {integer(g.boxes[k])}, 6);
            for (int i = 0; i < 3; ++i) {
                lo[i] = k == 0 ? numberAt(b, i) : std::min(lo[i], numberAt(b, i));
                hi[i] = k == 0 ? numberAt(b, i + 3) : std::max(hi[i], numberAt(b, i + 3));
            }
        }
        if (!g.boxes.empty()) {
            first = numberAt(g.view.call("getEntityTransform", {integer(g.boxes.front())}, 10), 1);
            last = numberAt(g.view.call("getEntityTransform", {integer(g.boxes.back())}, 10), 1);
        }
    }
    setText(*g.doc, "boundsInfo", format("w %.2f · d %.2f · y %.2f to %.2f", hi[0] - lo[0], hi[2] - lo[2], clean2(lo[1]), clean2(hi[1])));
    setText(*g.doc, "heightInfo", format("#0 y %.2f · #%d y %.2f", clean2(first), n - 1, clean2(last)));
}

void setRunning(bool running) {
    g.running = running;
    setText(*g.doc, "play", running ? "Pause" : "Play");
}

void advance(int frames) {
    g.frame += frames;
    applyWave();
    refresh();
}

void reset() {
    kui::examples::setControlValue(byId("mode"), "batch");
    kui::examples::setControlValue(byId("cols"), "8");
    kui::examples::setControlValue(byId("rows"), "8");
    kui::examples::setControlValue(byId("spacing"), "7");
    kui::examples::setControlValue(byId("amp"), "3");
    g.frame = 0;
    setRunning(false);
    showValues();
    rebuild();
    refresh();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Instancing",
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
    g.view.call("setCameraLookAt", {num(0.0), num(5.0), num(6.5), num(0.0), num(-0.4), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.04), num(0.06), num(0.11)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.96), num(0.9), num(80000.0), num(-0.4), num(-1.0), num(-0.5)});
    g.view.call("setShadowsEnabled", {flag(false)});
    const auto ground = g.view.id("createBox", {num(0.30), num(0.32), num(0.36)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, ground, 0.0, -0.95, 0.0, identity, 8.0, 0.1, 8.0);
    showValues();
    rebuild();
    setRunning(true);
    refresh();

    byId("mode")->addEventListener("change", [](kui::Event&) { rebuild(); refresh(); });
    for (const char* id : {"cols", "rows", "spacing"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { showValues(); rebuild(); refresh(); });
    }
    byId("amp")->addEventListener("input", [](kui::Event&) { showValues(); applyWave(); refresh(); });
    byId("play")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step1")->addEventListener("click", [](kui::Event&) { advance(1); });
    byId("step10")->addEventListener("click", [](kui::Event&) { advance(10); });
    byId("reset")->addEventListener("click", [](kui::Event&) { reset(); });
    kui::Platform::setInterval([]() {
        if (g.running) advance(1);
    }, 16);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText(*g.doc, "themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
