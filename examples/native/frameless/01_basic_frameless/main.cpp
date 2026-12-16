// 无边框窗口：系统不画标题栏和边框，标题栏由页面自己画——整条是拖拽区（-kui-app-region: drag，拖它移动窗口），最小化 / 最大化·还原 / 关闭三个按钮是 no-drag，
// 窗口边缘可以直接拖着改大小（frameless + shadow + sizeable）。页面右边的「Window」读回窗口的真实状态（边框模式、尺寸、位置、最小化 / 最大化），
// 窗口自己的 resize / move / focus 事件到来时重读。
// 关闭前确认是这个示例的重点：自绘的关闭按钮调 Window::requestClose()——它走与系统关闭请求（Alt+F4、任务栏）同一条裁决，先问 onClose、再派发可取消的 close 窗口事件。
// 笔记里有没有保存的修改时，close 事件的监听器 preventDefault() 否决这次关闭，页面里弹出「Discard unsaved changes?」确认；
// 点 Discard and close 才调 Window::close()（强制关闭：决定已经做了，不再问）。没有未保存的修改时关闭请求直接放行。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/frameless/01_basic_frameless";

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;
std::string g_saved;      // 最近一次保存的文字
bool g_dirty = false;     // 笔记现在的文字与保存的不一样

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 窗口的边框模式 / 尺寸 / 位置 / 状态现在是什么（resize、move、focus 时都重读一遍；最大化与还原只会带来 resize）。
void readWindow() {
    setText("frameText", g_window->isFrameless() ? "Frameless" : "Framed");
    setText("shadowText", g_window->hasFramelessShadow() ? "On" : "Off");
    setText("edgeText", g_window->isFramelessSizeable() ? "Resizable" : "Fixed");
    setText("sizeText", std::to_string(g_window->width()) + " × " + std::to_string(g_window->height()));
    const auto position = g_window->position();
    setText("posText", std::to_string(static_cast<int>(position.x)) + ", " + std::to_string(static_cast<int>(position.y)));
    const bool maximized = g_window->isMaximized();
    setText("stateText", g_window->isMinimized() ? "Minimized" : (maximized ? "Maximized" : "Normal"));
    // 最大化时按钮换成「还原」图标与提示。
    byId("maxIcon")->setClassName(maximized ? "ico ico-restore" : "ico ico-max");
    const char* maxTitle = maximized ? "Restore" : "Maximize";
    byId("btn-max")->setAttribute("title", maxTitle);
    byId("btn-max")->setAttribute("aria-label", maxTitle);
}

void showConfirm(bool show) { byId("confirm")->setClassName(show ? "scrim" : "scrim kx-hidden"); }

// 笔记与上次保存的是否一致：决定标签、Save 按钮是否可点。
void refreshSave() {
    g_dirty = kui::examples::controlValue(byId("note")) != g_saved;
    auto* tag = byId("saveState");
    tag->setClassName(g_dirty ? "kx-tag kx-tag-warning" : "kx-tag kx-tag-success");
    tag->setTextContent(g_dirty ? "Unsaved changes" : "All changes saved");
    auto* save = byId("saveBtn");
    if (g_dirty) save->removeAttribute("disabled");
    else save->setAttribute("disabled", "");
}

} // namespace

int main() {
    kui::Platform::init();

    kui::WindowConfig config;
    config.title     = "KUI — Frameless Window";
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
    readWindow();
    refreshSave();

    for (const char* name : {"resize", "move", "focus"}) {
        window->addEventListener(name, [](kui::Event&) { readWindow(); });
    }

    // 关闭请求（自绘的关闭按钮、Alt+F4、任务栏都走这里）：有未保存的修改就否决，页面里弹确认。
    window->addEventListener("close", [](kui::Event& e) {
        if (!g_dirty) return;
        e.preventDefault();
        showConfirm(true);
        setText("closeNote", "Close blocked: the note has unsaved changes.");
    });

    byId("note")->addEventListener("input", [](kui::Event&) { refreshSave(); });
    byId("saveBtn")->addEventListener("click", [](kui::Event&) {
        g_saved = kui::examples::controlValue(byId("note"));
        refreshSave();
        showConfirm(false);
        setText("closeNote", "");
    });
    byId("keepBtn")->addEventListener("click", [](kui::Event&) {
        showConfirm(false);
        setText("closeNote", "");
    });
    byId("discardBtn")->addEventListener("click", [](kui::Event&) { g_window->close(); });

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
