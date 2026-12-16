// 物理调试绘制：Bullet 把碰撞体线框、约束坐标轴、AABB、接触点画在 3D 画面上。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 3.2, 7.5) 看 (0, 0.9, 0)，竖直视角 45°；暗色天空、一盏方向光。物理重力 (0, -9.81, 0)，一直暂停（setPhysicsPaused），帧循环归宿主。
//            静态：地面（渲染盒子缩放 (6, 0.1, 6)，中心 y = -0.05，同尺寸盒子碰撞体）、平台（缩放 (1.6, 0.6, 1.4)，中心 (1.6, 0.3, 0)）、铰链的锚（边长 0.2，中心 (-2.2, 2.4, -1)）。
//            静态刚体建好后不再动它（setRigidbodyTransform 会把静态刚体强制激活，它的线框从绿变白、之后不会再回到休眠色）。
//            动态（质量 1）：盒子（边长 0.6，从 (1.6, 2.4, 0) 落到平台上）、球（半径 0.4，从 (-0.6, 2.0, 0.8) 落到地上）、胶囊（半径 0.2、柱长 0.8，躺成 X 方向，从 (-0.4, 1.5, -1.2) 落下，**只有碰撞体、没有网格**）、
//            摆（边长 0.3，挂在锚下 0.8 米，createConstraintAxis 铰链、轴 (0, 0, 1)、不限位）。盒子、球、摆用 linkRigidbody 链接各自的网格。
//   开关     Lines = setPhysicsDebugDraw；Constraint axes / AABB / Contacts = setPhysicsDebugMode（线框 1，加 2048 / 2 / 8）；Show meshes = 所有网格 removeFromScene / addToScene（只剩线框）；
//            Collider mismatch = 球的网格放大到 1.4 倍、碰撞体不变（线框暴露网格与碰撞体不一致）。
//   按钮     Play / Pause（运行时每一拍 stepPhysics(1)）；Step / Step x10；Drop = 动态体放回起始位置、速度清零（瞬移会唤醒它们）；Reset = Drop + 暂停 + 步数 0 + 开关回到初始。
//   读数     全部向扩展现读：Lines = getPhysicsDebugLineCount；逐条 getPhysicsDebugLine 读颜色分组计数——白 (1, 1, 1) 活动、绿 (0, 1, 0) 休眠 / 静态、红 (1, 0, 0) AABB、
//            约束坐标轴三色 (1, 0.3, 0.3) / (0.3, 1, 0.3) / (0.3, 0.3, 1)、黄 (1, 1, 0) 接触点；Mode = getPhysicsDebugMode；
//            Box = 盒子的线框：两个端点都在盒心（getRigidbodyPosition）0.6 米以内的白 / 绿线的条数与端点范围（盒子没转时就是它的 8 个角）；
//            Sphere = 两个端点都在球心 0.6 米以内的白 / 绿线里端点到球心的最大距离（线框半径 = 碰撞半径，与网格缩放无关）。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/26_debug_draw";
constexpr double kPi = 3.14159265358979323846;

struct Dynamic {
    std::int64_t body = 0, entity = 0;
    double home[3];
    double q[4];
    double scale;
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    Dynamic box{0, 0, {1.6, 2.4, 0.0}, {0.0, 0.0, 0.0, 1.0}, 0.6};
    Dynamic sphere{0, 0, {-0.6, 2.0, 0.8}, {0.0, 0.0, 0.0, 1.0}, 0.8};
    Dynamic capsule{0, 0, {-0.4, 1.5, -1.2}, {0.0, 0.0, 0.0, 1.0}, 1.0};
    Dynamic bob{0, 0, {-2.2, 1.6, -1.0}, {0.0, 0.0, 0.0, 1.0}, 0.3};
    std::int64_t meshes[6] = {};  // 地面、平台、锚、盒子、球、摆
    int frame = 0;
    bool running = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
bool checked(const char* id) { return kui::examples::controlChecked(byId(id)); }

int debugMode() { return 1 + (checked("axesOn") ? 2048 : 0) + (checked("aabbOn") ? 2 : 0) + (checked("contactsOn") ? 8 : 0); }

double sphereScale() { return g.sphere.scale * (checked("mismatchOn") ? 1.4 : 1.0); }

void place(const Dynamic& d, double scale) {
    g.view.call("setRigidbodyTransform", {integer(d.body), num(d.home[0]), num(d.home[1]), num(d.home[2]), num(d.q[0]), num(d.q[1]), num(d.q[2]), num(d.q[3]),
                                          num(scale), num(scale), num(scale)});
    g.view.call("setLinearVelocity", {integer(d.body), num(0.0), num(0.0), num(0.0)});
    g.view.call("setAngularVelocity", {integer(d.body), num(0.0), num(0.0), num(0.0)});
}

void drop() {
    place(g.box, g.box.scale);
    place(g.sphere, sphereScale());
    place(g.capsule, 1.0);
    place(g.bob, g.bob.scale);
}

void applyChecks() {
    g.view.call("setPhysicsDebugDraw", {flag(checked("debugOn"))});
    g.view.call("setPhysicsDebugMode", {integer(debugMode())});
    for (auto id : g.meshes) {
        const bool inScene = intAt(g.view.call("isEntityInScene", {integer(id)}, 1), 0) != 0;
        if (checked("meshesOn") && !inScene) g.view.call("addToScene", {integer(id)});
        if (!checked("meshesOn") && inScene) g.view.call("removeFromScene", {integer(id)});
    }
}

// 球的网格缩放：碰撞体不变，只改链接的渲染实体（setRigidbodyTransform 带上新缩放、位置与朝向取当前值）。
void applyMismatch() {
    const auto p = g.view.call("getRigidbodyPosition", {integer(g.sphere.body)}, 3);
    const auto r = g.view.call("getRigidbodyRotation", {integer(g.sphere.body)}, 4);
    const double s = sphereScale();
    g.view.call("setRigidbodyTransform", {integer(g.sphere.body), num(numberAt(p, 0)), num(numberAt(p, 1)), num(numberAt(p, 2)), num(numberAt(r, 0)), num(numberAt(r, 1)),
                                          num(numberAt(r, 2)), num(r.size() >= 4 ? numberAt(r, 3) : 1.0), num(s), num(s), num(s)});
}

bool approx(double v, double target) { return std::fabs(v - target) < 0.05; }

double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

void refresh() {
    setText(*g.doc, "frame", format("Step %d", g.frame));
    const int count = static_cast<int>(intAt(g.view.call("getPhysicsDebugLineCount", {}, 1), 0));
    const auto centre = g.view.call("getRigidbodyPosition", {integer(g.sphere.body)}, 3);
    const auto boxCentre = g.view.call("getRigidbodyPosition", {integer(g.box.body)}, 3);
    int white = 0, green = 0, red = 0, axes = 0, contacts = 0, boxEdges = 0;
    double wire = 0.0;
    double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
    for (int i = 0; i < count; ++i) {
        const auto l = g.view.call("getPhysicsDebugLine", {integer(i)}, 9);
        const double r = numberAt(l, 6), gg = numberAt(l, 7), b = numberAt(l, 8);
        const bool body = (approx(r, 1) && approx(gg, 1) && approx(b, 1)) || (approx(r, 0) && approx(gg, 1) && approx(b, 0));
        if (approx(r, 1) && approx(gg, 1) && approx(b, 1)) ++white;
        else if (approx(r, 0) && approx(gg, 1) && approx(b, 0)) ++green;
        else if (approx(r, 1) && approx(gg, 0) && approx(b, 0)) ++red;
        else if (approx(r, 1) && approx(gg, 1) && approx(b, 0)) ++contacts;
        else ++axes;
        double da = 0.0, db = 0.0;
        for (int k = 0; k < 3; ++k) {
            da += (numberAt(l, k) - numberAt(centre, k)) * (numberAt(l, k) - numberAt(centre, k));
            db += (numberAt(l, k + 3) - numberAt(centre, k)) * (numberAt(l, k + 3) - numberAt(centre, k));
        }
        if (body && da < 0.36 && db < 0.36) wire = std::fmax(wire, std::sqrt(std::fmax(da, db)));
        double ea = 0.0, eb = 0.0;
        for (int k = 0; k < 3; ++k) {
            ea += (numberAt(l, k) - numberAt(boxCentre, k)) * (numberAt(l, k) - numberAt(boxCentre, k));
            eb += (numberAt(l, k + 3) - numberAt(boxCentre, k)) * (numberAt(l, k + 3) - numberAt(boxCentre, k));
        }
        if (body && ea < 0.36 && eb < 0.36) {
            ++boxEdges;
            for (int k = 0; k < 3; ++k) {
                lo[k] = std::fmin(lo[k], std::fmin(numberAt(l, k), numberAt(l, k + 3)));
                hi[k] = std::fmax(hi[k], std::fmax(numberAt(l, k), numberAt(l, k + 3)));
            }
        }
    }
    setText(*g.doc, "lines", std::to_string(count));
    setText(*g.doc, "active", std::to_string(white));
    setText(*g.doc, "sleeping", std::to_string(green));
    const int mode = static_cast<int>(intAt(g.view.call("getPhysicsDebugMode", {}, 1), 0));
    std::string parts = "wireframe";
    if (mode & 2048) parts += " + axes";
    if (mode & 2) parts += " + AABB";
    if (mode & 8) parts += " + contacts";
    setText(*g.doc, "modeInfo", format("%d · %s", mode, parts.c_str()));
    setText(*g.doc, "extraInfo", format("AABB %d · axes %d · contacts %d", red, axes, contacts));
    setText(*g.doc, "sphereInfo", format("wire radius %.2f m · mesh x%.1f", wire, checked("mismatchOn") ? 1.4 : 1.0));
    if (boxEdges > 0) {
        setText(*g.doc, "boxInfo", format("%d edges · x %.2f to %.2f · y %.2f to %.2f", boxEdges, clean2(lo[0]), clean2(hi[0]), clean2(lo[1]), clean2(hi[1])));
    } else {
        setText(*g.doc, "boxInfo", "no wireframe");
    }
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
    kui::examples::setControlChecked(byId("debugOn"), true);
    kui::examples::setControlChecked(byId("axesOn"), true);
    kui::examples::setControlChecked(byId("aabbOn"), false);
    kui::examples::setControlChecked(byId("contactsOn"), false);
    kui::examples::setControlChecked(byId("meshesOn"), true);
    kui::examples::setControlChecked(byId("mismatchOn"), false);
    applyChecks();
    drop();
    refresh();
}

std::int64_t staticBox(int slot, double x, double y, double z, double sx, double sy, double sz, double r, double gg, double b) {
    g.meshes[slot] = g.view.id("createBox", {num(r), num(gg), num(b)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, g.meshes[slot], x, y, z, identity, sx, sy, sz);
    return g.view.id("createRigidbody", {integer(0), num(0.0), num(x), num(y), num(z), num(sx / 2.0), num(sy / 2.0), num(sz / 2.0)});
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Debug Draw",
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
    g.view.call("setCameraLookAt", {num(0.0), num(3.2), num(7.5), num(0.0), num(0.9), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.04), num(0.06), num(0.11)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.96), num(0.9), num(70000.0), num(-0.4), num(-1.0), num(-0.6)});
    g.view.call("enablePhysics", {num(0.0), num(-9.81), num(0.0)});
    g.view.call("setPhysicsPaused", {flag(true)});

    staticBox(0, 0.0, -0.05, 0.0, 6.0, 0.1, 6.0, 0.30, 0.32, 0.36);
    staticBox(1, 1.6, 0.3, 0.0, 1.6, 0.6, 1.4, 0.45, 0.40, 0.34);
    const auto anchor = staticBox(2, -2.2, 2.4, -1.0, 0.2, 0.2, 0.2, 0.30, 0.32, 0.38);

    g.box.entity = g.meshes[3] = g.view.id("createBox", {num(0.95), num(0.55), num(0.15)});
    g.box.body = g.view.id("createRigidbody", {integer(0), num(1.0), num(1.6), num(2.4), num(0.0), num(0.3), num(0.3), num(0.3)});
    g.sphere.entity = g.meshes[4] = g.view.id("createSphere", {num(0.20), num(0.45), num(0.95)});
    g.sphere.body = g.view.id("createRigidbody", {integer(1), num(1.0), num(-0.6), num(2.0), num(0.8), num(0.4), num(0.4), num(0.4)});
    axisAngle(0.0, 0.0, 1.0, kPi / 2.0, g.capsule.q);  // 胶囊的轴是局部 Y，转到 X 方向躺着
    g.capsule.body = g.view.id("createRigidbody", {integer(2), num(1.0), num(-0.4), num(1.5), num(-1.2), num(0.2), num(0.8), num(0.0)});
    g.bob.entity = g.meshes[5] = g.view.id("createBox", {num(0.30), num(0.80), num(0.40)});
    g.bob.body = g.view.id("createRigidbody", {integer(0), num(1.0), num(-2.2), num(1.6), num(-1.0), num(0.15), num(0.15), num(0.15)});
    for (auto* d : {&g.box, &g.sphere, &g.bob}) g.view.call("linkRigidbody", {integer(d->body), integer(d->entity)});
    drop();
    g.view.id("createConstraintAxis", {integer(anchor), integer(g.bob.body), integer(0), num(0.0), num(0.0), num(0.0), num(0.0), num(0.8), num(0.0),
                                       num(0.0), num(0.0), num(1.0), num(1.0), num(-1.0)});
    reset();

    for (const char* id : {"debugOn", "axesOn", "aabbOn", "contactsOn", "meshesOn"}) {
        byId(id)->addEventListener("change", [](kui::Event&) { applyChecks(); refresh(); });
    }
    byId("mismatchOn")->addEventListener("change", [](kui::Event&) { applyMismatch(); refresh(); });
    byId("play")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); refresh(); });
    byId("step1")->addEventListener("click", [](kui::Event&) { advance(1); });
    byId("step10")->addEventListener("click", [](kui::Event&) { advance(10); });
    byId("drop")->addEventListener("click", [](kui::Event&) { drop(); refresh(); });
    byId("reset")->addEventListener("click", [](kui::Event&) { reset(); });
    kui::Platform::setInterval([]() {
        if (g.running) {
            g.view.call("stepPhysics", {integer(1)});
            ++g.frame;
        }
    }, 16);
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
