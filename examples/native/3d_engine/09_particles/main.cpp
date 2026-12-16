// 粒子：CPU 粒子发射器。扩展没有粒子系统，所以宿主维护一个 150 个小球的对象池（createSphere），每个粒子是池里的一个球：
// 出生 = 设颜色 + 写位置 + addToScene，死亡 = removeFromScene 回收。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   场景     相机 (4.4, 2.6, 5.4) 看 (0, 0.2, 0)、夜空、一盏方向光、平台（createBox 缩放 7.4 x 0.18 x 7.4，y = -0.82）、发射器（createCylinder，y = -0.58）、150 个粒子球（缩放 0.3，出生前都摘出场景）。
//   模拟     固定步长 dt = 1/60 秒。一步 = 先推进活着的粒子（vy -= g x dt；位置 += v x dt；年龄 + 1 步），年龄满了（Lifetime x 60 步）或高度落到 -0.58（粒子球落在平台上）就回收；
//            再按发射率出生新粒子（整数累加：每步 acc += Rate，acc >= 60 就出生一个并减 60，所以 Rate = 60 是每步一个）。运行时按真实经过的时间攒够 1/60 秒就走一步（每次最多 5 步），
//            暂停后 Step / Step x10 精确走 1 / 10 步，所以任何状态都可以确定地复现。
//   出生     第 k 个粒子（k 从 0 起，Clear 归零）：位置 (0, -0.4, 0)；水平方向角 = k x 2.399963229728653（黄金角），水平速度 = 2 x (0.3 + 0.7 x frac(k x 0.6180339887))，
//            竖直速度 = Speed x (0.8 + 0.2 x frac(k x 0.3819660113))；颜色按 k % 6 轮换。Burst 一次出生 24 个；Emit continuously 关掉后只有 Burst 出生粒子。
//   读数     Alive 是宿主的活粒子数，In scene 是向扩展读回的真实数目（getSceneStats，应该恒等于 Alive + 2：平台与发射器），Oldest 是最老的活粒子在扩展里的世界位置（getEntityTransform）；
//            Time / Totals 是宿主的步数与出生 / 回收累计。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <chrono>
#include <cmath>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"
#include "../../extension/_find_extensions_dir.h"
#include "../three_d_host.h"

namespace {

using namespace kui::examples::three_d;

constexpr const char* kEntryId = "native/3d_engine/09_particles";
constexpr int kPool = 150;
constexpr double kDt = 1.0 / 60.0;
constexpr double kFloorY = -0.58;

constexpr double kPalette[6][3] = {{0.18, 0.82, 1.00}, {0.28, 0.58, 1.00}, {0.58, 0.38, 1.00}, {0.94, 0.34, 0.82}, {1.00, 0.54, 0.24}, {0.98, 0.82, 0.28}};

struct Particle {
    bool alive = false;
    long index = 0;       // 出生序号
    int ageSteps = 0;
    double x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0;
};

struct State {
    kui::Document* doc = nullptr;
    View view;
    std::int64_t ids[kPool] = {};
    Particle pool[kPool];
    long spawned = 0;       // 下一个出生序号
    long recycled = 0;
    long steps = 0;
    int emitAcc = 0;
    bool running = true;
    double accum = 0.0;
    std::chrono::steady_clock::time_point last;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }
double sliderValue(const char* id) { return std::atof(kui::examples::controlValue(byId(id)).c_str()); }

// 两位小数、没有 "-0.00"：先四舍五入到两位，-0 并成 +0。
double clean2(double v) {
    v = std::round(v * 100.0) / 100.0;
    return v == 0.0 ? 0.0 : v;
}

double frac(double v) { return v - std::floor(v); }

int aliveCount() {
    int n = 0;
    for (const auto& p : g.pool) n += p.alive ? 1 : 0;
    return n;
}

void writeTransform(int slot) {
    const Particle& p = g.pool[slot];
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    setTransform(g.view, g.ids[slot], p.x, p.y, p.z, identity, 0.3, 0.3, 0.3);
}

void spawn() {
    int slot = -1;
    for (int i = 0; i < kPool; ++i) {
        if (!g.pool[i].alive) { slot = i; break; }
    }
    if (slot < 0) return;                       // 池空了：这一个不出生（也不占序号）
    const long k = g.spawned++;
    Particle& p = g.pool[slot];
    const double theta = static_cast<double>(k) * 2.399963229728653;
    const double horizontal = 2.0 * (0.3 + 0.7 * frac(static_cast<double>(k) * 0.6180339887));
    p.alive = true;
    p.index = k;
    p.ageSteps = 0;
    p.x = 0.0; p.y = -0.4; p.z = 0.0;
    p.vx = horizontal * std::cos(theta);
    p.vz = horizontal * std::sin(theta);
    p.vy = sliderValue("speed") * (0.8 + 0.2 * frac(static_cast<double>(k) * 0.3819660113));
    const double* c = kPalette[k % 6];
    g.view.call("setMaterialProperties", {integer(g.ids[slot]), num(c[0]), num(c[1]), num(c[2]), num(0.0), num(0.4)});
    writeTransform(slot);
    g.view.call("addToScene", {integer(g.ids[slot])});
}

void kill(int slot) {
    g.pool[slot].alive = false;
    ++g.recycled;
    g.view.call("removeFromScene", {integer(g.ids[slot])});
}

// 固定步长走一步：先推进活着的粒子，再出生新的。
void stepOnce() {
    const double gravity = sliderValue("gravity");
    const int lifeSteps = static_cast<int>(std::lround(sliderValue("life") * 60.0));
    for (int i = 0; i < kPool; ++i) {
        Particle& p = g.pool[i];
        if (!p.alive) continue;
        p.vy -= gravity * kDt;
        p.x += p.vx * kDt;
        p.y += p.vy * kDt;
        p.z += p.vz * kDt;
        ++p.ageSteps;
        if (p.ageSteps >= lifeSteps || p.y <= kFloorY) {
            kill(i);
        } else {
            writeTransform(i);
        }
    }
    if (kui::examples::controlChecked(byId("emit"))) {
        g.emitAcc += static_cast<int>(sliderValue("rate"));
        while (g.emitAcc >= 60) {
            g.emitAcc -= 60;
            spawn();
        }
    }
    ++g.steps;
}

void refresh() {
    const auto stats = g.view.call("getSceneStats", {}, 8);
    setText(*g.doc, "alive", std::to_string(aliveCount()));
    setText(*g.doc, "inScene", std::to_string(intAt(stats, 1)));
    setText(*g.doc, "frames", std::to_string(intAt(stats, 7)));
    setText(*g.doc, "timeInfo", format("%.2f s · %ld steps", static_cast<double>(g.steps) / 60.0, g.steps));
    setText(*g.doc, "totals", format("emitted %ld · recycled %ld", g.spawned, g.recycled));
    int oldest = -1;
    for (int i = 0; i < kPool; ++i) {
        if (g.pool[i].alive && (oldest < 0 || g.pool[i].index < g.pool[oldest].index)) oldest = i;
    }
    if (oldest < 0) {
        setText(*g.doc, "oldest", "—");
    } else {
        const auto xf = g.view.call("getEntityTransform", {integer(g.ids[oldest])}, 10);
        if (xf.size() >= 10) {
            setText(*g.doc, "oldest", format("#%ld · age %.2f s · %.2f, %.2f, %.2f", g.pool[oldest].index, g.pool[oldest].ageSteps / 60.0,
                                              clean2(numberAt(xf, 0)), clean2(numberAt(xf, 1)), clean2(numberAt(xf, 2))));
        }
    }
    setText(*g.doc, "rateVal", format("%.0f/s", sliderValue("rate")));
    setText(*g.doc, "lifeVal", format("%.1f s", sliderValue("life")));
    setText(*g.doc, "speedVal", format("%.0f", sliderValue("speed")));
    setText(*g.doc, "gravityVal", format("%.0f", sliderValue("gravity")));
}

void setRunning(bool running) {
    g.running = running;
    g.accum = 0.0;
    g.last = std::chrono::steady_clock::now();
    setText(*g.doc, "toggle", running ? "Pause" : "Play");
    setText(*g.doc, "state", running ? "Running" : "Paused");
    byId("state")->setClassName(running ? "kx-tag kx-tag-success" : "kx-tag kx-tag-warning");
    for (const char* id : {"step", "step10"}) {
        if (running) byId(id)->setAttribute("disabled", ""); else byId(id)->removeAttribute("disabled");
    }
}

void clearAll() {
    for (int i = 0; i < kPool; ++i) {
        if (g.pool[i].alive) g.view.call("removeFromScene", {integer(g.ids[i])});
        g.pool[i] = Particle();
    }
    g.spawned = g.recycled = g.steps = 0;
    g.emitAcc = 0;
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Particles",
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
    g.view.call("setCameraLookAt", {num(4.4), num(2.6), num(5.4), num(0.0), num(0.2), num(0.0)});
    g.view.call("setSkyboxColor", {num(0.02), num(0.035), num(0.08)});
    g.view.call("createDirectionalLight", {num(1.0), num(0.95), num(0.88), num(70000.0), num(-0.6), num(-1.0), num(-0.4)});
    const double identity[4] = {0.0, 0.0, 0.0, 1.0};
    const std::int64_t platform = g.view.id("createBox", {num(0.07), num(0.10), num(0.18)});
    setTransform(g.view, platform, 0.0, -0.82, 0.0, identity, 7.4, 0.18, 7.4);
    const std::int64_t emitter = g.view.id("createCylinder", {num(0.10), num(0.72), num(0.96)});
    setTransform(g.view, emitter, 0.0, -0.58, 0.0, identity, 0.72, 0.24, 0.72);
    for (int i = 0; i < kPool; ++i) {
        g.ids[i] = g.view.id("createSphere", {num(1.0), num(1.0), num(1.0)});
        g.view.call("removeFromScene", {integer(g.ids[i])});
    }
    g.last = std::chrono::steady_clock::now();
    refresh();

    byId("toggle")->addEventListener("click", [](kui::Event&) { setRunning(!g.running); });
    byId("step")->addEventListener("click", [](kui::Event&) { stepOnce(); refresh(); });
    byId("step10")->addEventListener("click", [](kui::Event&) {
        for (int i = 0; i < 10; ++i) stepOnce();
        refresh();
    });
    byId("burst")->addEventListener("click", [](kui::Event&) {
        for (int i = 0; i < 24; ++i) spawn();
        refresh();
    });
    byId("clear")->addEventListener("click", [](kui::Event&) { clearAll(); refresh(); });
    for (const char* id : {"rate", "life", "speed", "gravity"}) {
        byId(id)->addEventListener("input", [](kui::Event&) { refresh(); });
    }

    kui::Platform::setInterval([]() {
        const auto now = std::chrono::steady_clock::now();
        double dt = std::chrono::duration<double>(now - g.last).count();
        g.last = now;
        if (g.running) {
            g.accum += dt;
            int n = 0;
            while (g.accum >= kDt && n < 5) {
                stepOnce();
                g.accum -= kDt;
                ++n;
            }
            if (g.accum > kDt) g.accum = 0.0;
        }
        refresh();
    }, 33);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText(*g.doc, "themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
