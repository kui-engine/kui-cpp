// 窗口级事件：窗口自己的事件不走 DOM，用 Window::addEventListener 监听——focus / blur（应用激活 / 失活）、focusin / focusout（键盘焦点）、resize、
// movestart / move / moveend（拖动窗口）、dragregionpointerdown（在拖拽区按下，不用拖动）、close（可取消）。窗口是无边框的（-kui-app-region 只在无边框窗口里生效），
// 标题栏是页面自己画的：整条声明为拖拽区，三个按钮（最小化 / 最大化·还原 / 关闭）声明为 no-drag。
// 页面左边的表给每种事件计数并高亮最近一次；右边的「Window state」由事件算出（应用是否激活、是否在拖动、尺寸、位置、最小化 / 最大化）；下面是带序号的日志
// （最新在前，最多 8 行；move 与 resize 连发，只计数不写日志）。「Block close requests」勾上后，close 事件里 preventDefault() 否决关闭并写日志——
// 自绘的关闭按钮调 Window::requestClose()：它走与系统关闭请求（Alt+F4、任务栏）同一条裁决，先派发可取消的 close 事件，所以勾着时自绘关闭按钮与系统的关闭请求一样被否决、
// 没勾时才真的关窗口（Window::close() 是强制关闭，不派发 close 事件、不可否决，决定已经做了才用它）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/platform/07_window_events";
constexpr int kLogMax = 8;
constexpr int kEventCount = 10;
const char* const kEventNames[kEventCount] = {"focus", "blur", "focusin", "focusout", "resize", "movestart", "move", "moveend", "dragregionpointerdown", "close"};

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;
int g_counts[kEventCount] = {};
int g_hot = -1;                     // 最近一次事件的下标
int g_logSeq = 0;
std::vector<std::string> g_log;     // 最新在前

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const std::string& id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id.c_str())) element->setTextContent(text);
}

bool blockClose() { return kui::examples::controlChecked(byId("blockClose")); }

void logLine(const std::string& message) {
    ++g_logSeq;
    g_log.insert(g_log.begin(), "[" + std::to_string(g_logSeq) + "] " + message);
    if (static_cast<int>(g_log.size()) > kLogMax) g_log.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g_log.size(); ++i) {
        if (i) joined += "\n";
        joined += g_log[i];
    }
    setText("log", joined);
}

// 窗口的尺寸 / 位置 / 状态现在是什么（resize、move、焦点变化时都重读一遍，最大化与最小化只会带来 resize 与焦点事件）。
void readWindow() {
    setText("sizeText", std::to_string(g_window->width()) + " × " + std::to_string(g_window->height()));
    const auto position = g_window->position();
    setText("posText", std::to_string(static_cast<int>(position.x)) + ", " + std::to_string(static_cast<int>(position.y)));
    setText("stateText", g_window->isMinimized() ? "Minimized" : (g_window->isMaximized() ? "Maximized" : "Normal"));
}

void markHot(int index) {
    if (g_hot >= 0 && g_hot != index) byId((std::string("row-") + kEventNames[g_hot]).c_str())->setClassName("");
    g_hot = index;
    byId((std::string("row-") + kEventNames[index]).c_str())->setClassName("hot");
}

void onWindowEvent(int index, kui::Event& e) {
    const std::string name = kEventNames[index];
    ++g_counts[index];
    setText("n-" + name, std::to_string(g_counts[index]));
    markHot(index);
    if (name == "focus") {
        setText("focusState", "Active");
        logLine("focus - application activated");
        readWindow();
    } else if (name == "blur") {
        setText("focusState", "Inactive");
        logLine("blur - application deactivated");
    } else if (name == "focusin") {
        logLine("focusin - keyboard focus gained");
    } else if (name == "focusout") {
        logLine("focusout - keyboard focus lost");
        readWindow();
    } else if (name == "resize" || name == "move") {
        readWindow();
    } else if (name == "movestart") {
        setText("moveState", "dragging");
        logLine("movestart - window drag begins");
    } else if (name == "moveend") {
        setText("moveState", "idle");
        logLine("moveend - window drag ends");
        readWindow();
    } else if (name == "dragregionpointerdown") {
        logLine("dragregionpointerdown - title bar pressed");
    } else if (name == "close") {
        if (blockClose()) {
            e.preventDefault();
            logLine("close - close requested (blocked)");
        } else {
            logLine("close - close requested (allowed)");
        }
    }
}

} // namespace

int main() {
    kui::Platform::init();

    // -kui-app-region 只在无边框窗口里生效，所以用无边框窗口 + 页面自绘的标题栏。
    kui::WindowConfig config;
    config.title     = "KUI — Window Events";
    config.width     = 800;
    config.height    = 600;
    config.frameless = true;
    config.shadow    = true;
    config.sizeable  = true;
    auto window = kui::Window::create(config);
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    g_window = window.get();
    setText("focusState", window->hasFocus() ? "Active" : "Inactive");
    readWindow();
    logLine("ready - try dragging the title bar or switching windows");

    for (int i = 0; i < kEventCount; ++i) {
        window->addEventListener(kEventNames[i], [i](kui::Event& e) { onWindowEvent(i, e); });
    }

    byId("btn-min")->addEventListener("click", [](kui::Event&) { g_window->minimize(); });
    byId("btn-max")->addEventListener("click", [](kui::Event&) {
        if (g_window->isMaximized()) g_window->restore();
        else g_window->maximize();
    });
    byId("btn-close")->addEventListener("click", [](kui::Event&) { g_window->requestClose(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
