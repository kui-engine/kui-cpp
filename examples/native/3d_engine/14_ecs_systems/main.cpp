// ECS 系统：扩展里五个内置系统按固定顺序跑（Spin、Bob、Move、PhysicsSync、RenderSync），各自只处理带有它所需组件的实体。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 1.4, 9) 看 (0, 0.6, 0)、夜空、一盏方向光、地面（createPlane 缩放 14，y = -1.6）。9 个 ECS 实体，每个都是 Transform + Renderable（绑定一个渲染实体）：
//            3 个盒子加 Spin（绕 Y / X / Z 转，1.2 / 1.8 / 2.4 弧度每秒，y = 2.4）、3 个球加 Bob（振幅 0.35 / 0.45 / 0.55、频率 0.5 / 0.75 / 1 Hz，基准 y = 0.9）、
//            2 个扁盒加 Velocity（沿 x 以 +2.4 / -1.5 米每秒滑动，边界 ±3 反弹，y = -0.8）、1 个球加 RigidBody（Bullet 球，起点 (4.2, 3.2, 0)，落到 y = -1.6 的静态平面上，由 PhysicsSync 把位姿写回 Transform）。
//   帧循环   宿主自己掌管：Bullet 一直暂停（setPhysicsPaused），每一帧先 stepPhysics(1) 再 ecsStep(1/60)；Run / Pause 决定宿主是否继续推帧，Step / Step x10 精确走 1 / 10 帧，Reset world 销毁全部 ECS 实体
//            （连带销毁绑定的渲染实体与刚体）后重建。勾掉一个系统 = ecsSetSystemEnabled(…, false)，它就不再被 ecsStep 调用。
//   读数     全部向扩展现读：每个系统的 Matched（最近一次处理的实体数）/ Runs（累计运行次数）来自 ecsGetSystemStats，系统顺序是 ecsSystemOrder；Spin = 第一个盒子的 Transform 四元数，Bob = 第二个球的
//            Transform 高度与 Bob 组件的累计时间，Move = 第一个滑块的 Transform x 与 Velocity vx，Ball = 落球的 Transform 高度与刚体的真实高度（getRigidbodyPosition），都是 ecsGetComponent 读回的组件数据。
//            Frames 是宿主自己推过的帧数与时间。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/14_ecs_systems";
constexpr double kDt = 1.0 / 60.0;

struct Sys { const char* name; const char* check; const char* label; const char* matched; const char* runs; };
constexpr Sys kSystems[5] = {
    {"SpinSystem", "sysSpin", "lblSpin", "mSpin", "rSpin"},
    {"BobSystem", "sysBob", "lblBob", "mBob", "rBob"},
    {"MoveSystem", "sysMove", "lblMove", "mMove", "rMove"},
    {"PhysicsSyncSystem", "sysPhysics", "lblPhysics", "mPhysics", "rPhysics"},
    {"RenderSyncSystem", "sysRender", "lblRender", "mRender", "rRender"},
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::vector<std::int64_t> ents;  // 0..2 转盒子，3..5 浮动球，6..7 滑块，8 落球
    std::int64_t ballBody = 0;
    long frames = 0;
    bool running = true;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

// 两位小数、没有 "-0.00"。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

// 建一个 ECS 实体：渲染实体（形状 + 颜色）、名字、Transform（位置 + 缩放）与 Renderable。
std::int64_t spawn(const std::string& name, const char* shape, double r, double gr, double b, double x, double y, double z, double sx, double sy, double sz) {
    const std::int64_t render = g.view.id(shape, {num(r), num(gr), num(b)});
    const std::int64_t entity = g.view.id("ecsCreateEntity", {text(name)});
    g.view.call("ecsAddComponent", {integer(entity), text("Transform"), num(x), num(y), num(z), num(0.0), num(0.0), num(0.0), num(1.0), num(sx), num(sy), num(sz)});
    g.view.call("ecsAddComponent", {integer(entity), text("Renderable"), integer(render)});
    g.ents.push_back(entity);
    return entity;
}

void build() {
    const double spinAxes[3][3] = {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}};
    const double spinSpeeds[3] = {1.2, 1.8, 2.4};
    const double spinColours[3][3] = {{0.98, 0.58, 0.16}, {0.95, 0.82, 0.22}, {0.22, 0.78, 0.42}};
    for (int i = 0; i < 3; ++i) {
        const auto e = spawn("spin-" + std::to_string(i + 1), "createBox", spinColours[i][0], spinColours[i][1], spinColours[i][2], -3.2 + 1.6 * i, 2.4, 0.0, 0.9, 0.9, 0.9);
        g.view.call("ecsAddComponent", {integer(e), text("Spin"), num(spinAxes[i][0]), num(spinAxes[i][1]), num(spinAxes[i][2]), num(spinSpeeds[i])});
    }
    const double bobAmp[3] = {0.35, 0.45, 0.55};
    const double bobFreq[3] = {0.5, 0.75, 1.0};
    const double bobColours[3][3] = {{0.18, 0.48, 0.95}, {0.55, 0.30, 0.92}, {0.90, 0.35, 0.65}};
    for (int i = 0; i < 3; ++i) {
        const auto e = spawn("bob-" + std::to_string(i + 1), "createSphere", bobColours[i][0], bobColours[i][1], bobColours[i][2], -3.2 + 1.6 * i, 0.9, 0.0, 0.8, 0.8, 0.8);
        g.view.call("ecsAddComponent", {integer(e), text("Bob"), num(bobAmp[i]), num(bobFreq[i]), num(0.9)});
    }
    const double moveSpeeds[2] = {2.4, -1.5};
    const double moveStart[2] = {-2.5, 2.5};
    for (int i = 0; i < 2; ++i) {
        const auto e = spawn("slide-" + std::to_string(i + 1), "createBox", 0.15, 0.72, 0.72, moveStart[i], -0.8, 0.8 * i, 0.9, 0.5, 0.9);
        g.view.call("ecsAddComponent", {integer(e), text("Velocity"), num(moveSpeeds[i]), num(0.0), num(0.0), num(3.0)});
    }
    const auto ball = spawn("ball", "createSphere", 0.92, 0.24, 0.20, 4.2, 3.2, 0.0, 1.0, 1.0, 1.0);
    g.ballBody = g.view.id("createRigidbody", {integer(1), num(1.0), num(4.2), num(3.2), num(0.0), num(0.5), num(0.5), num(0.5), num(0.5), num(0.8)});
    g.view.call("ecsAddComponent", {integer(ball), text("RigidBody"), integer(g.ballBody)});
    g.view.call("ecsStep", {num(0.0)}, 1);  // 开局把渲染实体放到 Transform 的位置上（dt = 0，不算一帧）
}

void clearWorld() {
    for (const auto e : g.ents) g.view.call("ecsDestroyEntity", {integer(e)}, 1);  // 连带销毁绑定的渲染实体与刚体
    g.ents.clear();
    g.ballBody = 0;
}

void stepFrame() {
    g.view.call("stepPhysics", {integer(1)}, 1);
    g.view.call("ecsStep", {num(kDt)}, 1);
    ++g.frames;
}

void refresh() {
    for (const auto& s : kSystems) {
        const auto stats = g.view.call("ecsGetSystemStats", {text(s.name)}, 3);
        setText(*g.doc, s.matched, std::to_string(intAt(stats, 1)));
        setText(*g.doc, s.runs, std::to_string(intAt(stats, 2)));
        byId(s.label)->setClassName(intAt(stats, 0) ? "kx-check" : "kx-check off");
    }
    std::string order = stringAt(g.view.call("ecsSystemOrder", {}, 1), 0);
    std::string arrows = "Order: ";
    for (const char ch : order) {
        if (ch == ',') arrows += " → "; else arrows += ch;
    }
    setText(*g.doc, "orderInfo", arrows);

    setText(*g.doc, "framesInfo", format("%ld · %.2f s", g.frames, g.frames * kDt));
    if (g.ents.size() < 9) return;
    const auto spin = g.view.call("ecsGetComponent", {integer(g.ents[0]), text("Transform")}, 10);
    if (spin.size() >= 7) {
        setText(*g.doc, "spinInfo", format("q %.2f, %.2f, %.2f, %.2f", clean2(numberAt(spin, 3)), clean2(numberAt(spin, 4)), clean2(numberAt(spin, 5)), clean2(numberAt(spin, 6))));
    }
    const auto bobT = g.view.call("ecsGetComponent", {integer(g.ents[4]), text("Transform")}, 10);
    const auto bob = g.view.call("ecsGetComponent", {integer(g.ents[4]), text("Bob")}, 4);
    if (bobT.size() >= 3 && bob.size() >= 4) {
        setText(*g.doc, "bobInfo", format("y %.2f · time %.2f s", clean2(numberAt(bobT, 1)), clean2(numberAt(bob, 3))));
    }
    const auto moveT = g.view.call("ecsGetComponent", {integer(g.ents[6]), text("Transform")}, 10);
    const auto move = g.view.call("ecsGetComponent", {integer(g.ents[6]), text("Velocity")}, 4);
    if (moveT.size() >= 3 && move.size() >= 4) {
        setText(*g.doc, "moveInfo", format("x %.2f · vx %.2f", clean2(numberAt(moveT, 0)), clean2(numberAt(move, 0))));
    }
    const auto ballT = g.view.call("ecsGetComponent", {integer(g.ents[8]), text("Transform")}, 10);
    const auto body = g.view.call("getRigidbodyPosition", {integer(g.ballBody)}, 3);
    if (ballT.size() >= 3 && body.size() >= 3) {
        setText(*g.doc, "ballInfo", format("Transform y %.2f · body y %.2f", clean2(numberAt(ballT, 1)), clean2(numberAt(body, 1))));
    }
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
        .title  = "KUI — ECS Systems",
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
    g.view.call("setCameraLookAt", {num(0.0), num(1.4), num(9.0), num(0.0), num(0.6), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.16), num(0.20), num(0.30)});
    setTransform(g.view, ground, 0.0, -1.6, 0.0, identity, 14.0, 14.0, 14.0);
    g.view.call("enablePhysics", {num(0.0), num(-9.81), num(0.0)});
    g.view.call("setPhysicsPaused", {flag(true)});  // 帧循环归宿主：每帧 stepPhysics(1)
    g.view.call("createRigidbody", {integer(3), num(0.0), num(0.0), num(-1.6), num(0.0), num(0.0), num(1.0), num(0.0), num(0.5), num(0.5)});
    build();
    refresh();

    byId("toggle")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) { stepFrame(); refresh(); });
    byId("step10")->addEventListener("click", [](kui::Event&) { for (int i = 0; i < 10; ++i) stepFrame(); refresh(); });
    byId("reset")->addEventListener("click", [](kui::Event&) {
        clearWorld();
        g.frames = 0;
        build();
        refresh();
    });
    for (const auto& s : kSystems) {
        const char* name = s.name;
        const char* check = s.check;
        byId(check)->addEventListener("change", [name, check](kui::Event&) {
            g.view.call("ecsSetSystemEnabled", {text(name), flag(kui::examples::controlChecked(byId(check)))}, 1);
            refresh();
        });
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
