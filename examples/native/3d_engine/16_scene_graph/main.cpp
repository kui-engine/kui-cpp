// 场景图：三个节点 Root（蓝球）→ Arm（橙盒）→ Tip（绿球）组成父子层级，世界位置由整条链的局部变换一路累乘得到。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 1, 10) 看 (0, 0, 0)、夜空、一盏方向光，没有地面。三个渲染实体：Root（createSphere，局部位置 (-2, 0, 0)，绕 Z 转 Root angle，缩放 1）、Arm（createBox，局部位置 (1.8, 0, 0)，绕 Z 转 Arm bend，缩放 1）、
//            Tip（createSphere，局部位置 (Tip offset, 0, 0)，缩放 0.6）；父子关系用 setEntityParent：开局 Arm 挂在 Root 下、Tip 挂在 Arm 下。局部变换用 setEntityTransform 设（它设的是相对父节点的局部变换）。
//   层级     三个下拉各改一个节点的父节点（Root under: 无 / Tip；Arm under: Root / 无；Tip under: Arm / Root / 无）：局部变换不变，所以换了父节点它的世界位置就跳到新地方。
//            Root 挂到自己的后代 Tip 下面会成环，扩展拒绝（setEntityParent 返回 false）：下拉退回原值，Hierarchy 卡片里的提示写明被拒绝。
//   读数     全部向扩展现读：Nodes = getSceneStats 的渲染实体数，Roots = 父节点为 0 的节点数（getEntityParent），Depth = 沿 getEntityParent 一路上溯得到的最长链；Root / Arm / Tip 三行 = 父节点（getEntityParent）、
//            子节点数（getEntityChildCount）、世界位置（getEntityTransform 读回的平移）。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/16_scene_graph";
constexpr double kPi = 3.14159265358979323846;
constexpr const char* kNames[3] = {"Root", "Arm", "Tip"};
constexpr const char* kInfoIds[3] = {"rootInfo", "armInfo", "tipInfo"};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t node[3] = {0, 0, 0};  // 0 Root、1 Arm、2 Tip
    std::string chosen[3] = {"none", "root", "arm"};  // 三个下拉当前生效的值
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 两位小数、没有 "-0.00"。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

// 滑块值 -> 局部变换：Root angle = 值 x 15 度，Arm bend = 值 x 15 度，Tip offset = 值 x 0.5 米。
double rootDeg() { return sliderValue("rootAngle") * 15.0; }
double armDeg() { return sliderValue("armBend") * 15.0; }
double tipOffset() { return sliderValue("tipOffset") * 0.5; }

void showValues() {
    setText(*g.doc, "rootAngleVal", format("%.0f°", rootDeg()));
    setText(*g.doc, "armBendVal", format("%.0f°", armDeg()));
    setText(*g.doc, "tipOffsetVal", format("%.1f m", tipOffset()));
}

// 三个节点的局部变换（相对各自的父节点）。
void applyLocals() {
    double q[4];
    axisAngle(0.0, 0.0, 1.0, rootDeg() * kPi / 180.0, q);
    setTransform(g.view, g.node[0], -2.0, 0.0, 0.0, q, 1.0, 1.0, 1.0);
    axisAngle(0.0, 0.0, 1.0, armDeg() * kPi / 180.0, q);
    setTransform(g.view, g.node[1], 1.8, 0.0, 0.0, q, 1.0, 1.0, 1.0);
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, g.node[2], tipOffset(), 0.0, 0.0, identity, 0.6, 0.6, 0.6);
}

std::int64_t parentOf(int n) { return intAt(g.view.call("getEntityParent", {integer(g.node[n])}, 1), 0); }

int indexOfNode(std::int64_t id) {
    for (int i = 0; i < 3; ++i) {
        if (g.node[i] == id) return i;
    }
    return -1;
}

void refresh() {
    const auto stats = g.view.call("getSceneStats", {}, 8);
    int roots = 0, depth = 0;
    for (int n = 0; n < 3; ++n) {
        int d = 1;
        for (std::int64_t p = parentOf(n); p != 0 && d < 8; p = intAt(g.view.call("getEntityParent", {integer(p)}, 1), 0)) ++d;
        if (parentOf(n) == 0) ++roots;
        if (d > depth) depth = d;
        const int pi = indexOfNode(parentOf(n));
        const auto children = g.view.call("getEntityChildCount", {integer(g.node[n])}, 1);
        const auto world = g.view.call("getEntityTransform", {integer(g.node[n])}, 10);
        if (world.size() >= 3) {
            setText(*g.doc, kInfoIds[n], format("parent %s · children %d · x %.2f · y %.2f", pi >= 0 ? kNames[pi] : "—", static_cast<int>(intAt(children, 0)),
                                                 clean2(numberAt(world, 0)), clean2(numberAt(world, 1))));
        }
    }
    setText(*g.doc, "nodes", std::to_string(intAt(stats, 0)));
    setText(*g.doc, "roots", std::to_string(roots));
    setText(*g.doc, "depth", std::to_string(depth));
}

// 下拉选项 -> 父节点下标（-1 = 无）。
int parentIndex(int child, const std::string& which) {
    if (which == "root") return 0;
    if (which == "arm") return 1;
    if (which == "tip") return 2;
    (void)child;
    return -1;
}

void attach(int child, const char* selectId) {
    const std::string which = kui::examples::controlValue(byId(selectId));
    const int p = parentIndex(child, which);
    const auto ok = g.view.call("setEntityParent", {integer(g.node[child]), integer(p >= 0 ? g.node[p] : 0)}, 1);
    if (!ok.empty() && ok[0].boolValue) {
        g.chosen[child] = which;
        setText(*g.doc, "msg", p >= 0 ? format("%s is now a child of %s.", kNames[child], kNames[p]) : format("%s is now a scene root.", kNames[child]));
    } else {
        kui::examples::setControlValue(byId(selectId), g.chosen[child]);
        setText(*g.doc, "msg", format("Rejected: %s under %s would make a cycle.", kNames[child], kNames[p >= 0 ? p : 0]));
    }
    refresh();
}

void defaults() {
    kui::examples::setControlValue(byId("rootAngle"), "0");
    kui::examples::setControlValue(byId("armBend"), "2");
    kui::examples::setControlValue(byId("tipOffset"), "4");
    kui::examples::setControlValue(byId("rootParent"), "none");
    kui::examples::setControlValue(byId("armParent"), "root");
    kui::examples::setControlValue(byId("tipParent"), "arm");
    g.chosen[0] = "none";
    g.chosen[1] = "root";
    g.chosen[2] = "arm";
    g.view.call("setEntityParent", {integer(g.node[0]), integer(0)}, 1);
    g.view.call("setEntityParent", {integer(g.node[1]), integer(g.node[0])}, 1);
    g.view.call("setEntityParent", {integer(g.node[2]), integer(g.node[1])}, 1);
    showValues();
    applyLocals();
    setText(*g.doc, "msg", "Chain: Root, Arm, Tip.");
    refresh();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Scene Graph",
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

    g.view.call("setCameraProjection", {num(50.0), num(0.1), num(300.0)});
    g.view.call("setCameraLookAt", {num(0.0), num(1.0), num(10.0), num(0.0), num(0.0), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    g.node[0] = g.view.id("createSphere", {num(0.18), num(0.48), num(0.95)});
    g.node[1] = g.view.id("createBox", {num(0.98), num(0.58), num(0.16)});
    g.node[2] = g.view.id("createSphere", {num(0.22), num(0.78), num(0.42)});
    defaults();

    byId("rootAngle")->addEventListener("input", [](kui::Event&) { showValues(); applyLocals(); refresh(); });
    byId("armBend")->addEventListener("input", [](kui::Event&) { showValues(); applyLocals(); refresh(); });
    byId("tipOffset")->addEventListener("input", [](kui::Event&) { showValues(); applyLocals(); refresh(); });
    byId("rootParent")->addEventListener("change", [](kui::Event&) { attach(0, "rootParent"); });
    byId("armParent")->addEventListener("change", [](kui::Event&) { attach(1, "armParent"); });
    byId("tipParent")->addEventListener("change", [](kui::Event&) { attach(2, "tipParent"); });
    byId("reset")->addEventListener("click", [](kui::Event&) { defaults(); });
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
