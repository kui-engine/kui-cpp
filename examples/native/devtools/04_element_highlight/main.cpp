// 元素高亮：DevTools 的 DOM.highlight / DOM.clearHighlight 让引擎在窗口里把一个元素的盒模型画出来——橙 = margin、黄 = border、绿 = padding、蓝 = content，
// 外加一块尺寸牌子（宽 × 高）与一块标签名牌子（tag#id）；画在文档内容之上，不改元素的任何样式，也不触发重新布局。
//   * 右边的元素列表：鼠标移到哪一行（mouseenter），窗口里就高亮哪个元素，移开（mouseleave）恢复成「钉住的那个」或什么都不高亮；点一行把它钉住（再点取消）；
//   * Pick mode：打开后鼠标在左边的示例页里移动，高亮鼠标下面的元素（事件目标往上找最近的有 id 的元素），像浏览器 DevTools 的「选取元素」；
//   * Clear highlight 取消钉住并清掉高亮；页面上两行状态（Highlighted / Pinned）写的是宿主此刻让引擎高亮 / 钉住的是谁；
//   * 命令都是进程内派发的 CDP（DOM.highlight 的参数是元素 id），与外部的 DevTools 前端发的是同一条；DevTools 服务器在窗口创建后启动，角上显示端口与客户端数（不展示令牌）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>

#include "../devtools_runtime.h"

namespace {

constexpr const char* kEntryId = "native/devtools/04_element_highlight";
constexpr const char* kIds[] = {"lab", "panel", "heading", "tiles", "tileA", "tileB", "tileC", "note"};

namespace dt = kui::examples::devtools;

kui::Window* g_window = nullptr;
kui::Document* g_doc = nullptr;
std::string g_current;      // 此刻高亮的元素 id（空 = 没有）
std::string g_pinned;       // 钉住的元素 id（空 = 没有）
bool g_pick = false;

kui::Element* byId(const std::string& id) { return g_doc->getElementById(id); }
void setText(const std::string& id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

bool known(const std::string& id) {
    for (const char* candidate : kIds) {
        if (id == candidate) return true;
    }
    return false;
}

// 列表里这一行的文字（tag#id）。
std::string describe(const std::string& id) {
    auto* row = byId("row-" + id);
    return row ? row->textContent() : id;
}

// 每一行的样式：高亮的、钉住的各有一个类。
void renderRows() {
    int depth[] = {0, 1, 2, 2, 3, 3, 3, 2};
    int index = 0;
    for (const char* id : kIds) {
        std::string classes = "row d" + std::to_string(depth[index++]);
        if (g_current == id) classes += " is-on";
        if (g_pinned == id) classes += " is-pinned";
        byId(std::string("row-") + id)->setClassName(classes);
    }
    setText("hlState", g_current.empty() ? "Nothing highlighted" : "Highlighted: " + describe(g_current));
    setText("pinState", g_pinned.empty() ? "Nothing pinned: click a row to pin it" : "Pinned: " + describe(g_pinned));
}

void highlight(const std::string& id) {
    const std::string response = dt::devToolsCommand(*g_window, "DOM.highlight", "{\"id\":\"" + dt::jsonEscape(id) + "\"}");
    g_current = response.find("\"ok\":true") != std::string::npos ? id : "";
    renderRows();
}

void clearHighlight() {
    dt::devToolsCommand(*g_window, "DOM.clearHighlight");
    g_current.clear();
    renderRows();
}

// 鼠标离开之后：回到钉住的那个，没有钉住的就什么都不高亮。
void restore() {
    if (g_pinned.empty()) clearHighlight();
    else highlight(g_pinned);
}

} // namespace

int main() {
    kui::Platform::init();
    kui::Platform::setF12DevToolsEnabled(true);   // F12 起 DevTools 服务器并在系统浏览器里打开它

    auto window = kui::Window::create({
        .title  = "KUI — Element Highlight",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    g_window = window.get();
    g_doc = doc;
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();                                  // 验证脚本设了环境变量时按它指定的端口起 DevTools
    dt::ensureDevTools(*window);
    dt::renderDevToolsTag(*window);
    kui::Platform::setInterval([]() { dt::renderDevToolsTag(*g_window); }, 500);
    renderRows();

    for (const char* id : kIds) {
        const std::string target = id;
        auto* row = byId("row-" + target);
        row->addEventListener("mouseenter", [target](kui::Event&) { highlight(target); });
        row->addEventListener("mouseleave", [](kui::Event&) { restore(); });
        row->addEventListener("click", [target](kui::Event&) {
            g_pinned = g_pinned == target ? std::string() : target;
            highlight(target);
        });
    }

    // Pick mode：鼠标在示例页里移动，高亮鼠标下面的元素（目标往上找最近的有 id 的那个）。
    byId("lab")->addEventListener("mousemove", [](kui::Event& e) {
        if (!g_pick) return;
        for (auto* element = kui::examples::eventTarget(e); element; element = element->parentElement()) {
            const std::string id = element->id();
            if (!id.empty() && known(id)) {
                if (id != g_current) highlight(id);
                return;
            }
        }
    });
    byId("lab")->addEventListener("mouseleave", [](kui::Event&) {
        if (g_pick) restore();
    });
    byId("pickToggle")->addEventListener("change", [](kui::Event&) {
        g_pick = kui::examples::controlChecked(byId("pickToggle"));
        if (!g_pick) restore();
    });
    byId("clearBtn")->addEventListener("click", [](kui::Event&) {
        g_pinned.clear();
        clearHighlight();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
