// 碰撞：失重环境里两个球迎面相撞（Bullet）。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 2.5, 9) 看 (0, 0, 0)、夜空、一盏方向光、地面作参照（createPlane 缩放 14，y = -1，不参与物理）、橙色球 A 与蓝色球 B（createSphere）。
//   物理     enablePhysics(0, 0, 0)（失重）；球 A：质量 1、半径 0.5、起点 (-3, 0, 0)、线速度 (+Speed, 0, 0)、摩擦 0、恢复系数 = Bounce 选的 e；
//            球 B：质量 = Ball B 选的（1 或 3 kg）、半径 0.5（质量 1）/ 0.72（质量 3，体积是 3 倍）、起点 (3, 0, 0)、线速度 (-Speed, 0, 0)、摩擦 0、恢复系数 1。
//            Bullet 取两个物体恢复系数的乘积，所以碰撞的恢复系数 = e。两个球都链接各自的渲染实体（linkRigidbody，Reset 时按半径设渲染缩放 = 直径）。
//            固定步长 1/60 秒：运行时每帧一步，暂停（setPhysicsPaused）后 Step / Step x10 用 stepPhysics 精确走 1 / 10 步。Bounce / Ball B 改了要销毁并重建两个刚体。
//   读数     全部向扩展现读：Ball A / Ball B = getRigidbodyPosition 的 x 与 getLinearVelocity 的 x，Collisions / Contacts = getPhysicsStats（累计碰撞次数、接触流形数、刚体数），
//            Momentum = m_A v_A + m_B v_B、Energy = 1/2 m_A |v_A|^2 + 1/2 m_B |v_B|^2，由读回的速度算出（动量总守恒；动能只在 e = 1 时守恒）。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/12_physics_collision";

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t entityA = 0, entityB = 0, bodyA = 0, bodyB = 0;
    bool running = true;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }
double selectedValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 两位小数、没有 "-0.00"：先四舍五入到两位，-0 并成 +0。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

double massB() { return selectedValue("mass"); }
double radiusB() { return massB() > 1.5 ? 0.72 : 0.5; }

void refresh() {
    const auto posA = g.view.call("getRigidbodyPosition", {integer(g.bodyA)}, 3);
    const auto posB = g.view.call("getRigidbodyPosition", {integer(g.bodyB)}, 3);
    const auto velA = g.view.call("getLinearVelocity", {integer(g.bodyA)}, 3);
    const auto velB = g.view.call("getLinearVelocity", {integer(g.bodyB)}, 3);
    const auto stats = g.view.call("getPhysicsStats", {}, 4);
    if (posA.size() >= 3 && velA.size() >= 3) {
        setText(*g.doc, "aInfo", format("x %.2f · vx %.2f", clean2(numberAt(posA, 0)), clean2(numberAt(velA, 0))));
    }
    if (posB.size() >= 3 && velB.size() >= 3) {
        setText(*g.doc, "bInfo", format("x %.2f · vx %.2f", clean2(numberAt(posB, 0)), clean2(numberAt(velB, 0))));
    }
    if (velA.size() >= 3 && velB.size() >= 3) {
        const double mB = massB();
        const double ax = numberAt(velA, 0), ay = numberAt(velA, 1), az = numberAt(velA, 2);
        const double bx = numberAt(velB, 0), by = numberAt(velB, 1), bz = numberAt(velB, 2);
        setText(*g.doc, "momentum", format("%.2f", clean2(1.0 * ax + mB * bx)));
        setText(*g.doc, "energy", format("%.2f", clean2(0.5 * (ax * ax + ay * ay + az * az) + 0.5 * mB * (bx * bx + by * by + bz * bz))));
    }
    if (stats.size() >= 3) {
        setText(*g.doc, "collisions", std::to_string(intAt(stats, 2)));
        setText(*g.doc, "contactInfo", format("contacts %d · bodies %d", static_cast<int>(intAt(stats, 1)), static_cast<int>(intAt(stats, 0))));
    }
    setText(*g.doc, "speedVal", format("%.0f m/s", sliderValue("speed")));
}

// 两个球放回起点、速度设成迎面对冲，渲染缩放 = 直径。
void resetBalls() {
    const double speed = sliderValue("speed"), rB = radiusB();
    g.view.call("setRigidbodyTransform", {integer(g.bodyA), num(-3.0), num(0.0), num(0.0), num(0.0), num(0.0), num(0.0), num(1.0), num(1.0), num(1.0), num(1.0)});
    g.view.call("setRigidbodyTransform", {integer(g.bodyB), num(3.0), num(0.0), num(0.0), num(0.0), num(0.0), num(0.0), num(1.0), num(2.0 * rB), num(2.0 * rB), num(2.0 * rB)});
    g.view.call("setLinearVelocity", {integer(g.bodyA), num(speed), num(0.0), num(0.0)});
    g.view.call("setLinearVelocity", {integer(g.bodyB), num(-speed), num(0.0), num(0.0)});
    g.view.call("setAngularVelocity", {integer(g.bodyA), num(0.0), num(0.0), num(0.0)});
    g.view.call("setAngularVelocity", {integer(g.bodyB), num(0.0), num(0.0), num(0.0)});
}

// 按当前 Bounce / Ball B 重建两个刚体，再 Reset。
void makeBodies() {
    if (g.bodyA) g.view.call("destroyRigidbody", {integer(g.bodyA)});
    if (g.bodyB) g.view.call("destroyRigidbody", {integer(g.bodyB)});
    g.bodyA = g.view.id("createRigidbody", {integer(1), num(1.0), num(-3.0), num(0.0), num(0.0), num(0.5), num(0.5), num(0.5), num(0.0), num(selectedValue("bounce"))});
    g.bodyB = g.view.id("createRigidbody", {integer(1), num(massB()), num(3.0), num(0.0), num(0.0), num(radiusB()), num(radiusB()), num(radiusB()), num(0.0), num(1.0)});
    g.view.call("linkRigidbody", {integer(g.bodyA), integer(g.entityA)});
    g.view.call("linkRigidbody", {integer(g.bodyB), integer(g.entityB)});
    resetBalls();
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
        .title  = "KUI — Collisions",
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
    g.view.call("setCameraLookAt", {num(0.0), num(2.5), num(9.0), num(0.0), num(0.0), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.16), num(0.20), num(0.30)});
    setTransform(g.view, ground, 0.0, -1.0, 0.0, identity, 14.0, 14.0, 14.0);
    g.entityA = g.view.id("createSphere", {num(0.95), num(0.45), num(0.18)});
    g.entityB = g.view.id("createSphere", {num(0.18), num(0.62), num(0.98)});
    g.view.call("enablePhysics", {num(0.0), num(0.0), num(0.0)});
    makeBodies();
    refresh();

    byId("toggle")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) { g.view.call("stepPhysics", {integer(1)}, 1); refresh(); });
    byId("step10")->addEventListener("click", [](kui::Event&) { g.view.call("stepPhysics", {integer(10)}, 1); refresh(); });
    byId("reset")->addEventListener("click", [](kui::Event&) { resetBalls(); refresh(); });
    byId("bounce")->addEventListener("change", [](kui::Event&) { makeBodies(); refresh(); });
    byId("mass")->addEventListener("change", [](kui::Event&) { makeBodies(); refresh(); });
    byId("speed")->addEventListener("input", [](kui::Event&) { resetBalls(); refresh(); });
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
