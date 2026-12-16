// 射线拾取：同一条鼠标射线分别交给渲染侧 pickEntity 与物理侧 raycast，再加一束可转的物理「激光」。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 3, 9) 看 (0, 0.5, 0)，竖直视角 45°；暗色天空、一盏方向光。地面 = 渲染盒子（缩放 (10, 0.1, 10)，顶面 y = 0）+ 同样大小的静态盒子碰撞体（不用无限大的平面碰撞体，两条路径才一致）；
//            橙色盒子（中心 (2.2, 0.6, 0)，边长 1.2）+ 盒子碰撞体；蓝色球（中心 (0, 0.5, Sphere z)，半径 0.5）+ 球碰撞体（linkRigidbody 链接渲染实体）；
//            绿色圆柱（中心 (-2.2, 0.6, -1.5)，缩放 (0.8, 1.2, 0.8)）没有碰撞体；发射器（深色小盒子，中心 (-4.5, 0.5, 0)）。物理开着但一直暂停（setPhysicsPaused），只用来做射线查询。
//   点画面   <kui-3d-view> 的 click：offsetX / offsetY →（1）screenToWorldRay 得到射线起点与方向；（2）pickEntity 按精确形状求最近交点；（3）raycast(起点, 起点 + 100 x 方向) 按碰撞体求交。
//            命中的物体换成高亮色（前一个换回原色），命中点放一个黄色小标记球；两条路径到相机的距离差写在 Pick vs physics。
//   激光     从 (-4.35, 0.5, 0) 沿水平方向 (cos θ, 0, -sin θ)（θ = Angle）打 raycast(起点, 起点 + 20 x 方向)；红色细圆柱（缩放 (0.04, 长度, 0.04)，把 +Y 转到射线方向）画到命中点为止，没命中画满 20 米；
//            命中点放一个橙色小标记球。Sphere z 用 setRigidbodyTransform 挪球（碰撞体与链接的渲染实体一起动），激光跟着重打一次。
//   不可拾取 两个标记球与激光细圆柱建好后 setEntityPickable(false)：点到它们时 pickEntity 穿过去打后面的物体。
//   读数     全部向扩展现读：Ray = screenToWorldRay；Pick = pickEntity（物体名由宿主按实体 id 查表）；Physics / Laser = raycast（物体名按刚体句柄查表，距离 = |命中点 - 相机位置|，相机位置读 getCameraInfo）；
//            高亮色 = getMaterialProperties；Objects / Bodies = getSceneStats。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/24_raycast";
constexpr double kPi = 3.14159265358979323846;
constexpr double kLaserFrom[3] = {-4.35, 0.5, 0.0};
constexpr double kLaserLength = 20.0;
constexpr double kHighlight[3] = {1.0, 0.85, 0.25};

struct Thing {
    const char* name;
    double colour[3];
    std::int64_t entity = 0;
    std::int64_t body = 0;
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    Thing things[5] = {
        {"ground", {0.35, 0.37, 0.40}},
        {"box", {0.95, 0.55, 0.15}},
        {"sphere", {0.20, 0.45, 0.95}},
        {"cylinder", {0.25, 0.75, 0.35}},
        {"emitter", {0.15, 0.15, 0.18}},
    };
    std::int64_t clickMarker = 0, beam = 0, laserMarker = 0;
    int highlighted = -1;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 滑块值 -> 物理量：Angle = 值 x 5°，Sphere z = 值 x 0.5 米。
double laserDeg() { return sliderValue("angle") * 5.0; }
double sphereZ() { return sliderValue("sphereZ") * 0.5; }

double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

bool boolAt(const std::vector<kui::ExtensionValue>& values, std::size_t index) { return index < values.size() && values[index].boolValue; }

const char* nameOfEntity(std::int64_t id) {
    for (const auto& t : g.things) {
        if (id != 0 && t.entity == id) return t.name;
    }
    return "?";
}
const char* nameOfBody(std::int64_t handle) {
    for (const auto& t : g.things) {
        if (handle != 0 && t.body == handle) return t.name;
    }
    return "?";
}
int indexOfEntity(std::int64_t id) {
    for (int i = 0; i < 5; ++i) {
        if (id != 0 && g.things[i].entity == id) return i;
    }
    return -1;
}

void paint(int i, bool highlighted) {
    const double* c = highlighted ? kHighlight : g.things[i].colour;
    g.view.call("setMaterialProperties", {integer(g.things[i].entity), num(c[0]), num(c[1]), num(c[2]), num(0.0), num(0.5)});
}

void show(std::int64_t id, bool visible) {
    const bool inScene = intAt(g.view.call("isEntityInScene", {integer(id)}, 1), 0) != 0;
    if (visible && !inScene) g.view.call("addToScene", {integer(id)});
    if (!visible && inScene) g.view.call("removeFromScene", {integer(id)});
}

void placeMarker(std::int64_t id, double x, double y, double z, double size) {
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, id, x, y, z, identity, size, size, size);
    show(id, true);
}

double distanceFromEye(double x, double y, double z) {
    const auto cam = g.view.call("getCameraInfo", {}, 12);
    const double dx = x - numberAt(cam, 0), dy = y - numberAt(cam, 1), dz = z - numberAt(cam, 2);
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

void refreshStats() {
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "objects", std::to_string(intAt(stats, 0)));
    setText(*g.doc, "bodies", std::to_string(intAt(stats, 4)));
    if (g.highlighted < 0) {
        setText(*g.doc, "selInfo", "nothing highlighted");
    } else {
        const auto mat = g.view.call("getMaterialProperties", {integer(g.things[g.highlighted].entity)}, 5);
        setText(*g.doc, "selInfo", format("%s highlighted · rgb %.2f %.2f %.2f", g.things[g.highlighted].name, numberAt(mat, 0), numberAt(mat, 1), numberAt(mat, 2)));
    }
}

void highlight(int i) {
    if (g.highlighted >= 0) paint(g.highlighted, false);
    g.highlighted = i;
    if (i >= 0) paint(i, true);
}

void updateLaser() {
    const double a = laserDeg() * kPi / 180.0;
    const double d[3] = {std::cos(a), 0.0, -std::sin(a)};
    const auto hit = g.view.call("raycast", {num(kLaserFrom[0]), num(kLaserFrom[1]), num(kLaserFrom[2]),
                                             num(kLaserFrom[0] + kLaserLength * d[0]), num(kLaserFrom[1] + kLaserLength * d[1]), num(kLaserFrom[2] + kLaserLength * d[2])}, 9);
    const bool any = boolAt(hit, 0);
    const double length = any ? numberAt(hit, 8) * kLaserLength : kLaserLength;
    // 把细圆柱的 +Y 转到射线方向：绕 (dz, 0, -dx) 转 90°。
    const double s = std::sqrt(0.5);
    const double q[4] = {d[2] * s, 0.0, -d[0] * s, s};
    setTransform(g.view, g.beam, kLaserFrom[0] + d[0] * length / 2.0, kLaserFrom[1], kLaserFrom[2] + d[2] * length / 2.0, q, 0.04, length, 0.04);
    if (any) {
        placeMarker(g.laserMarker, numberAt(hit, 2), numberAt(hit, 3), numberAt(hit, 4), 0.14);
        setText(*g.doc, "laserInfo", format("%s · %.2f m · n %.2f %.2f %.2f", nameOfBody(intAt(hit, 1)), length, clean2(numberAt(hit, 5)), clean2(numberAt(hit, 6)),
                                            clean2(numberAt(hit, 7))));
    } else {
        show(g.laserMarker, false);
        setText(*g.doc, "laserInfo", "no hit (20 m beam)");
    }
    setText(*g.doc, "angleVal", format("%.0f°", laserDeg()));
    setText(*g.doc, "sphereZVal", format("%.1f m", clean2(sphereZ())));
}

void onPick(kui::Event& event) {
    auto* mouse = dynamic_cast<kui::MouseEvent*>(&event);
    if (!mouse) return;
    const double px = mouse->offsetX(), py = mouse->offsetY();
    setText(*g.doc, "clickInfo", format("offset %.0f, %.0f", px, py));
    const auto ray = g.view.call("screenToWorldRay", {num(px), num(py)}, 6);
    double o[3], d[3];
    for (int i = 0; i < 3; ++i) {
        o[i] = numberAt(ray, i);
        d[i] = numberAt(ray, i + 3);
    }
    setText(*g.doc, "rayInfo", format("from %.2f %.2f %.2f · dir %.2f %.2f %.2f", clean2(o[0]), clean2(o[1]), clean2(o[2]), clean2(d[0]), clean2(d[1]), clean2(d[2])));

    const auto pick = g.view.call("pickEntity", {num(px), num(py)}, 5);
    const std::int64_t entity = intAt(pick, 0);
    double pickDistance = -1.0;
    if (entity != 0) {
        pickDistance = numberAt(pick, 1);
        setText(*g.doc, "pickInfo", format("%s · %.2f m · at %.2f %.2f %.2f", nameOfEntity(entity), pickDistance, clean2(numberAt(pick, 2)), clean2(numberAt(pick, 3)),
                                           clean2(numberAt(pick, 4))));
        placeMarker(g.clickMarker, numberAt(pick, 2), numberAt(pick, 3), numberAt(pick, 4), 0.16);
    } else {
        setText(*g.doc, "pickInfo", "no hit");
        show(g.clickMarker, false);
    }
    highlight(indexOfEntity(entity));

    const auto phys = g.view.call("raycast", {num(o[0]), num(o[1]), num(o[2]), num(o[0] + 100.0 * d[0]), num(o[1] + 100.0 * d[1]), num(o[2] + 100.0 * d[2])}, 9);
    double physDistance = -1.0;
    if (boolAt(phys, 0)) {
        physDistance = distanceFromEye(numberAt(phys, 2), numberAt(phys, 3), numberAt(phys, 4));
        setText(*g.doc, "physInfo", format("%s · %.2f m · n %.2f %.2f %.2f", nameOfBody(intAt(phys, 1)), physDistance, clean2(numberAt(phys, 5)), clean2(numberAt(phys, 6)),
                                           clean2(numberAt(phys, 7))));
    } else {
        setText(*g.doc, "physInfo", "no hit");
    }
    setText(*g.doc, "gap", pickDistance >= 0.0 && physDistance >= 0.0 ? format("%.2f m", std::fabs(pickDistance - physDistance)) : std::string("—"));
    refreshStats();
}

void clearPick() {
    highlight(-1);
    show(g.clickMarker, false);
    setText(*g.doc, "clickInfo", "Click anywhere in the scene.");
    setText(*g.doc, "rayInfo", "—");
    setText(*g.doc, "pickInfo", "—");
    setText(*g.doc, "physInfo", "—");
    setText(*g.doc, "gap", "—");
    refreshStats();
}

void moveSphere() {
    g.view.call("setRigidbodyTransform", {integer(g.things[2].body), num(0.0), num(0.5), num(sphereZ()), num(0.0), num(0.0), num(0.0), num(1.0), num(1.0), num(1.0), num(1.0)});
    updateLaser();
    refreshStats();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Raycast",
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
    g.view.call("setCameraLookAt", {num(0.0), num(3.0), num(9.0), num(0.0), num(0.5), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.04), num(0.06), num(0.11)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.96), num(0.9), num(70000.0), num(-0.4), num(-1.0), num(-0.6)});
    g.view.call("enablePhysics", {num(0.0), num(-9.81), num(0.0)});
    g.view.call("setPhysicsPaused", {flag(true)});

    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    auto& ground = g.things[0];
    ground.entity = g.view.id("createBox", {num(ground.colour[0]), num(ground.colour[1]), num(ground.colour[2])});
    setTransform(g.view, ground.entity, 0.0, -0.05, 0.0, identity, 10.0, 0.1, 10.0);
    ground.body = g.view.id("createRigidbody", {integer(0), num(0.0), num(0.0), num(-0.05), num(0.0), num(5.0), num(0.05), num(5.0)});
    auto& box = g.things[1];
    box.entity = g.view.id("createBox", {num(box.colour[0]), num(box.colour[1]), num(box.colour[2])});
    setTransform(g.view, box.entity, 2.2, 0.6, 0.0, identity, 1.2, 1.2, 1.2);
    box.body = g.view.id("createRigidbody", {integer(0), num(0.0), num(2.2), num(0.6), num(0.0), num(0.6), num(0.6), num(0.6)});
    auto& sphere = g.things[2];
    sphere.entity = g.view.id("createSphere", {num(sphere.colour[0]), num(sphere.colour[1]), num(sphere.colour[2])});
    sphere.body = g.view.id("createRigidbody", {integer(1), num(0.0), num(0.0), num(0.5), num(0.0), num(0.5), num(0.5), num(0.5)});
    g.view.call("linkRigidbody", {integer(sphere.body), integer(sphere.entity)});
    auto& cylinder = g.things[3];
    cylinder.entity = g.view.id("createCylinder", {num(cylinder.colour[0]), num(cylinder.colour[1]), num(cylinder.colour[2])});
    setTransform(g.view, cylinder.entity, -2.2, 0.6, -1.5, identity, 0.8, 1.2, 0.8);
    auto& emitter = g.things[4];
    emitter.entity = g.view.id("createBox", {num(emitter.colour[0]), num(emitter.colour[1]), num(emitter.colour[2])});
    setTransform(g.view, emitter.entity, -4.5, 0.5, 0.0, identity, 0.3, 0.3, 0.3);
    for (int i = 0; i < 5; ++i) paint(i, false);

    g.clickMarker = g.view.id("createSphere", {num(1.0), num(0.9), num(0.2)});
    g.beam = g.view.id("createCylinder", {num(1.0), num(0.15), num(0.1)});
    g.laserMarker = g.view.id("createSphere", {num(1.0), num(0.5), num(0.1)});
    for (auto id : {g.clickMarker, g.beam, g.laserMarker}) g.view.call("setEntityPickable", {integer(id), flag(false)});
    show(g.clickMarker, false);
    moveSphere();
    clearPick();

    g.view.element->addEventListener("click", [](kui::Event& event) { onPick(event); });
    byId("clear")->addEventListener("click", [](kui::Event&) { clearPick(); });
    byId("angle")->addEventListener("input", [](kui::Event&) { updateLaser(); refreshStats(); });
    byId("sphereZ")->addEventListener("input", [](kui::Event&) { moveSphere(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText(*g.doc, "themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
