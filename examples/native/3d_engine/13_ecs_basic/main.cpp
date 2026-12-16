// ECS 基础：扩展 kui_ext_3d 里有一个 ECS 世界（实体 = 带版本号的句柄，组件 = 挂在实体上的数据）。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (0, 2.6, 9) 看 (0, 0.9, 0)、夜空、一盏方向光；六个槽位在 x = -3.5 + 1.4 x 序号 的一排上，每个槽位一个盒子（红 / 橙 / 黄 / 绿 / 蓝 / 紫，边长 1），没有地面，所以 Boxes 恰是盒子数。
//   实体     Spawn 在选中的空槽位上建一个 ECS 实体（ecsCreateEntity，名字 slot-N），挂 Transform（位置 = 槽位 x、高度 = 1.2 x Raise 档位（0 / 1 / 2））与 Renderable（绑定一个新建的盒子渲染实体），
//            再 ecsStep(0) 让 RenderSync 把 Transform 写到盒子上。Destroy = ecsDestroyEntity：连带销毁 Renderable 绑定的渲染实体；Renderable 事先被摘掉的话渲染实体没人管，由宿主自己销毁。
//   组件     Transform / Renderable 按钮挂 / 摘组件（ecsAddComponent / ecsRemoveComponent）。摘掉 Renderable 后盒子留在场景里、不再被 Transform 驱动（Raise 改了 Transform，盒子不动）；
//            摘掉 Transform 后 RenderSync 也跳过这个实体（要同时有 Transform 与 Renderable 才会被驱动）。
//   读数     全部向 ECS 现读：Entities = ecsEntityCount，Matching = ecsQuery("Transform", "Renderable") 的数量、Query 一行是这些实体的名字（ecsQueryAt + ecsGetName），Boxes = getSceneStats 的渲染实体数；
//            实体清单的名字 / 句柄（「v 版本 # 下标」）/ 组件来自 ecsGetName / ecsHasComponent；Selected 一行是 ecsGetComponent 读回的 Transform 高度与盒子的真实世界高度（getEntityTransform）；
//            Destroyed 是最近一次销毁留下的旧句柄与 ecsIsAlive 的结果：槽位再次 Spawn 会复用下标，但版本号变大（销毁时加一、再创建时再加一），旧句柄永远失效。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <string>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/13_ecs_basic";
constexpr int kSlots = 6;

struct Colour { double r, g, b; };
constexpr Colour kColours[kSlots] = {{0.92, 0.24, 0.20}, {0.98, 0.58, 0.16}, {0.95, 0.82, 0.22},
                                     {0.22, 0.78, 0.42}, {0.18, 0.48, 0.95}, {0.55, 0.30, 0.92}};

struct Slot {
    std::int64_t entity = 0;  // ECS 实体句柄（0 = 槽位是空的）
    std::int64_t box = 0;     // 绑定的盒子渲染实体
    int level = 0;            // Raise 档位 0 / 1 / 2：Transform 的高度
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    Slot slot[kSlots];
    int sel = 0;
    std::int64_t lastDead = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setDisabled(const char* id, bool disabled) {
    if (disabled) byId(id)->setAttribute("disabled", ""); else byId(id)->removeAttribute("disabled");
}

// 两位小数、没有 "-0.00"。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

double slotX(int k) { return -3.5 + 1.4 * k; }

bool hasComp(std::int64_t entity, const char* name) {
    const auto values = g.view.call("ecsHasComponent", {integer(entity), text(name)}, 1);
    return !values.empty() && values[0].boolValue;
}

bool isAlive(std::int64_t entity) {
    const auto values = g.view.call("ecsIsAlive", {integer(entity)}, 1);
    return !values.empty() && values[0].boolValue;
}

// 句柄的高 32 位是版本、低 32 位是下标：「v1 #0」。
std::string idText(std::int64_t id) {
    return format("v%u #%u", static_cast<unsigned>((static_cast<std::uint64_t>(id) >> 32) & 0xffffffffu), static_cast<unsigned>(static_cast<std::uint64_t>(id) & 0xffffffffu));
}

void addTransform(int k) {
    g.view.call("ecsAddComponent", {integer(g.slot[k].entity), text("Transform"), num(slotX(k)), num(1.2 * g.slot[k].level), num(0.0),
                                    num(0.0), num(0.0), num(0.0), num(1.0), num(1.0), num(1.0), num(1.0)});
}

void addRenderable(int k) {
    g.view.call("ecsAddComponent", {integer(g.slot[k].entity), text("Renderable"), integer(g.slot[k].box)});
}

void step() { g.view.call("ecsStep", {num(0.0)}, 1); }

void spawn(int k) {
    Slot& s = g.slot[k];
    if (s.entity) return;
    s.box = g.view.id("createBox", {num(kColours[k].r), num(kColours[k].g), num(kColours[k].b)});
    s.entity = g.view.id("ecsCreateEntity", {text("slot-" + std::to_string(k + 1))});
    s.level = 0;
    addTransform(k);
    addRenderable(k);
    step();
}

void destroy(int k) {
    Slot& s = g.slot[k];
    if (!s.entity) return;
    const bool bound = hasComp(s.entity, "Renderable");
    g.view.call("ecsDestroyEntity", {integer(s.entity)}, 1);
    if (!bound) g.view.call("destroyEntity", {integer(s.box)}, 1);
    g.lastDead = s.entity;
    s = Slot{};
}

void refresh() {
    const auto count = g.view.call("ecsEntityCount", {}, 1);
    const auto matches = g.view.call("ecsQuery", {text("Transform"), text("Renderable")}, 1);
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "entities", std::to_string(intAt(count, 0)));
    setText(*g.doc, "matching", std::to_string(intAt(matches, 0)));
    setText(*g.doc, "boxes", std::to_string(intAt(stats, 0)));

    std::string names;
    for (std::int64_t i = 0; i < intAt(matches, 0); ++i) {
        const auto who = g.view.call("ecsQueryAt", {integer(i)}, 1);
        const auto name = g.view.call("ecsGetName", {integer(intAt(who, 0))}, 1);
        names += (names.empty() ? "" : " ") + stringAt(name, 0);
    }
    setText(*g.doc, "queryInfo", names.empty() ? "(none)" : names);

    for (int k = 0; k < kSlots; ++k) {
        const std::string n = std::to_string(k + 1);
        const Slot& s = g.slot[k];
        if (s.entity) {
            const auto name = g.view.call("ecsGetName", {integer(s.entity)}, 1);
            setText(*g.doc, ("eName" + n).c_str(), stringAt(name, 0));
            setText(*g.doc, ("eId" + n).c_str(), idText(s.entity));
            setText(*g.doc, ("eComp" + n).c_str(), std::string(hasComp(s.entity, "Transform") ? "T" : "-") + " " + (hasComp(s.entity, "Renderable") ? "R" : "-"));
        } else {
            setText(*g.doc, ("eName" + n).c_str(), "—");
            setText(*g.doc, ("eId" + n).c_str(), "—");
            setText(*g.doc, ("eComp" + n).c_str(), "empty");
        }
        byId(("row" + n).c_str())->setClassName(k == g.sel ? "erow selected" : "erow");
    }

    const Slot& s = g.slot[g.sel];
    setText(*g.doc, "selLabel", format("%d / %d", g.sel + 1, kSlots));
    if (!s.entity) {
        setText(*g.doc, "selInfo", format("slot %d is empty", g.sel + 1));
    } else {
        const auto name = g.view.call("ecsGetName", {integer(s.entity)}, 1);
        const auto transform = g.view.call("ecsGetComponent", {integer(s.entity), text("Transform")}, 10);
        const auto box = g.view.call("getEntityTransform", {integer(s.box)}, 10);
        std::string line = stringAt(name, 0) + " · ";
        line += transform.size() >= 3 ? format("Transform y %.2f", clean2(numberAt(transform, 1))) : std::string("no Transform");
        line += box.size() >= 3 ? format(" · box y %.2f", clean2(numberAt(box, 1))) : std::string(" · no box");
        setText(*g.doc, "selInfo", line);
    }
    setText(*g.doc, "deadInfo", g.lastDead ? idText(g.lastDead) + (isAlive(g.lastDead) ? " · alive: yes" : " · alive: no") : std::string("none yet"));

    const bool occupied = s.entity != 0;
    const bool hasT = occupied && hasComp(s.entity, "Transform");
    const bool hasR = occupied && hasComp(s.entity, "Renderable");
    setDisabled("spawn", occupied);
    setDisabled("destroy", !occupied);
    setDisabled("raise", !hasT);
    setDisabled("toggleTransform", !occupied);
    setDisabled("toggleRenderable", !occupied);
    setText(*g.doc, "toggleTransform", hasT || !occupied ? "Remove Transform" : "Add Transform");
    setText(*g.doc, "toggleRenderable", hasR || !occupied ? "Remove Renderable" : "Add Renderable");
}

void select(int k) {
    g.sel = (k % kSlots + kSlots) % kSlots;
    refresh();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Entity Lifecycle",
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
    g.view.call("setCameraLookAt", {num(0.0), num(2.6), num(9.0), num(0.0), num(0.9), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    for (int k = 0; k < 3; ++k) spawn(k);
    refresh();

    for (int k = 0; k < kSlots; ++k) {
        byId(("row" + std::to_string(k + 1)).c_str())->addEventListener("click", [k](kui::Event&) { select(k); });
    }
    byId("prev")->addEventListener("click", [](kui::Event&) { select(g.sel - 1); });
    byId("next")->addEventListener("click", [](kui::Event&) { select(g.sel + 1); });
    byId("spawn")->addEventListener("click", [](kui::Event&) { spawn(g.sel); refresh(); });
    byId("destroy")->addEventListener("click", [](kui::Event&) { destroy(g.sel); refresh(); });
    byId("raise")->addEventListener("click", [](kui::Event&) {
        Slot& s = g.slot[g.sel];
        if (!s.entity) return;
        s.level = (s.level + 1) % 3;
        addTransform(g.sel);  // 同名组件再 Add = 覆盖
        step();
        refresh();
    });
    byId("toggleTransform")->addEventListener("click", [](kui::Event&) {
        Slot& s = g.slot[g.sel];
        if (!s.entity) return;
        if (hasComp(s.entity, "Transform")) g.view.call("ecsRemoveComponent", {integer(s.entity), text("Transform")}, 1);
        else addTransform(g.sel);
        step();
        refresh();
    });
    byId("toggleRenderable")->addEventListener("click", [](kui::Event&) {
        Slot& s = g.slot[g.sel];
        if (!s.entity) return;
        if (hasComp(s.entity, "Renderable")) g.view.call("ecsRemoveComponent", {integer(s.entity), text("Renderable")}, 1);
        else addRenderable(g.sel);
        step();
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
