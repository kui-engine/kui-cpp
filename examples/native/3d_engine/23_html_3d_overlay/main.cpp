// HTML 叠在 3D 上：转盘上的三个物体各有一个跟着走的 HTML 标签，被挡住时标签变暗；点标签或点画面选中物体。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, Height, 6) 看 (0, 0, 0)，竖直视角 = Field of view，近 0.1 远 50；暗色天空、一盏方向光、灰色地面（createPlane 缩放 30，y = -0.5）。
//            三个物体（红球 createSphere、蓝盒 createBox、绿圆柱 createCylinder，都是单位尺寸、不旋转）在转盘上：第 k 个放在角度 a = Angle + k x 120° 处，位置 (1.8 sin a, 0, 1.8 cos a)。
//   转盘     16 毫秒的定时器：Play 时每一拍 Angle 加 1°；Step 15° 加 15°；Reset 回到 0°、暂停、相机与两个开关回到初始、清空选择。
//   标签     每一拍对每个物体：getEntityTransform 读它的世界位置，锚点 = 位置 + (0, 0.75, 0)，worldToScreen 换成视图里的 CSS 像素 (px, py) 与视深；
//            标签（110 x 32，锚点在底边中点）写 left = px - 55、top = py - 32；锚点不可见（出了视口）或 Labels 关着时 display: none。标签小字 = 「px, py · 视深」。
//            Occlusion 开着时再对物体中心的屏幕点调 pickEntity：先打到的是另一个物体，说明它被挡住了，标签加 occluded 类、名字后面写 · behind。只在文字 / 样式真的变了时才写 DOM。
//   选中     点标签（DOM click）选中那个物体；点画面（<kui-3d-view> 的 click，offsetX / offsetY 交给 pickEntity）点到物体选中它，点到地面或天空清空选择。
//            选中的物体底色换成高亮色（setMaterialProperties），标签加 selected 类；换选或清空时把原来那个的底色换回去。
//   读数     全部向扩展现读：标签小字 worldToScreen；Turntable = 红球 getEntityTransform 的 x / z；Camera = getCameraInfo 的 eye y 与 fov；Selected = getEntityKind + getMaterialProperties；
//            Labels shown / Behind = 这一拍显示出来的标签数 / 被挡住的物体数；Objects = getSceneStats 的渲染实体数。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <map>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/23_html_3d_overlay";
constexpr double kPi = 3.14159265358979323846;
constexpr double kRadius = 1.8;
constexpr const char* kNames[3] = {"Sphere", "Box", "Cylinder"};
constexpr const char* kKinds[3] = {"sphere", "box", "cylinder"};
constexpr const char* kTagIds[3] = {"tagSphere", "tagBox", "tagCylinder"};
constexpr const char* kNameIds[3] = {"tagSphereName", "tagBoxName", "tagCylinderName"};
constexpr const char* kXyIds[3] = {"tagSphereXY", "tagBoxXY", "tagCylinderXY"};
constexpr double kColours[3][3] = {{0.85, 0.20, 0.18}, {0.20, 0.40, 0.90}, {0.20, 0.70, 0.30}};
constexpr double kHighlight[3] = {1.0, 0.82, 0.25};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t object[3] = {0, 0, 0};
    double angle = 0.0;
    bool running = true;
    bool labelsOn = true;
    bool occlusionOn = true;
    int selected = -1;
    std::map<std::string, std::string> written;  // 元素 id + 字段 -> 上次写进去的值（没变就不写）
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 滑块值 -> 物理量：Height = 值 x 0.5 米，Field of view = 值 x 5 度。
double camHeight() { return sliderValue("camHeight") * 0.5; }
double fov() { return sliderValue("fov") * 5.0; }

double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

// 只在值变了时写：文字、style 属性、class。
void putText(const char* id, const std::string& value) {
    auto& last = g.written[std::string(id) + "#text"];
    if (last == value) return;
    last = value;
    setText(*g.doc, id, value);
}
void putAttr(const char* id, const char* name, const std::string& value) {
    auto& last = g.written[std::string(id) + "#" + name];
    if (last == value) return;
    last = value;
    byId(id)->setAttribute(name, value);
}

void applyCamera() {
    g.view.call("setCameraProjection", {num(fov()), num(0.1), num(50.0)});
    g.view.call("setCameraLookAt", {num(0.0), num(camHeight()), num(6.0), num(0.0), num(0.0), num(0.0)});
    setText(*g.doc, "camHeightVal", format("%.1f m", camHeight()));
    setText(*g.doc, "fovVal", format("%.0f°", fov()));
}

void placeObjects() {
    for (int k = 0; k < 3; ++k) {
        const double a = (g.angle + 120.0 * k) * kPi / 180.0;
        g.view.call("setEntityPosition", {integer(g.object[k]), num(kRadius * std::sin(a)), num(0.0), num(kRadius * std::cos(a))});
    }
}

void paint(int k, bool highlighted) {
    const double* c = highlighted ? kHighlight : kColours[k];
    g.view.call("setMaterialProperties", {integer(g.object[k]), num(c[0]), num(c[1]), num(c[2]), num(0.0), num(0.5)});
}

// 每一拍：标签跟着物体走、判遮挡、刷新读数。
void update() {
    int shown = 0, behind = 0;
    for (int k = 0; k < 3; ++k) {
        const auto t = g.view.call("getEntityTransform", {integer(g.object[k])}, 10);
        const double x = numberAt(t, 0), y = numberAt(t, 1), z = numberAt(t, 2);
        const auto anchor = g.view.call("worldToScreen", {num(x), num(y + 0.75), num(z)}, 4);
        const auto centre = g.view.call("worldToScreen", {num(x), num(y), num(z)}, 4);
        bool occluded = false;
        if (g.occlusionOn) {
            const std::int64_t hit = intAt(g.view.call("pickEntity", {num(numberAt(centre, 0)), num(numberAt(centre, 1))}, 5), 0);
            occluded = hit != 0 && hit != g.object[k];
        }
        if (occluded) ++behind;
        const bool visible = g.labelsOn && intAt(anchor, 3) != 0;
        if (visible) ++shown;
        const double px = numberAt(anchor, 0), py = numberAt(anchor, 1);
        putAttr(kTagIds[k], "style", visible ? format("left: %.1fpx; top: %.1fpx;", px - 55.0, py - 32.0) : std::string("display: none;"));
        std::string cls = "tag";
        if (occluded) cls += " occluded";
        if (g.selected == k) cls += " selected";
        putAttr(kTagIds[k], "class", cls);
        putText(kNameIds[k], occluded ? format("%s · behind", kNames[k]) : std::string(kNames[k]));
        putText(kXyIds[k], format("%.0f, %.0f · %.2f", px, py, numberAt(anchor, 2)));
    }
    putText("shown", std::to_string(shown));
    putText("behind", std::to_string(behind));
    putText("objects", std::to_string(intAt(g.view.call("getSceneStats", {}, 8), 0)));
    putText("angle", format("Angle %.0f°", g.angle));
    const auto sphere = g.view.call("getEntityTransform", {integer(g.object[0])}, 10);
    putText("turnInfo", format("angle %.0f° · sphere x %.2f z %.2f", g.angle, clean2(numberAt(sphere, 0)), clean2(numberAt(sphere, 2))));
    const auto cam = g.view.call("getCameraInfo", {}, 12);
    putText("camInfo", format("eye y %.2f m · fov %.0f°", numberAt(cam, 1), numberAt(cam, 9)));
    if (g.selected < 0) {
        putText("selInfo", "none");
    } else {
        const auto kind = g.view.call("getEntityKind", {integer(g.object[g.selected])}, 1);
        const auto mat = g.view.call("getMaterialProperties", {integer(g.object[g.selected])}, 5);
        putText("selInfo", format("%s · rgb %.2f %.2f %.2f", stringAt(kind, 0).c_str(), numberAt(mat, 0), numberAt(mat, 1), numberAt(mat, 2)));
    }
}

void select(int k, const std::string& message) {
    if (g.selected >= 0) paint(g.selected, false);
    g.selected = k;
    if (k >= 0) paint(k, true);
    setText(*g.doc, "msg", message);
    update();
}

void onPick(kui::Event& event) {
    auto* mouse = dynamic_cast<kui::MouseEvent*>(&event);
    if (!mouse) return;
    const std::int64_t hit = intAt(g.view.call("pickEntity", {num(mouse->offsetX()), num(mouse->offsetY())}, 5), 0);
    for (int k = 0; k < 3; ++k) {
        if (hit != 0 && hit == g.object[k]) {
            select(k, format("Picked the %s in the scene.", kKinds[k]));
            return;
        }
    }
    select(-1, "Nothing picked: selection cleared.");
}

void setRunning(bool running) {
    g.running = running;
    setText(*g.doc, "play", running ? "Pause" : "Play");
}

void reset() {
    g.angle = 0.0;
    setRunning(false);
    kui::examples::setControlValue(byId("camHeight"), "4");
    kui::examples::setControlValue(byId("fov"), "9");
    g.labelsOn = true;
    g.occlusionOn = true;
    setText(*g.doc, "labelsBtn", "Labels on");
    setText(*g.doc, "occlusionBtn", "Occlusion on");
    applyCamera();
    placeObjects();
    select(-1, "Click a label or an object to select it.");
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — HTML over 3D",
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

    g.view.call("setSkyboxColor", {num(0.05), num(0.07), num(0.12)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.96), num(0.9), num(70000.0), num(-0.4), num(-1.0), num(-0.5)});
    const auto ground = g.view.id("createPlane", {num(0.32), num(0.34), num(0.38)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, ground, 0.0, -0.5, 0.0, identity, 30.0, 1.0, 30.0);
    g.object[0] = g.view.id("createSphere", {num(kColours[0][0]), num(kColours[0][1]), num(kColours[0][2])});
    g.object[1] = g.view.id("createBox", {num(kColours[1][0]), num(kColours[1][1]), num(kColours[1][2])});
    g.object[2] = g.view.id("createCylinder", {num(kColours[2][0]), num(kColours[2][1]), num(kColours[2][2])});
    for (int k = 0; k < 3; ++k) paint(k, false);
    applyCamera();
    placeObjects();
    setRunning(true);
    update();

    for (int k = 0; k < 3; ++k) {
        byId(kTagIds[k])->addEventListener("click", [k](kui::Event&) { select(k, format("Selected the %s from its label.", kKinds[k])); });
    }
    g.view.element->addEventListener("click", [](kui::Event& event) { onPick(event); });
    byId("labelsBtn")->addEventListener("click", [](kui::Event&) {
        g.labelsOn = !g.labelsOn;
        setText(*g.doc, "labelsBtn", g.labelsOn ? "Labels on" : "Labels off");
        update();
    });
    byId("occlusionBtn")->addEventListener("click", [](kui::Event&) {
        g.occlusionOn = !g.occlusionOn;
        setText(*g.doc, "occlusionBtn", g.occlusionOn ? "Occlusion on" : "Occlusion off");
        update();
    });
    byId("play")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) {
        g.angle = std::fmod(g.angle + 15.0, 360.0);
        placeObjects();
        update();
    });
    byId("reset")->addEventListener("click", [](kui::Event&) { reset(); });
    byId("camHeight")->addEventListener("input", [](kui::Event&) { applyCamera(); update(); });
    byId("fov")->addEventListener("input", [](kui::Event&) { applyCamera(); update(); });
    kui::Platform::setInterval([]() {
        if (g.running) {
            g.angle = std::fmod(g.angle + 1.0, 360.0);
            placeObjects();
        }
        update();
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
