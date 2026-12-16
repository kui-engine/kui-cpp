// 多窗口定位：一个控制窗口（Controller）加三个卫星窗口，演示用代码摆放窗口：Window::setPosition / resize 用屏幕坐标，位置与大小从窗口自己的 move / resize 事件读回
// （旧版只开一个窗口，位置靠 200ms 轮询，「配置网格」只是说明文字）。
//   * 控制窗口的「桌面地图」把主显示器工作区（Platform::primaryMonitor().workArea）按比例缩小，四个窗口各画一个矩形，窗口一动（包括被鼠标拖动）矩形就跟着动；
//     下面的表格逐行列出每个窗口的创建选项、位置与大小；
//   * 卫星窗口的创建选项（WindowConfig）：Satellite 2 是固定大小（resizable = false：用户拖不了边缘、没有最大化按钮，但代码照样能 resize 它），
//     并带尺寸限制 minWidth / minHeight = 240 × 160、maxWidth / maxHeight = 360 × 260（客户区，创建时就生效，Window::resize 也夹进这个范围）；另外两个是自由大小；
//   * 版面按钮都从控制窗口当前的位置算起：Cascade（卫星斜着错开放在右边）、Column（竖着排在右边）、Row（横着排在下面）；Center 把控制窗口摆到工作区正中（按客户区尺寸算）；
//     Resize all 让三个卫星都 resize(600, 400)——自由大小的两个变 600×400，固定大小的那个（resizable = false 只管用户拖，不管代码）被尺寸限制夹成 360×260，
//     表格里读回的是实际大小；Reset 回到启动时的摆法与尺寸；
//   * 卫星窗口自己的页面显示它的创建选项、位置与大小；关掉一个卫星（Close 或系统的关闭请求）表格里那一行划掉、地图上的矩形消失，版面按钮跳过它；
//     「Close all」（控制窗口的 requestClose）关闭时先把还开着的卫星强制关掉。
// 一张 page.html 在四个窗口里各载入一份，宿主给根元素设 data-role（controller / satellite）。多窗口的 DevTools 约定：第 N 个窗口（创建顺序）在 KUI_EXAMPLE_DEVTOOLS_PORT + N - 1 上。
// 页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <memory>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/multiwindow/04_window_positions";
constexpr int kWindowCount = 4;          // 0 = 控制窗口，1～3 = 卫星
constexpr int kControllerWidth = 560;
constexpr int kControllerHeight = 480;
constexpr int kSatelliteWidth = 280;
constexpr int kSatelliteHeight = 200;
constexpr int kMapMaxWidth = 320;
constexpr int kMapMaxHeight = 180;

struct Pane {
    kui::Window* window = nullptr;
    kui::Document* doc = nullptr;
    bool open = true;
};
Pane g_panes[kWindowCount];
int g_workX = 0, g_workY = 0, g_workW = 1, g_workH = 1;   // 主显示器工作区
int g_mapW = kMapMaxWidth, g_mapH = kMapMaxHeight;         // 桌面地图的像素大小（与工作区同比例）

const char* const kConfigText[kWindowCount] = {"Free size", "Free size", "Fixed size, limits 240 × 160 – 360 × 260", "Free size"};

std::string pointText(int x, int y) { return std::to_string(x) + ", " + std::to_string(y); }
std::string sizeText(int w, int h) { return std::to_string(w) + " × " + std::to_string(h); }

void setText(kui::Document* doc, const std::string& id, const std::string& text) {
    if (auto* element = doc->getElementById(id.c_str())) element->setTextContent(text);
}

int posX(int i) { return static_cast<int>(g_panes[i].window->position().x); }
int posY(int i) { return static_cast<int>(g_panes[i].window->position().y); }

// 把窗口 i 的位置与大小写进控制窗口（表格一行 + 地图上的矩形）与它自己的页面（卫星）。窗口已关就划掉这一行、藏起矩形。
void refresh(int i) {
    Pane& pane = g_panes[i];
    kui::Document* controller = g_panes[0].doc;
    const std::string index = std::to_string(i);
    auto* row = controller->getElementById(("row-" + index).c_str());
    auto* rect = controller->getElementById(("rect-" + index).c_str());
    if (!pane.open) {
        if (g_panes[0].open) {
            row->setClassName("gone");
            setText(controller, "pos-" + index, "closed");
            setText(controller, "size-" + index, "-");
            rect->setClassName(std::string("rect r") + index + " gone");
        }
        return;
    }
    const int x = posX(i), y = posY(i);
    const int w = static_cast<int>(pane.window->width()), h = static_cast<int>(pane.window->height());
    row->setClassName("");
    setText(controller, "pos-" + index, pointText(x, y));
    setText(controller, "size-" + index, sizeText(w, h));
    // 地图：把工作区缩到 g_mapW × g_mapH，窗口按同一比例画（整数运算）。
    rect->setClassName(std::string("rect r") + index);
    rect->setAttribute("style", "left: " + std::to_string((x - g_workX) * g_mapW / g_workW) + "px; top: " + std::to_string((y - g_workY) * g_mapH / g_workH) +
                                    "px; width: " + std::to_string(w * g_mapW / g_workW) + "px; height: " + std::to_string(h * g_mapH / g_workH) + "px");
    if (i > 0) {
        setText(pane.doc, "satPos", pointText(x, y));
        setText(pane.doc, "satSize", sizeText(w, h));
    }
}

void refreshAll() {
    for (int i = 0; i < kWindowCount; ++i) refresh(i);
}

void lastAction(const char* name) { setText(g_panes[0].doc, "layoutName", name); }

// 版面：都从控制窗口当前的位置与客户区大小算起；跳过已经关掉的卫星。
void cascade() {
    const int cx = posX(0), cy = posY(0), cw = static_cast<int>(g_panes[0].window->width());
    for (int k = 1; k < kWindowCount; ++k) {
        if (g_panes[k].open) g_panes[k].window->setPosition(cx + cw + 24 + 36 * (k - 1), cy + 36 * (k - 1));
    }
}

void column() {
    const int cx = posX(0), cy = posY(0), cw = static_cast<int>(g_panes[0].window->width());
    for (int k = 1; k < kWindowCount; ++k) {
        if (g_panes[k].open) g_panes[k].window->setPosition(cx + cw + 24, cy + (static_cast<int>(g_panes[k].window->height()) + 16) * (k - 1));
    }
}

void row() {
    const int cx = posX(0), cy = posY(0), ch = static_cast<int>(g_panes[0].window->height());
    for (int k = 1; k < kWindowCount; ++k) {
        if (g_panes[k].open) g_panes[k].window->setPosition(cx + (static_cast<int>(g_panes[k].window->width()) + 16) * (k - 1), cy + ch + 24);
    }
}

void center() {
    const int cw = static_cast<int>(g_panes[0].window->width()), ch = static_cast<int>(g_panes[0].window->height());
    g_panes[0].window->setPosition(g_workX + (g_workW - cw) / 2, g_workY + (g_workH - ch) / 2);
}

void resizeAll() {
    for (int k = 1; k < kWindowCount; ++k) {
        if (g_panes[k].open) g_panes[k].window->resize(600, 400);
    }
}

void reset() {
    g_panes[0].window->setPosition(g_workX + 40, g_workY + 40);
    for (int k = 1; k < kWindowCount; ++k) {
        if (g_panes[k].open) g_panes[k].window->resize(kSatelliteWidth, kSatelliteHeight);
    }
    cascade();
}

} // namespace

int main() {
    kui::Platform::init();

    const auto monitor = kui::Platform::primaryMonitor();
    g_workX = static_cast<int>(monitor.workArea.x);
    g_workY = static_cast<int>(monitor.workArea.y);
    g_workW = static_cast<int>(monitor.workArea.width) > 0 ? static_cast<int>(monitor.workArea.width) : 1;
    g_workH = static_cast<int>(monitor.workArea.height) > 0 ? static_cast<int>(monitor.workArea.height) : 1;
    // 地图与工作区同比例：先按最大宽度，高度超了就按最大高度（整数运算）。
    g_mapW = kMapMaxWidth;
    g_mapH = g_mapW * g_workH / g_workW;
    if (g_mapH > kMapMaxHeight) {
        g_mapH = kMapMaxHeight;
        g_mapW = g_mapH * g_workW / g_workH;
    }

    // 窗口：控制窗口 + 三个卫星，各用不同的创建选项。
    kui::WindowConfig configs[kWindowCount];
    configs[0].title = "KUI — Window Positions";
    configs[0].width = kControllerWidth;
    configs[0].height = kControllerHeight;
    for (int k = 1; k < kWindowCount; ++k) {
        configs[k].title = "KUI — Satellite " + std::to_string(k);
        configs[k].width = kSatelliteWidth;
        configs[k].height = kSatelliteHeight;
    }
    configs[2].resizable = false;
    // Satellite 2 还带尺寸限制（客户区）：创建时就生效，之后 resize 超出范围会被夹进来。
    configs[2].minWidth = 240;
    configs[2].minHeight = 160;
    configs[2].maxWidth = 360;
    configs[2].maxHeight = 260;

    kui::Unique<kui::Window> windows[kWindowCount];
    std::unique_ptr<kui::examples::TestHooks> hooks[kWindowCount];
    for (int i = 0; i < kWindowCount; ++i) {
        windows[i] = kui::Window::create(configs[i]);
        hooks[i] = std::make_unique<kui::examples::TestHooks>(*windows[i], i + 1);
        g_panes[i].window = windows[i].get();
        g_panes[i].doc = windows[i]->document();
    }
    for (int i = 0; i < kWindowCount; ++i) {
        if (!kui::examples::loadExamplePage(*g_panes[i].doc, kEntryId)) return 2;
        g_panes[i].doc->documentElement()->setAttribute("data-role", i == 0 ? "controller" : "satellite");
        if (i > 0) {
            setText(g_panes[i].doc, "satTitle", "Satellite " + std::to_string(i));
            setText(g_panes[i].doc, "satConfig", kConfigText[i]);
        }
    }
    for (auto& hook : hooks) hook->start();

    // 控制窗口的页面：工作区、地图大小、初始摆法。
    kui::Document* doc = g_panes[0].doc;
    setText(doc, "workArea", pointText(g_workX, g_workY) + " · " + sizeText(g_workW, g_workH));
    doc->getElementById("map")->setAttribute("style", "width: " + std::to_string(g_mapW) + "px; height: " + std::to_string(g_mapH) + "px");
    g_panes[0].window->setPosition(g_workX + 40, g_workY + 40);
    cascade();
    lastAction("Cascade");
    refreshAll();

    for (int i = 0; i < kWindowCount; ++i) {
        for (const char* name : {"move", "resize"}) {
            g_panes[i].window->addEventListener(name, [i](kui::Event&) {
                if (g_panes[i].open) refresh(i);
            });
        }
    }
    for (int i = 1; i < kWindowCount; ++i) {
        // 卫星窗口关闭（Close 按钮、系统的关闭请求）：表格划掉、矩形消失。
        g_panes[i].window->addEventListener("close", [i](kui::Event&) {
            g_panes[i].open = false;
            refresh(i);
        });
        g_panes[i].doc->getElementById("satClose")->addEventListener("click", [i](kui::Event&) {
            if (g_panes[i].open) g_panes[i].window->requestClose();
        });
    }
    // 控制窗口关闭（没人否决）：先把还开着的卫星强制关掉。
    g_panes[0].window->addEventListener("close", [](kui::Event&) {
        for (int k = 1; k < kWindowCount; ++k) {
            if (!g_panes[k].open) continue;
            g_panes[k].open = false;
            g_panes[k].window->close();
        }
        g_panes[0].open = false;
    });

    doc->getElementById("cascadeBtn")->addEventListener("click", [](kui::Event&) { cascade(); lastAction("Cascade"); });
    doc->getElementById("columnBtn")->addEventListener("click", [](kui::Event&) { column(); lastAction("Column"); });
    doc->getElementById("rowBtn")->addEventListener("click", [](kui::Event&) { row(); lastAction("Row"); });
    doc->getElementById("centerBtn")->addEventListener("click", [](kui::Event&) { center(); lastAction("Center"); });
    doc->getElementById("resizeBtn")->addEventListener("click", [](kui::Event&) { resizeAll(); lastAction("Resize all"); });
    doc->getElementById("resetBtn")->addEventListener("click", [](kui::Event&) { reset(); lastAction("Reset"); });
    doc->getElementById("closeBtn")->addEventListener("click", [](kui::Event&) { g_panes[0].window->requestClose(); });

    // 主题：控制窗口切换，所有还开着的卫星窗口跟着换。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_panes[0].doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        const std::string next = dark ? "light" : "dark";
        root->setAttribute("data-theme", next);
        setText(g_panes[0].doc, "themeBtn", dark ? "Dark theme" : "Light theme");
        for (int k = 1; k < kWindowCount; ++k) {
            if (g_panes[k].open) g_panes[k].doc->documentElement()->setAttribute("data-theme", next);
        }
    });

    return kui::Platform::run();
}
