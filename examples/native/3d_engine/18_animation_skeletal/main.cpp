// 骨骼动画（蒙皮）：一根带 5 个关节的蒙皮圆管（createSkinnedTube），关节层级驱动网格顶点。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 1.2, 9.5) 看 (0, 0.4, 0)、夜空、一盏方向光、地面（createPlane 缩放 14，y = -1.6）、蒙皮管（5 个关节、每段 6 圈、长 4、半径 0.35，橙色，立在地面上：实体位置 (0, -1.6, 0)）。
//            关节 k（k = 0..4）在 y = 0.8 x k 处，关节 k 的父关节是 k-1；管子沿 +Y 站直时关节间隔 0.8。
//   动画     第 k 个关节（k = 1..4）的角度 = Bias + Amplitude x sin(2π x Frequency x t - k x Lag)（度；t = 帧数 / 60 秒），每一帧用 setJointTransform 把它写成「平移 (0, 0.8, 0) + 绕 Z 转这个角度」的局部变换
//            （setJointTransform 是替换不是叠加，所以每次都带上平移）。关节 0 不动。
//   预设     Straight（偏置 0、振幅 0）/ Curl（偏置 30 度、振幅 0）/ Wave（偏置 0、振幅 30 度）只是把滑块一次摆好。
//   帧循环   宿主自己掌管：Run / Pause 决定是否继续推帧（每帧 t 加 1/60 秒），Step / Step x10 精确走 1 / 10 帧，Reset 回到第 0 帧并让控件回到初始值；改滑块立刻重新摆一次姿势。
//   读数     全部向扩展现读：标签「skinned · 5 joints」= getEntityKind + getJointCount，Joint 1～4 = getJointWorldPosition（世界位置，含整根管子的位置和关节层级一路累乘的结果），Frames 是宿主推过的帧数与时间。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/18_animation_skeletal";
constexpr double kPi = 3.14159265358979323846;
constexpr double kDt = 1.0 / 60.0;
constexpr int kJoints = 5;
constexpr double kLength = 4.0;
constexpr double kSpacing = kLength / kJoints;

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t tube = 0;
    long frames = 0;
    bool running = true;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 两位小数、没有 "-0.00"。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

// 滑块值 -> 物理量：Bias = 值 x 10 度，Amplitude = 值 x 10 度，Frequency = 值 x 0.25 Hz，Lag = 值 x 15 度。
double biasDeg() { return sliderValue("bias") * 10.0; }
double ampDeg() { return sliderValue("amp") * 10.0; }
double freqHz() { return sliderValue("freq") * 0.25; }
double lagDeg() { return sliderValue("lag") * 15.0; }

void showValues() {
    setText(*g.doc, "biasVal", format("%.0f°", biasDeg()));
    setText(*g.doc, "ampVal", format("%.0f°", ampDeg()));
    setText(*g.doc, "freqVal", format("%.2f Hz", freqHz()));
    setText(*g.doc, "lagVal", format("%.0f°", lagDeg()));
}

// 按当前帧数与滑块把关节 1..4 摆好。
void applyPose() {
    const double t = g.frames * kDt;
    for (int k = 1; k < kJoints; ++k) {
        const double deg = biasDeg() + ampDeg() * std::sin(2.0 * kPi * freqHz() * t - k * lagDeg() * kPi / 180.0);
        const double half = deg * kPi / 180.0 * 0.5;
        g.view.call("setJointTransform", {integer(g.tube), integer(k), num(0.0), num(kSpacing), num(0.0), num(0.0), num(0.0), num(std::sin(half)), num(std::cos(half))});
    }
}

void refresh() {
    setText(*g.doc, "framesInfo", format("%ld · %.2f s", g.frames, g.frames * kDt));
    const std::string kind = stringAt(g.view.call("getEntityKind", {integer(g.tube)}, 1), 0);
    setText(*g.doc, "skinInfo", format("%s · %d joints", kind.c_str(), static_cast<int>(intAt(g.view.call("getJointCount", {integer(g.tube)}, 1), 0))));
    for (int k = 1; k < kJoints; ++k) {
        const auto p = g.view.call("getJointWorldPosition", {integer(g.tube), integer(k)}, 3);
        if (p.size() >= 3) setText(*g.doc, ("j" + std::to_string(k) + "Info").c_str(), format("x %.2f · y %.2f", clean2(numberAt(p, 0)), clean2(numberAt(p, 1))));
    }
}

void stepFrame() {
    ++g.frames;
    applyPose();
}

void setRunning(bool running) {
    g.running = running;
    setText(*g.doc, "toggle", running ? "Pause" : "Play");
    setText(*g.doc, "state", running ? "Running" : "Paused");
    byId("state")->setClassName(running ? "kx-tag kx-tag-success" : "kx-tag kx-tag-warning");
    for (const char* id : {"step", "step10"}) {
        if (running) byId(id)->setAttribute("disabled", ""); else byId(id)->removeAttribute("disabled");
    }
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Skeletal Animation",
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
        byId("state")->setClassName("kx-tag kx-tag-danger");
        setText(*doc, "state", "Not loaded");
        return kui::Platform::run();
    }

    g.view.call("setCameraProjection", {num(50.0), num(0.1), num(300.0)});
    g.view.call("setCameraLookAt", {num(0.0), num(1.2), num(9.5), num(0.0), num(0.4), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.16), num(0.20), num(0.30)});
    setTransform(g.view, ground, 0.0, -1.6, 0.0, identity, 14.0, 14.0, 14.0);
    g.tube = g.view.id("createSkinnedTube", {integer(kJoints), integer(6), num(kLength), num(0.35), num(0.98), num(0.58), num(0.16)});
    setTransform(g.view, g.tube, 0.0, -1.6, 0.0, identity, 1.0, 1.0, 1.0);
    showValues();
    applyPose();
    refresh();

    byId("toggle")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) { stepFrame(); refresh(); });
    byId("step10")->addEventListener("click", [](kui::Event&) { for (int i = 0; i < 10; ++i) stepFrame(); refresh(); });
    byId("reset")->addEventListener("click", [](kui::Event&) {
        g.frames = 0;
        kui::examples::setControlValue(byId("bias"), "0");
        kui::examples::setControlValue(byId("amp"), "3");
        kui::examples::setControlValue(byId("freq"), "4");
        kui::examples::setControlValue(byId("lag"), "2");
        showValues();
        applyPose();
        refresh();
    });
    // 三个预设只是把四个滑块一次摆好：Straight = 偏置 0、振幅 0（站直），Curl = 偏置 30 度、振幅 0（每个关节都弯 30 度，卷起来），Wave = 回到初始的行波。
    const auto preset = [](const char* bias, const char* amp) {
        kui::examples::setControlValue(byId("bias"), bias);
        kui::examples::setControlValue(byId("amp"), amp);
        showValues();
        applyPose();
        refresh();
    };
    byId("presetStraight")->addEventListener("click", [preset](kui::Event&) { preset("0", "0"); });
    byId("presetCurl")->addEventListener("click", [preset](kui::Event&) { preset("3", "0"); });
    byId("presetWave")->addEventListener("click", [preset](kui::Event&) { preset("0", "3"); });
    for (const char* id : {"bias", "amp", "freq", "lag"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { showValues(); applyPose(); refresh(); });
    }
    kui::Platform::setInterval([]() { if (g.running) stepFrame(); }, 16);
    kui::Platform::setInterval([]() { refresh(); }, 100);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText(*g.doc, "themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
