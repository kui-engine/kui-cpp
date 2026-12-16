// Frameless Window App：声明式的无边框应用外壳。窗口按普通窗口创建，页面根元素上的 frameless / shadow / sizeable 三个属性在加载时
// 把它变成无边框、带阴影、边缘可缩放的窗口（native/frameless/01 用 WindowConfig 与运行时 API 做同一件事，这里宿主不碰窗口样式）。
// 整页就是一个应用：标题栏（-kui-app-region: drag，中间的搜索框与右边三个窗口按钮是 no-drag）、左侧导航（切换内容区）、状态栏（拖拽区，右边主题按钮 no-drag）。
// 宿主接管三个窗口按钮（最小化、最大化 / 还原、关闭请求），在窗口的 resize / move / focus 事件里读回窗口真实状态：Window 面板写框架 / 阴影 / 边缘缩放
// （页面属性生效的证据）、状态与尺寸，状态栏写「状态 · 宽 × 高」，最大化按钮的图标类与 title 跟着状态换。搜索框按文字过滤收件箱，导航上的数字是剩下几条。
// 先隐藏建窗、加载页面并画好一帧再显示，避免显示出来的第一帧是白的。
#include <kui/kui.h>

#include <functional>
#include <string>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/frameless_window";
const char* const kPanels[] = {"inbox", "window", "about"};

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;

kui::Element* byId(const std::string& id) { return g_doc->getElementById(id); }

void setText(const std::string& id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void readWindow() {
    setText("frameText", g_window->isFrameless() ? "Frameless" : "Framed");
    setText("shadowText", g_window->hasFramelessShadow() ? "On" : "Off");
    setText("edgeText", g_window->isFramelessSizeable() ? "Resizable" : "Fixed");
    const std::string size = std::to_string(g_window->width()) + " × " + std::to_string(g_window->height());
    setText("sizeText", size);
    const bool maximized = g_window->isMaximized();
    const std::string state = g_window->isMinimized() ? "Minimized" : (maximized ? "Maximized" : "Normal");
    setText("stateText", state);
    setText("statusText", state + " · " + size);
    byId("maxIcon")->setClassName(maximized ? "ico ico-restore" : "ico ico-max");
    const char* maxTitle = maximized ? "Restore" : "Maximize";
    byId("btn-max")->setAttribute("title", maxTitle);
    byId("btn-max")->setAttribute("aria-label", maxTitle);
}

void showPanel(const std::string& name) {
    for (const char* panel : kPanels) {
        const bool on = name == panel;
        byId(std::string("nav-") + panel)->setClassName(on ? "nav-item active" : "nav-item");
        byId(std::string("panel-") + panel)->setClassName(on ? "panel" : "panel kx-hidden");
    }
}

std::string lower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

std::string trim(const std::string& text) {
    const auto a = text.find_first_not_of(' ');
    if (a == std::string::npos) return {};
    return text.substr(a, text.find_last_not_of(' ') - a + 1);
}

// 收件箱过滤：每条消息的 data-text（小写）包含查询（去掉前后空格、转小写）就显示；导航上的标签写剩下几条。
void filterInbox() {
    const std::string query = lower(trim(kui::examples::controlValue(byId("search"))));
    auto messages = byId("panel-inbox")->querySelectorAll(".msg");
    int shown = 0;
#ifdef KUI_CPP_WRAPPER
    for (auto& message : messages) {
        kui::Element* element = message.get();
#else
    for (kui::u32 i = 0; i < messages->length(); ++i) {
        auto* element = static_cast<kui::Element*>(messages->item(i));
#endif
        const bool match = query.empty() || std::string(element->getAttribute("data-text")).find(query) != std::string::npos;
        element->setClassName(match ? "msg" : "msg hidden");
        if (match) ++shown;
    }
    setText("inboxCount", std::to_string(shown));
}

void on(const std::string& id, const char* event, std::function<void()> fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event&) { fn(); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title   = "KUI — Frameless Window App",
        .width   = 800,
        .height  = 600,
        .visible = false,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();
    g_doc = doc;
    g_window = window.get();

    // 隐藏状态下先画好一帧（页面属性也在这时把窗口变成无边框），再显示。
    window->processFrame();
    window->show();
    readWindow();

    for (const char* name : {"resize", "move", "focus"}) {
        window->addEventListener(name, [](kui::Event&) { readWindow(); });
    }

    on("btn-min", "click", [] { g_window->minimize(); });
    on("btn-max", "click", [] {
        if (g_window->isMaximized()) g_window->restore();
        else g_window->maximize();
    });
    on("btn-close", "click", [] { g_window->requestClose(); });

    for (const char* panel : kPanels) {
        const std::string name = panel;
        on(std::string("nav-") + panel, "click", [name] { showPanel(name); });
    }
    on("search", "input", [] { filterInbox(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    on("themeBtn", "click", [] {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
