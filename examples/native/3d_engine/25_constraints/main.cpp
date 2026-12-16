// 物理约束：铰链、滑轨、弹簧三个工位，各把一个动态刚体按轴连到一个静态锚上。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 1.8, 8.5) 看 (0, 1.5, 0)，竖直视角 45°；暗色天空、一盏方向光，没有地面。物理开着、重力 (0, -9.81, 0)，一直暂停（setPhysicsPaused），帧循环归宿主。
//   Hinge    锚 = 静态小盒（中心 (-3, 2.6, 0)，边长 0.3）；摆锤 = 球（半径 0.3，质量 1，初始在锚下方 1.5 米）；createConstraintAxis(锚, 摆锤, 0 铰链, 锚上 (0, 0, 0), 摆锤上 (0, 1.5, 0), 轴 (0, 0, 1), 限位)，
//            限位下拉：No limit（下限 1 > 上限 -1，即不限位）/ ±30° / ±60°（弧度）。Kick = applyImpulse(摆锤, 3.5, 0, 0)。灰色细杆从锚画到摆锤（宿主每一拍按两者的位置摆好）。
//   Slider   锚 = 静态横杆（中心 (0, 2.3, 0)，尺寸 3.6 x 0.1 x 0.1）；滑块 = 盒子（边长 0.5，质量 1，中心 (0, 1.6, 0)）；createConstraintAxis(横杆, 滑块, 1 滑轨, 横杆上 (0, -0.7, 0), 滑块上 (0, 0, 0), 轴 (1, 0, 0), ±限位)，
//            限位下拉 ±1.0 / ±1.5 米。Kick = applyImpulse(滑块, 2, 0, 0)。
//   Spring   锚 = 静态小盒（中心 (3, 2.6, 0)）；重物 = 盒子（边长 0.5，质量 1），先放在 (3, 1.4, 0) 建 createConstraintAxis(锚, 重物, 2 弹簧, (0, 0, 0), (0, 1.2, 0), 轴 (0, 1, 0), 不限位, 刚度 k, 阻尼 0.5)，
//            平衡点 = 创建时的相对位置；再把重物挪到平衡伸长处 y = 1.4 - m g / k（静止时弹簧力正好抵消重力）。刚度下拉 25 / 50 / 100 N/m。Kick = applyImpulse(重物, 0, -2, 0)。橙色细杆从锚画到重物顶面。
//   按钮     Play / Pause；Step / x10 = stepPhysics(1 / 10)；Reset = 回到第 0 步、暂停、下拉回初始、三个工位全部重建。每个工位：Break = destroyConstraint（刚体从此自由落体，细杆藏起来），
//            Rejoin = 把刚体放回初始位置、速度清零、再建一次约束；改限位 / 刚度也会这样重建这个工位。
//   读数     全部向扩展现读：铰链角 / 滑块位移 / 弹簧伸长 = getConstraintInfo 的 value；臂长与 y = getRigidbodyPosition；速度 = getLinearVelocity；Bodies / Constraints = getSceneStats；Step 是宿主推过的步数。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/25_constraints";
constexpr double kPi = 3.14159265358979323846;
constexpr double kGravity = 9.81;

struct Station {
    const char* breakId;
    std::int64_t anchorBody = 0, body = 0, entity = 0, rod = 0, joint = 0;
    double home[3];      // 动态刚体的初始位置
    double anchor[3];    // 锚（细杆的上端）
    double scale;        // 动态刚体渲染实体的缩放
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    Station hinge{"hingeBreak", 0, 0, 0, 0, 0, {-3.0, 1.1, 0.0}, {-3.0, 2.6, 0.0}, 0.6};
    Station slider{"sliderBreak", 0, 0, 0, 0, 0, {0.0, 1.6, 0.0}, {0.0, 2.3, 0.0}, 0.5};
    Station spring{"springBreak", 0, 0, 0, 0, 0, {3.0, 1.4, 0.0}, {3.0, 2.6, 0.0}, 0.5};
    int frame = 0;
    bool running = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double selectValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

double clean(double v, double scale) {
    v = std::round(v * scale) / scale;
    return v == 0.0 ? 0.0 : v;
}

void vec3(const char* method, std::int64_t body, double out[3]) {
    const auto v = g.view.call(method, {integer(body)}, 3);
    for (int i = 0; i < 3; ++i) out[i] = numberAt(v, i);
}

void show(std::int64_t id, bool visible) {
    const bool inScene = intAt(g.view.call("isEntityInScene", {integer(id)}, 1), 0) != 0;
    if (visible && !inScene) g.view.call("addToScene", {integer(id)});
    if (!visible && inScene) g.view.call("removeFromScene", {integer(id)});
}

// 把刚体（与链接的渲染实体）放到 (x, y, z)、不转、速度清零。
void place(const Station& s, double x, double y, double z) {
    g.view.call("setRigidbodyTransform", {integer(s.body), num(x), num(y), num(z), num(0.0), num(0.0), num(0.0), num(1.0), num(s.scale), num(s.scale), num(s.scale)});
    g.view.call("setLinearVelocity", {integer(s.body), num(0.0), num(0.0), num(0.0)});
    g.view.call("setAngularVelocity", {integer(s.body), num(0.0), num(0.0), num(0.0)});
}

// 细杆：从锚 a 画到点 b（XY 平面里，绕 Z 转）。
void drawRod(const Station& s, const double b[3]) {
    const double dx = s.anchor[0] - b[0], dy = s.anchor[1] - b[1];
    const double length = std::sqrt(dx * dx + dy * dy);
    double q[4];
    axisAngle(0.0, 0.0, 1.0, std::atan2(-dx, dy), q);
    setTransform(g.view, s.rod, (s.anchor[0] + b[0]) / 2.0, (s.anchor[1] + b[1]) / 2.0, 0.0, q, 0.05, length, 0.05);
}

void rebuildHinge() {
    if (g.hinge.joint) g.view.call("destroyConstraint", {integer(g.hinge.joint)});
    place(g.hinge, g.hinge.home[0], g.hinge.home[1], g.hinge.home[2]);
    const double limit = selectValue("hingeLimit") * kPi / 180.0;
    g.hinge.joint = g.view.id("createConstraintAxis", {integer(g.hinge.anchorBody), integer(g.hinge.body), integer(0), num(0.0), num(0.0), num(0.0), num(0.0), num(1.5), num(0.0),
                                                       num(0.0), num(0.0), num(1.0), num(limit > 0.0 ? -limit : 1.0), num(limit > 0.0 ? limit : -1.0)});
    setText(*g.doc, "hingeBreak", "Break");
}

void rebuildSlider() {
    if (g.slider.joint) g.view.call("destroyConstraint", {integer(g.slider.joint)});
    place(g.slider, g.slider.home[0], g.slider.home[1], g.slider.home[2]);
    const double limit = selectValue("sliderLimit") * 0.1;
    g.slider.joint = g.view.id("createConstraintAxis", {integer(g.slider.anchorBody), integer(g.slider.body), integer(1), num(0.0), num(-0.7), num(0.0), num(0.0), num(0.0), num(0.0),
                                                        num(1.0), num(0.0), num(0.0), num(-limit), num(limit)});
    setText(*g.doc, "sliderBreak", "Break");
}

void rebuildSpring() {
    if (g.spring.joint) g.view.call("destroyConstraint", {integer(g.spring.joint)});
    place(g.spring, g.spring.home[0], g.spring.home[1], g.spring.home[2]);
    const double k = selectValue("springK");
    g.spring.joint = g.view.id("createConstraintAxis", {integer(g.spring.anchorBody), integer(g.spring.body), integer(2), num(0.0), num(0.0), num(0.0), num(0.0), num(1.2), num(0.0),
                                                        num(0.0), num(1.0), num(0.0), num(1.0), num(-1.0), num(k), num(0.5)});
    // 平衡点是创建时的相对位置；把重物挪到平衡伸长处，静止时弹簧力正好抵消重力。
    place(g.spring, g.spring.home[0], g.spring.home[1] - kGravity / k, g.spring.home[2]);
    setText(*g.doc, "springBreak", "Break");
}

void breakJoint(Station& s) {
    if (s.joint) {
        g.view.call("destroyConstraint", {integer(s.joint)});
        s.joint = 0;
        setText(*g.doc, s.breakId, "Rejoin");
    }
}

double jointValue(const Station& s) { return numberAt(g.view.call("getConstraintInfo", {integer(s.joint)}, 6), 3); }

void refresh() {
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "bodies", std::to_string(intAt(stats, 4)));
    setText(*g.doc, "joints", std::to_string(intAt(stats, 5)));
    setText(*g.doc, "frame", std::to_string(g.frame));

    double p[3], v[3];
    vec3("getRigidbodyPosition", g.hinge.body, p);
    const double arm = std::sqrt((p[0] - g.hinge.anchor[0]) * (p[0] - g.hinge.anchor[0]) + (p[1] - g.hinge.anchor[1]) * (p[1] - g.hinge.anchor[1]) +
                                 (p[2] - g.hinge.anchor[2]) * (p[2] - g.hinge.anchor[2]));
    if (g.hinge.joint) {
        setText(*g.doc, "hingeInfo", format("angle %.1f° · arm %.2f m · bob y %.2f", clean(jointValue(g.hinge) * 180.0 / kPi, 10.0), arm, clean(p[1], 100.0)));
        drawRod(g.hinge, p);
    } else {
        setText(*g.doc, "hingeInfo", format("broken · arm %.2f m · bob y %.2f", arm, clean(p[1], 100.0)));
    }
    show(g.hinge.rod, g.hinge.joint != 0);

    vec3("getRigidbodyPosition", g.slider.body, p);
    vec3("getLinearVelocity", g.slider.body, v);
    if (g.slider.joint) {
        setText(*g.doc, "sliderInfo", format("offset %.2f m · vx %.2f m/s", clean(jointValue(g.slider), 100.0), clean(v[0], 100.0)));
    } else {
        setText(*g.doc, "sliderInfo", format("broken · y %.2f m · vx %.2f m/s", clean(p[1], 100.0), clean(v[0], 100.0)));
    }

    vec3("getRigidbodyPosition", g.spring.body, p);
    vec3("getLinearVelocity", g.spring.body, v);
    if (g.spring.joint) {
        setText(*g.doc, "springInfo", format("stretch %.2f m · vy %.2f m/s", clean(jointValue(g.spring), 100.0), clean(v[1], 100.0)));
        const double top[3] = {p[0], p[1] + 0.25, p[2]};
        drawRod(g.spring, top);
    } else {
        setText(*g.doc, "springInfo", format("broken · y %.2f m · vy %.2f m/s", clean(p[1], 100.0), clean(v[1], 100.0)));
    }
    show(g.spring.rod, g.spring.joint != 0);
}

void advance(int steps) {
    g.view.call("stepPhysics", {integer(steps)});
    g.frame += steps;
    refresh();
}

void setRunning(bool running) {
    g.running = running;
    setText(*g.doc, "play", running ? "Pause" : "Play");
}

void reset() {
    setRunning(false);
    g.frame = 0;
    kui::examples::setControlValue(byId("hingeLimit"), "0");
    kui::examples::setControlValue(byId("sliderLimit"), "10");
    kui::examples::setControlValue(byId("springK"), "50");
    rebuildHinge();
    rebuildSlider();
    rebuildSpring();
    refresh();
}

std::int64_t staticBox(double x, double y, double z, double sx, double sy, double sz) {
    const auto entity = g.view.id("createBox", {num(0.30), num(0.32), num(0.38)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, entity, x, y, z, identity, sx, sy, sz);
    return g.view.id("createRigidbody", {integer(0), num(0.0), num(x), num(y), num(z), num(sx / 2.0), num(sy / 2.0), num(sz / 2.0)});
}

void dynamicBody(Station& s, bool sphere, double r, double gg, double b) {
    s.entity = g.view.id(sphere ? "createSphere" : "createBox", {num(r), num(gg), num(b)});
    const double half = s.scale / 2.0;
    s.body = g.view.id("createRigidbody", {integer(sphere ? 1 : 0), num(1.0), num(s.home[0]), num(s.home[1]), num(s.home[2]), num(half), num(half), num(half)});
    g.view.call("linkRigidbody", {integer(s.body), integer(s.entity)});
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Constraints",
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
    g.view.call("setCameraLookAt", {num(0.0), num(1.8), num(8.5), num(0.0), num(1.5), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.04), num(0.06), num(0.11)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.96), num(0.9), num(70000.0), num(-0.4), num(-0.8), num(-0.6)});
    g.view.call("enablePhysics", {num(0.0), num(-kGravity), num(0.0)});
    g.view.call("setPhysicsPaused", {flag(true)});

    g.hinge.anchorBody = staticBox(-3.0, 2.6, 0.0, 0.3, 0.3, 0.3);
    g.slider.anchorBody = staticBox(0.0, 2.3, 0.0, 3.6, 0.1, 0.1);
    g.spring.anchorBody = staticBox(3.0, 2.6, 0.0, 0.3, 0.3, 0.3);
    dynamicBody(g.hinge, true, 0.95, 0.35, 0.25);
    dynamicBody(g.slider, false, 0.25, 0.55, 0.95);
    dynamicBody(g.spring, false, 0.30, 0.80, 0.40);
    g.hinge.rod = g.view.id("createCylinder", {num(0.70), num(0.72), num(0.76)});
    g.spring.rod = g.view.id("createCylinder", {num(1.0), num(0.6), num(0.15)});
    reset();

    byId("play")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step1")->addEventListener("click", [](kui::Event&) { advance(1); });
    byId("step10")->addEventListener("click", [](kui::Event&) { advance(10); });
    byId("reset")->addEventListener("click", [](kui::Event&) { reset(); });
    byId("hingeLimit")->addEventListener("change", [](kui::Event&) { rebuildHinge(); refresh(); });
    byId("sliderLimit")->addEventListener("change", [](kui::Event&) { rebuildSlider(); refresh(); });
    byId("springK")->addEventListener("change", [](kui::Event&) { rebuildSpring(); refresh(); });
    byId("hingeKick")->addEventListener("click", [](kui::Event&) { g.view.call("applyImpulse", {integer(g.hinge.body), num(3.5), num(0.0), num(0.0)}); refresh(); });
    byId("sliderKick")->addEventListener("click", [](kui::Event&) { g.view.call("applyImpulse", {integer(g.slider.body), num(2.0), num(0.0), num(0.0)}); refresh(); });
    byId("springKick")->addEventListener("click", [](kui::Event&) { g.view.call("applyImpulse", {integer(g.spring.body), num(0.0), num(-2.0), num(0.0)}); refresh(); });
    byId("hingeBreak")->addEventListener("click", [](kui::Event&) {
        if (g.hinge.joint) breakJoint(g.hinge); else rebuildHinge();
        refresh();
    });
    byId("sliderBreak")->addEventListener("click", [](kui::Event&) {
        if (g.slider.joint) breakJoint(g.slider); else rebuildSlider();
        refresh();
    });
    byId("springBreak")->addEventListener("click", [](kui::Event&) {
        if (g.spring.joint) breakJoint(g.spring); else rebuildSpring();
        refresh();
    });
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
