// 刚体：一个 Bullet 动态盒子（链接着渲染实体）：施加冲量、力、直接设线速度 / 角速度、刹车，看它怎么动。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (7, 3.5, 9) 看 (1.5, 1.5, 0)、夜空、一盏方向光、地面（createPlane 缩放 12，y = 0）、蓝色盒子（createBox，边长 1）。
//   物理     enablePhysics(0, -9.81, 0)；静态平面刚体（形状 3、法线 (0, 1, 0)、y = 0、摩擦 0.5、恢复 0.4）；盒子刚体（形状 0、半边长 0.5、质量 = Mass、摩擦 0.5、恢复 0.4）链接到盒子的渲染实体。
//            固定步长 1/60 秒：运行时每帧一步，暂停（setPhysicsPaused）后 Step / Step x10 用 stepPhysics 精确走 1 / 10 步。
//   操作     Reset body = setRigidbodyTransform 放回 (0, 2, 0) + 线速度 / 角速度清零；Impulse +X = applyImpulse(4, 2.4, 0)，Impulse up = applyImpulse(0, 6, 0)（立刻 Δv = 冲量 / 质量）；
//            Force +X = applyForce(60, 0, 0)（只作用于下一步：Δv = 力 x 1/60 / 质量）；Velocity +Z = setLinearVelocity(0, 3.2, 3.5)；Spin = setAngularVelocity(0, 6, 0)；
//            Brake = 线速度与角速度清零。Mass（1 / 2 / 4 kg）改了要销毁并重建刚体（再 linkRigidbody），重建后回到 Reset 的位置。
//   读数     全部向扩展现读：Position / Velocity / Rotation = getRigidbodyPosition / getLinearVelocity / getRigidbodyRotation（两位小数），Speed 由读回的速度算出，Height 是读回位置的 y。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/11_physics_rigid_body";

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t body = 0, box = 0;
    bool running = true;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double selectedMass() { return std::atof(kui::examples::controlValue(byId("mass")).c_str()); }

// 两位小数、没有 "-0.00"：先四舍五入到两位，-0 并成 +0。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

void refresh() {
    const auto pos = g.view.call("getRigidbodyPosition", {integer(g.body)}, 3);
    const auto vel = g.view.call("getLinearVelocity", {integer(g.body)}, 3);
    const auto rot = g.view.call("getRigidbodyRotation", {integer(g.body)}, 4);
    if (pos.size() >= 3) {
        setText(*g.doc, "posInfo", format("%.2f, %.2f, %.2f", clean2(numberAt(pos, 0)), clean2(numberAt(pos, 1)), clean2(numberAt(pos, 2))));
        setText(*g.doc, "height", format("%.2f", clean2(numberAt(pos, 1))));
    }
    if (vel.size() >= 3) {
        setText(*g.doc, "velInfo", format("%.2f, %.2f, %.2f", clean2(numberAt(vel, 0)), clean2(numberAt(vel, 1)), clean2(numberAt(vel, 2))));
        const double vx = numberAt(vel, 0), vy = numberAt(vel, 1), vz = numberAt(vel, 2);
        setText(*g.doc, "speed", format("%.2f", std::sqrt(vx * vx + vy * vy + vz * vz)));
    }
    if (rot.size() >= 4) {
        setText(*g.doc, "rotInfo", format("%.2f %.2f %.2f %.2f", clean2(numberAt(rot, 0)), clean2(numberAt(rot, 1)), clean2(numberAt(rot, 2)), clean2(numberAt(rot, 3))));
    }
    setText(*g.doc, "massVal", format("%.0f kg", selectedMass()));
}

void resetBody() {
    g.view.call("setRigidbodyTransform", {integer(g.body), num(0.0), num(2.0), num(0.0), num(0.0), num(0.0), num(0.0), num(1.0), num(1.0), num(1.0), num(1.0)});
    g.view.call("setLinearVelocity", {integer(g.body), num(0.0), num(0.0), num(0.0)});
    g.view.call("setAngularVelocity", {integer(g.body), num(0.0), num(0.0), num(0.0)});
}

// 按当前 Mass 重建刚体（质量是创建参数），放回起点。
void makeBody() {
    if (g.body) g.view.call("destroyRigidbody", {integer(g.body)});
    g.body = g.view.id("createRigidbody", {integer(0), num(selectedMass()), num(0.0), num(2.0), num(0.0), num(0.5), num(0.5), num(0.5), num(0.5), num(0.4)});
    g.view.call("linkRigidbody", {integer(g.body), integer(g.box)});
    resetBody();
}

void setRunning(bool running) {
    g.running = running;
    g.view.call("setPhysicsPaused", {flag(!running)});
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
        .title  = "KUI — Rigid Body",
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

    g.view.call("setCameraProjection", {num(55.0), num(0.1), num(300.0)});
    g.view.call("setCameraLookAt", {num(7.0), num(3.5), num(9.0), num(1.5), num(1.5), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.16), num(0.20), num(0.30)});
    setTransform(g.view, ground, 0.0, 0.0, 0.0, identity, 12.0, 12.0, 12.0);
    g.box = g.view.id("createBox", {num(0.18), num(0.55), num(0.95)});
    g.view.call("enablePhysics", {num(0.0), num(-9.81), num(0.0)});
    g.view.call("createRigidbody", {integer(3), num(0.0), num(0.0), num(0.0), num(0.0), num(0.0), num(1.0), num(0.0), num(0.5), num(0.4)});
    makeBody();
    refresh();

    byId("toggle")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) { g.view.call("stepPhysics", {integer(1)}, 1); refresh(); });
    byId("step10")->addEventListener("click", [](kui::Event&) { g.view.call("stepPhysics", {integer(10)}, 1); refresh(); });
    byId("reset")->addEventListener("click", [](kui::Event&) { resetBody(); refresh(); });
    byId("brake")->addEventListener("click", [](kui::Event&) {
        g.view.call("setLinearVelocity", {integer(g.body), num(0.0), num(0.0), num(0.0)});
        g.view.call("setAngularVelocity", {integer(g.body), num(0.0), num(0.0), num(0.0)});
        refresh();
    });
    byId("impulseX")->addEventListener("click", [](kui::Event&) { g.view.call("applyImpulse", {integer(g.body), num(4.0), num(2.4), num(0.0)}); refresh(); });
    byId("impulseUp")->addEventListener("click", [](kui::Event&) { g.view.call("applyImpulse", {integer(g.body), num(0.0), num(6.0), num(0.0)}); refresh(); });
    byId("forceX")->addEventListener("click", [](kui::Event&) { g.view.call("applyForce", {integer(g.body), num(60.0), num(0.0), num(0.0)}); refresh(); });
    byId("velocityZ")->addEventListener("click", [](kui::Event&) { g.view.call("setLinearVelocity", {integer(g.body), num(0.0), num(3.2), num(3.5)}); refresh(); });
    byId("spin")->addEventListener("click", [](kui::Event&) { g.view.call("setAngularVelocity", {integer(g.body), num(0.0), num(6.0), num(0.0)}); refresh(); });
    byId("mass")->addEventListener("change", [](kui::Event&) { makeBody(); refresh(); });
    kui::Platform::setInterval([]() { refresh(); }, 33);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText(*g.doc, "themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
