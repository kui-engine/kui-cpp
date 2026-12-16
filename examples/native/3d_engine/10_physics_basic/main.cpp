// 基础物理：一个球在重力下落到一块静态平面上（Bullet）。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (7, 3.5, 9) 看 (0, 2, 0)、夜空、一盏方向光、地面（createPlane 缩放 10，y = 0）、红球（createSphere，半径 0.5）。
//   物理     enablePhysics(0, -9.81, 0)；静态平面刚体（createRigidbody 形状 3、质量 0、法线 (0, 1, 0)、位置 y = 0）；球刚体（形状 1 球、质量 1、半径 0.5、起始 (0, Height, 0)、摩擦 0.5、恢复 0），
//            linkRigidbody 把球刚体链接到球的渲染实体，物理每步把位姿写回去。扩展里的物理按固定步长 1/60 秒推进：运行时每帧一步，暂停（setPhysicsPaused）后
//            Step / Step x10 用 stepPhysics(1 / 10) 精确走 1 / 10 步。Drop again = setRigidbodyTransform 放回 Height 高度 + 线速度 / 角速度清零；Gravity = setGravity(0, -g, 0)。
//   读数     全部向扩展现读：Height / Velocity = getRigidbodyPosition / getLinearVelocity 的 y（两位小数），Status 由读回的速度与接触数判（有接触且 |vy| < 0.02 为 Settled，
//            vy < -0.02 为 Falling，vy > 0.02 为 Rising，否则 Resting），Gravity = getGravity，Physics = getPhysicsStats（刚体数 / 接触流形数 / 累计碰撞次数），
//            Render = 链接的渲染实体的世界位置 y（getEntityTransform），应该与刚体高度一致。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/10_physics_basic";

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t body = 0, ball = 0;
    bool running = true;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 两位小数、没有 "-0.00"：先四舍五入到两位，-0 并成 +0。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

double gravityOf(const std::string& id) {
    if (id == "moon") return 1.62;
    if (id == "jupiter") return 24.79;
    if (id == "zero") return 0.0;
    return 9.81;
}

void refresh() {
    const auto pos = g.view.call("getRigidbodyPosition", {integer(g.body)}, 3);
    const auto vel = g.view.call("getLinearVelocity", {integer(g.body)}, 3);
    const auto stats = g.view.call("getPhysicsStats", {}, 4);
    const auto grav = g.view.call("getGravity", {}, 3);
    const auto xf = g.view.call("getEntityTransform", {integer(g.ball)}, 10);
    if (pos.size() >= 3 && vel.size() >= 3 && stats.size() >= 3) {
        const double vy = numberAt(vel, 1);
        const bool contact = intAt(stats, 1) > 0;
        const char* phase = contact && std::fabs(vy) < 0.02 ? "Settled" : (vy < -0.02 ? "Falling" : (vy > 0.02 ? "Rising" : "Resting"));
        setText(*g.doc, "posY", format("%.2f", clean2(numberAt(pos, 1))));
        setText(*g.doc, "velY", format("%.2f", clean2(vy)));
        setText(*g.doc, "phase", phase);
        setText(*g.doc, "statsInfo", format("bodies %d · contacts %d · collisions %d", static_cast<int>(intAt(stats, 0)), static_cast<int>(intAt(stats, 1)),
                                            static_cast<int>(intAt(stats, 2))));
    }
    if (grav.size() >= 3) {
        setText(*g.doc, "gravityInfo", format("%.2f, %.2f, %.2f", clean2(numberAt(grav, 0)), clean2(numberAt(grav, 1)), clean2(numberAt(grav, 2))));
    }
    if (xf.size() >= 10) setText(*g.doc, "renderInfo", format("y %.2f", clean2(numberAt(xf, 1))));
    setText(*g.doc, "heightVal", format("%.1f m", sliderValue("height")));
}

void drop() {
    g.view.call("setRigidbodyTransform", {integer(g.body), num(0.0), num(sliderValue("height")), num(0.0), num(0.0), num(0.0), num(0.0), num(1.0),
                                          num(1.0), num(1.0), num(1.0)});
    g.view.call("setLinearVelocity", {integer(g.body), num(0.0), num(0.0), num(0.0)});
    g.view.call("setAngularVelocity", {integer(g.body), num(0.0), num(0.0), num(0.0)});
    refresh();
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
        .title  = "KUI — Basic Physics",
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
    g.view.call("setCameraLookAt", {num(7.0), num(3.5), num(9.0), num(0.0), num(2.0), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.16), num(0.20), num(0.30)});
    setTransform(g.view, ground, 0.0, 0.0, 0.0, identity, 10.0, 10.0, 10.0);
    g.ball = g.view.id("createSphere", {num(0.95), num(0.35), num(0.18)});
    g.view.call("enablePhysics", {num(0.0), num(-9.81), num(0.0)});
    g.view.call("createRigidbody", {integer(3), num(0.0), num(0.0), num(0.0), num(0.0), num(0.0), num(1.0), num(0.0), num(0.5), num(0.0)});
    g.body = g.view.id("createRigidbody", {integer(1), num(1.0), num(0.0), num(sliderValue("height")), num(0.0), num(0.5), num(0.5), num(0.5), num(0.5), num(0.0)});
    g.view.call("linkRigidbody", {integer(g.body), integer(g.ball)});
    refresh();

    byId("toggle")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) { g.view.call("stepPhysics", {integer(1)}, 1); refresh(); });
    byId("step10")->addEventListener("click", [](kui::Event&) { g.view.call("stepPhysics", {integer(10)}, 1); refresh(); });
    byId("drop")->addEventListener("click", [](kui::Event&) { drop(); });
    byId("height")->addEventListener("input", [](kui::Event&) { refresh(); });
    byId("gravity")->addEventListener("change", [](kui::Event&) {
        g.view.call("setGravity", {num(0.0), num(-gravityOf(kui::examples::controlValue(byId("gravity")))), num(0.0)});
        refresh();
    });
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
