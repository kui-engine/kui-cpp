// ECS 组件：行为由「实体带了哪些组件、组件里的数据是什么」决定。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 2.4, 9) 看 (0, 0.8, 0)、夜空、一盏方向光、地面（createPlane 缩放 14，y = -1）。两个 ECS 实体：木箱（盒子，Transform (0, 1.2, 0) + Renderable，开局再挂 Spin：绕 Y 1.5 rad/s）
//            与落球（球，Transform (4.4, 3.5, 0) + Renderable + RigidBody，绑定一个 Bullet 球，落到 y = -1 的静态平面上）。
//   组件     勾选 = ecsAddComponent / ecsRemoveComponent，改滑块 / 下拉 = 用新数据覆盖同名组件（Spin 的轴与角速度、Bob 的振幅与频率、Velocity 的 x 速度，边界 ±3）；
//            落球的 RigidBody 勾选是挂 / 摘组件（摘掉后刚体还在，只是 PhysicsSync 不再把它的位姿写进 Transform），Drop again 把刚体放回 y = 3.5 并清零速度。
//   帧循环   宿主自己掌管：Bullet 一直暂停（setPhysicsPaused），每一帧先 stepPhysics(1) 再 ecsStep(1/60)；Pause 后 Step / Step x10 精确走 1 / 10 帧；Reset 销毁两个 ECS 实体（连带销毁绑定的渲染实体与刚体）后重建，控件回到初始值。
//   读数     全部向扩展现读：Crate = ecsHasComponent 逐个问出来的组件名，Transform / Spin / Bob / Velocity = ecsGetComponent 读回的组件数据，
//            Ball（页面右侧 Ball 卡片里）= Transform 里的高度与刚体真实高度（getRigidbodyPosition）的对比。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/15_ecs_components";
constexpr double kDt = 1.0 / 60.0;
constexpr double kCrateY = 1.2;

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t crate = 0, crateRender = 0, ball = 0, ballRender = 0, body = 0;
    long frames = 0;
    bool running = true;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }
bool checked(const char* id) { return kui::examples::controlChecked(byId(id)); }

// 两位小数、没有 "-0.00"。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

bool hasComp(std::int64_t entity, const char* name) {
    const auto values = g.view.call("ecsHasComponent", {integer(entity), text(name)}, 1);
    return !values.empty() && values[0].boolValue;
}

// 控件值 -> 组件数据：Spin 角速度 = 滑块 x 0.5，Bob 振幅 = x 0.1、频率 = x 0.25，Velocity = x 0.5。
double spinSpeed() { return sliderValue("spinSpeed") * 0.5; }
double bobAmp() { return sliderValue("bobAmp") * 0.1; }
double bobFreq() { return sliderValue("bobFreq") * 0.25; }
double velX() { return sliderValue("velX") * 0.5; }

void applySpin() {
    const std::string axis = kui::examples::controlValue(byId("spinAxis"));
    g.view.call("ecsAddComponent", {integer(g.crate), text("Spin"), num(axis == "x" ? 1.0 : 0.0), num(axis == "y" ? 1.0 : 0.0), num(axis == "z" ? 1.0 : 0.0), num(spinSpeed())});
}
void applyBob() { g.view.call("ecsAddComponent", {integer(g.crate), text("Bob"), num(bobAmp()), num(bobFreq()), num(kCrateY)}); }
void applyVel() { g.view.call("ecsAddComponent", {integer(g.crate), text("Velocity"), num(velX()), num(0.0), num(0.0), num(3.0)}); }

void showValues() {
    setText(*g.doc, "spinSpeedVal", format("%.1f r/s", spinSpeed()));
    setText(*g.doc, "bobAmpVal", format("%.1f m", bobAmp()));
    setText(*g.doc, "bobFreqVal", format("%.2f Hz", bobFreq()));
    setText(*g.doc, "velXVal", format("%.1f m/s", velX()));
}

void build() {
    g.crateRender = g.view.id("createBox", {num(0.98), num(0.58), num(0.16)});
    g.crate = g.view.id("ecsCreateEntity", {text("crate")});
    g.view.call("ecsAddComponent", {integer(g.crate), text("Transform"), num(0.0), num(kCrateY), num(0.0), num(0.0), num(0.0), num(0.0), num(1.0), num(1.0), num(1.0), num(1.0)});
    g.view.call("ecsAddComponent", {integer(g.crate), text("Renderable"), integer(g.crateRender)});
    g.ballRender = g.view.id("createSphere", {num(0.92), num(0.24), num(0.20)});
    g.body = g.view.id("createRigidbody", {integer(1), num(1.0), num(4.4), num(3.5), num(0.0), num(0.5), num(0.5), num(0.5), num(0.5), num(0.5)});
    g.ball = g.view.id("ecsCreateEntity", {text("ball")});
    g.view.call("ecsAddComponent", {integer(g.ball), text("Transform"), num(4.4), num(3.5), num(0.0), num(0.0), num(0.0), num(0.0), num(1.0), num(1.0), num(1.0), num(1.0)});
    g.view.call("ecsAddComponent", {integer(g.ball), text("Renderable"), integer(g.ballRender)});
    g.view.call("ecsAddComponent", {integer(g.ball), text("RigidBody"), integer(g.body)});
    if (checked("chkSpin")) applySpin();
    if (checked("chkBob")) applyBob();
    if (checked("chkVel")) applyVel();
    if (!checked("chkBody")) g.view.call("ecsRemoveComponent", {integer(g.ball), text("RigidBody")}, 1);
    g.view.call("ecsStep", {num(0.0)}, 1);  // 开局把渲染实体放到 Transform 的位置上（dt = 0，不算一帧）
}

void stepFrame() {
    g.view.call("stepPhysics", {integer(1)}, 1);
    g.view.call("ecsStep", {num(kDt)}, 1);
    ++g.frames;
}

void refresh() {
    std::string comps;
    for (const char* name : {"Transform", "Renderable", "Spin", "Bob", "Velocity"}) {
        if (hasComp(g.crate, name)) comps += (comps.empty() ? "" : " ") + std::string(name);
    }
    setText(*g.doc, "compInfo", comps.empty() ? "(none)" : comps);

    const auto t = g.view.call("ecsGetComponent", {integer(g.crate), text("Transform")}, 10);
    if (t.size() >= 7) {
        setText(*g.doc, "posInfo", format("x %.2f · y %.2f · q %.2f, %.2f, %.2f, %.2f", clean2(numberAt(t, 0)), clean2(numberAt(t, 1)), clean2(numberAt(t, 3)), clean2(numberAt(t, 4)),
                                          clean2(numberAt(t, 5)), clean2(numberAt(t, 6))));
    } else {
        setText(*g.doc, "posInfo", "none");
    }
    const auto spin = g.view.call("ecsGetComponent", {integer(g.crate), text("Spin")}, 4);
    setText(*g.doc, "spinInfo", spin.size() >= 4 ? format("axis (%.0f, %.0f, %.0f) · %.2f rad/s", numberAt(spin, 0), numberAt(spin, 1), numberAt(spin, 2), clean2(numberAt(spin, 3))) : std::string("none"));
    const auto bob = g.view.call("ecsGetComponent", {integer(g.crate), text("Bob")}, 4);
    setText(*g.doc, "bobInfo", bob.size() >= 4 ? format("A %.2f · f %.2f Hz · t %.2f s", clean2(numberAt(bob, 0)), clean2(numberAt(bob, 1)), clean2(numberAt(bob, 3))) : std::string("none"));
    const auto vel = g.view.call("ecsGetComponent", {integer(g.crate), text("Velocity")}, 4);
    setText(*g.doc, "velInfo", vel.size() >= 4 ? format("v (%.2f, %.2f, %.2f) · bounds %.1f", clean2(numberAt(vel, 0)), clean2(numberAt(vel, 1)), clean2(numberAt(vel, 2)), numberAt(vel, 3)) : std::string("none"));

    const auto ballT = g.view.call("ecsGetComponent", {integer(g.ball), text("Transform")}, 10);
    const auto body = g.view.call("getRigidbodyPosition", {integer(g.body)}, 3);
    if (ballT.size() >= 3 && body.size() >= 3) {
        setText(*g.doc, "ballInfo", format("Transform y %.2f · body y %.2f", clean2(numberAt(ballT, 1)), clean2(numberAt(body, 1))));
    }
}

void clearWorld() {
    g.view.call("ecsDestroyEntity", {integer(g.crate)}, 1);  // 连带销毁绑定的渲染实体
    g.view.call("ecsDestroyEntity", {integer(g.ball)}, 1);   // 连带销毁渲染实体与刚体
    g.crate = g.ball = g.body = 0;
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

// 控件回到初始值：只挂 Spin（绕 Y 1.5 rad/s），Bob 0.5 m / 1 Hz、Velocity 1 m/s 备好但没挂，落球挂着 RigidBody。
void resetControls() {
    kui::examples::setControlChecked(byId("chkSpin"), true);
    kui::examples::setControlChecked(byId("chkBob"), false);
    kui::examples::setControlChecked(byId("chkVel"), false);
    kui::examples::setControlChecked(byId("chkBody"), true);
    kui::examples::setControlValue(byId("spinAxis"), "y");
    kui::examples::setControlValue(byId("spinSpeed"), "3");
    kui::examples::setControlValue(byId("bobAmp"), "5");
    kui::examples::setControlValue(byId("bobFreq"), "4");
    kui::examples::setControlValue(byId("velX"), "2");
    showValues();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — ECS Components",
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
    g.view.call("setCameraLookAt", {num(0.0), num(2.4), num(9.0), num(0.0), num(0.8), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.16), num(0.20), num(0.30)});
    setTransform(g.view, ground, 0.0, -1.0, 0.0, identity, 14.0, 14.0, 14.0);
    g.view.call("enablePhysics", {num(0.0), num(-9.81), num(0.0)});
    g.view.call("setPhysicsPaused", {flag(true)});  // 帧循环归宿主：每帧 stepPhysics(1)
    g.view.call("createRigidbody", {integer(3), num(0.0), num(0.0), num(-1.0), num(0.0), num(0.0), num(1.0), num(0.0), num(0.5), num(0.5)});
    build();
    showValues();
    refresh();

    byId("toggle")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) { stepFrame(); refresh(); });
    byId("step10")->addEventListener("click", [](kui::Event&) { for (int i = 0; i < 10; ++i) stepFrame(); refresh(); });
    byId("reset")->addEventListener("click", [](kui::Event&) {
        clearWorld();
        g.frames = 0;
        resetControls();
        build();
        refresh();
    });
    byId("chkSpin")->addEventListener("change", [](kui::Event&) {
        if (checked("chkSpin")) applySpin(); else g.view.call("ecsRemoveComponent", {integer(g.crate), text("Spin")}, 1);
        refresh();
    });
    byId("chkBob")->addEventListener("change", [](kui::Event&) {
        if (checked("chkBob")) applyBob(); else g.view.call("ecsRemoveComponent", {integer(g.crate), text("Bob")}, 1);
        refresh();
    });
    byId("chkVel")->addEventListener("change", [](kui::Event&) {
        if (checked("chkVel")) applyVel(); else g.view.call("ecsRemoveComponent", {integer(g.crate), text("Velocity")}, 1);
        refresh();
    });
    byId("chkBody")->addEventListener("change", [](kui::Event&) {
        if (checked("chkBody")) g.view.call("ecsAddComponent", {integer(g.ball), text("RigidBody"), integer(g.body)});
        else g.view.call("ecsRemoveComponent", {integer(g.ball), text("RigidBody")}, 1);
        refresh();
    });
    // 改滑块 / 下拉：已经挂着的组件用新数据覆盖，没挂的只更新备用值。
    byId("spinAxis")->addEventListener("change", [](kui::Event&) { if (checked("chkSpin")) applySpin(); refresh(); });
    byId("spinSpeed")->addEventListener("input", [](kui::Event&) { showValues(); if (checked("chkSpin")) applySpin(); refresh(); });
    byId("bobAmp")->addEventListener("input", [](kui::Event&) { showValues(); if (checked("chkBob")) applyBob(); refresh(); });
    byId("bobFreq")->addEventListener("input", [](kui::Event&) { showValues(); if (checked("chkBob")) applyBob(); refresh(); });
    byId("velX")->addEventListener("input", [](kui::Event&) { showValues(); if (checked("chkVel")) applyVel(); refresh(); });
    byId("drop")->addEventListener("click", [](kui::Event&) {
        g.view.call("setRigidbodyTransform", {integer(g.body), num(4.4), num(3.5), num(0.0), num(0.0), num(0.0), num(0.0), num(1.0), num(1.0), num(1.0), num(1.0)});
        g.view.call("setLinearVelocity", {integer(g.body), num(0.0), num(0.0), num(0.0)});
        g.view.call("setAngularVelocity", {integer(g.body), num(0.0), num(0.0), num(0.0)});
        refresh();
    });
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
