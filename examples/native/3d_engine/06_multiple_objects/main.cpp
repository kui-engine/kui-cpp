// 多物体：一个场景里管理多个物体（盒 / 球 / 圆柱）：宿主维护物体清单，每个物体是扩展里的一个渲染实体；增删、显隐、改色、缩放、抬高都走扩展的方法。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     夜空、一盏方向光、地面（createPlane）、选中标记（脚下的黄色圆盘，createCylinder）、9 个物体：槽位 0..8 排成 3 列 x 3 行（x = -2.4 + 2.4 x 列，z = -3.6 + 2.4 x 行），
//            种类 = 序号 % 3（盒 / 球 / 圆柱），颜色 = 序号 % 6（红 / 橙 / 黄 / 绿 / 蓝 / 紫）。共 12 个槽位（第 4 行 9..11 初始为空）。
//   增删     Add 把 New shape 选的种类建在第一个空槽位上并选中（颜色按「已建数 % 6」轮换，最多 12 个）；Remove 销毁选中的物体（destroyEntity），选中前一个。
//   编辑     Visible = addToScene / removeFromScene，Colour = setMaterialProperties，Scale（50～150 %）与 Lift（0～2，步 0.5）经 setEntityTransform：
//            物体中心 y = -0.7 + 0.5 x 缩放 + 抬高（地面在 y = -0.7）。选中标记跟着选中的物体走。
//   读数     Renderables / In scene / Frames = getSceneStats（Renderables = 物体数 + 地面 + 标记）；Kind / Position / Colour = getEntityKind /
//            getEntityTransform / getMaterialProperties 读回选中物体的真实状态；Objects 与「n / m」是宿主的清单。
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

constexpr const char* kEntryId = "native/3d_engine/06_multiple_objects";
constexpr int kSlots = 12;

struct Colour { const char* id; double r, g, b; };
constexpr Colour kColours[] = {{"red", 0.92, 0.24, 0.20},   {"orange", 0.98, 0.58, 0.16}, {"yellow", 0.95, 0.82, 0.22},
                               {"green", 0.22, 0.78, 0.42}, {"blue", 0.18, 0.48, 0.95},   {"purple", 0.55, 0.30, 0.92}};
constexpr const char* kShapeIds[] = {"box", "sphere", "cylinder"};
constexpr const char* kShapeMethods[] = {"createBox", "createSphere", "createCylinder"};

struct Obj {
    std::int64_t id = 0;
    int kind = 0;       // 0 盒 / 1 球 / 2 圆柱
    int slot = 0;
    int colour = 0;
    int scalePct = 100;
    int liftStep = 0;   // 抬高 = 步数 x 0.5
    bool visible = true;
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t marker = 0;
    std::vector<Obj> objs;
    int sel = -1;
    int created = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 两位小数、没有 "-0.00"：先四舍五入到两位，-0 并成 +0。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

void setDisabled(const char* id, bool disabled) {
    if (disabled) byId(id)->setAttribute("disabled", ""); else byId(id)->removeAttribute("disabled");
}

double slotX(int slot) { return -2.4 + 2.4 * (slot % 3); }
double slotZ(int slot) { return -3.6 + 2.4 * (slot / 3); }

// 把一个物体的位置 / 缩放写给扩展；选中的物体再把标记挪到它脚下。
void place(const Obj& o) {
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const double s = o.scalePct / 100.0;
    setTransform(g.view, o.id, slotX(o.slot), -0.7 + 0.5 * s + o.liftStep * 0.5, slotZ(o.slot), identity, s, s, s);
}

void applyColour(const Obj& o) {
    const auto& c = kColours[o.colour];
    g.view.call("setMaterialProperties", {integer(o.id), num(c.r), num(c.g), num(c.b), num(0.0), num(0.5)});
}

void placeMarker() {
    if (g.sel < 0) {
        g.view.call("removeFromScene", {integer(g.marker)});
        return;
    }
    const Obj& o = g.objs[g.sel];
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const double d = 1.8 * o.scalePct / 100.0;
    setTransform(g.view, g.marker, slotX(o.slot), -0.69, slotZ(o.slot), identity, d, 0.02, d);
    g.view.call("addToScene", {integer(g.marker)});
}

int colourIndex(const std::string& id) {
    for (int i = 0; i < 6; ++i) {
        if (id == kColours[i].id) return i;
    }
    return 0;
}

int shapeIndex(const std::string& id) {
    for (int i = 0; i < 3; ++i) {
        if (id == kShapeIds[i]) return i;
    }
    return 0;
}

// 控件跟着选中的物体走；没有物体时整组禁用。
void syncControls() {
    const bool any = g.sel >= 0;
    for (const char* id : {"prev", "next", "remove", "visible", "colour", "scale", "lift"}) setDisabled(id, !any);
    setDisabled("add", static_cast<int>(g.objs.size()) >= kSlots);
    if (!any) return;
    const Obj& o = g.objs[g.sel];
    kui::examples::setControlChecked(byId("visible"), o.visible);
    kui::examples::setControlValue(byId("colour"), kColours[o.colour].id);
    kui::examples::setControlValue(byId("scale"), std::to_string(o.scalePct));
    kui::examples::setControlValue(byId("lift"), std::to_string(o.liftStep));
}

void refresh() {
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "objects", std::to_string(g.objs.size()));
    setText(*g.doc, "renderables", std::to_string(intAt(stats, 0)));
    setText(*g.doc, "inScene", std::to_string(intAt(stats, 1)));
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    if (g.sel < 0) {
        setText(*g.doc, "selLabel", "— / 0");
        setText(*g.doc, "kindInfo", "—");
        setText(*g.doc, "posInfo", "—");
        setText(*g.doc, "colInfo", "—");
        setText(*g.doc, "scaleVal", "—");
        setText(*g.doc, "liftVal", "—");
        return;
    }
    const Obj& o = g.objs[g.sel];
    setText(*g.doc, "selLabel", format("%d / %d", g.sel + 1, static_cast<int>(g.objs.size())));
    const auto xf = g.view.call("getEntityTransform", {integer(o.id)}, 10);
    const auto mat = g.view.call("getMaterialProperties", {integer(o.id)}, 5);
    const std::string kind = stringAt(g.view.call("getEntityKind", {integer(o.id)}, 1), 0);
    if (xf.size() >= 10) {
        setText(*g.doc, "kindInfo", format("%s · scale %.2f", kind.c_str(), numberAt(xf, 7)));
        setText(*g.doc, "posInfo", format("%.2f, %.2f, %.2f", clean2(numberAt(xf, 0)), clean2(numberAt(xf, 1)), clean2(numberAt(xf, 2))));
    }
    if (mat.size() >= 5) {
        setText(*g.doc, "colInfo", format("%.2f, %.2f, %.2f", clean2(numberAt(mat, 0)), clean2(numberAt(mat, 1)), clean2(numberAt(mat, 2))));
    }
    setText(*g.doc, "scaleVal", format("%.2f", o.scalePct / 100.0));
    setText(*g.doc, "liftVal", format("%.1f", o.liftStep * 0.5));
}

// 选中变了（或物体清单变了）：标记、控件、读数一起更新。
void selectionChanged() {
    placeMarker();
    syncControls();
    refresh();
}

Obj makeObject(int kind, int slot) {
    Obj o;
    o.kind = kind;
    o.slot = slot;
    o.colour = g.created % 6;
    ++g.created;
    o.id = g.view.id(kShapeMethods[kind], {num(1.0), num(1.0), num(1.0)});
    applyColour(o);
    place(o);
    return o;
}

int firstFreeSlot() {
    for (int slot = 0; slot < kSlots; ++slot) {
        bool used = false;
        for (const auto& o : g.objs) used = used || o.slot == slot;
        if (!used) return slot;
    }
    return -1;
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Multiple Objects",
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
    g.view.call("setCameraLookAt", {num(4.5), num(7.5), num(8.0), num(0.0), num(-0.2), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t ground = g.view.id("createPlane", {num(0.18), num(0.22), num(0.3)});
    setTransform(g.view, ground, 0.0, -0.7, 0.0, identity, 12.0, 12.0, 12.0);
    g.marker = g.view.id("createCylinder", {num(1.0), num(0.85), num(0.1)});
    g.view.call("setMaterialProperties", {integer(g.marker), num(1.0), num(0.85), num(0.1), num(0.0), num(0.6)});
    for (int i = 0; i < 9; ++i) g.objs.push_back(makeObject(i % 3, i));
    g.sel = 0;
    selectionChanged();

    byId("next")->addEventListener("click", [](kui::Event&) {
        if (g.sel < 0) return;
        g.sel = (g.sel + 1) % static_cast<int>(g.objs.size());
        selectionChanged();
    });
    byId("prev")->addEventListener("click", [](kui::Event&) {
        if (g.sel < 0) return;
        g.sel = (g.sel + static_cast<int>(g.objs.size()) - 1) % static_cast<int>(g.objs.size());
        selectionChanged();
    });
    byId("add")->addEventListener("click", [](kui::Event&) {
        const int slot = firstFreeSlot();
        if (slot < 0) return;
        g.objs.push_back(makeObject(shapeIndex(kui::examples::controlValue(byId("shape"))), slot));
        g.sel = static_cast<int>(g.objs.size()) - 1;
        selectionChanged();
    });
    byId("remove")->addEventListener("click", [](kui::Event&) {
        if (g.sel < 0) return;
        g.view.call("destroyEntity", {integer(g.objs[g.sel].id)});
        g.objs.erase(g.objs.begin() + g.sel);
        g.sel = g.objs.empty() ? -1 : (g.sel > 0 ? g.sel - 1 : 0);
        selectionChanged();
    });
    byId("visible")->addEventListener("change", [](kui::Event&) {
        if (g.sel < 0) return;
        Obj& o = g.objs[g.sel];
        o.visible = kui::examples::controlChecked(byId("visible"));
        g.view.call(o.visible ? "addToScene" : "removeFromScene", {integer(o.id)});
        refresh();
    });
    byId("colour")->addEventListener("change", [](kui::Event&) {
        if (g.sel < 0) return;
        Obj& o = g.objs[g.sel];
        o.colour = colourIndex(kui::examples::controlValue(byId("colour")));
        applyColour(o);
        refresh();
    });
    byId("scale")->addEventListener("input", [](kui::Event&) {
        if (g.sel < 0) return;
        g.objs[g.sel].scalePct = static_cast<int>(sliderValue("scale"));
        place(g.objs[g.sel]);
        placeMarker();
        refresh();
    });
    byId("lift")->addEventListener("input", [](kui::Event&) {
        if (g.sel < 0) return;
        g.objs[g.sel].liftStep = static_cast<int>(sliderValue("lift"));
        place(g.objs[g.sel]);
        refresh();
    });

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
