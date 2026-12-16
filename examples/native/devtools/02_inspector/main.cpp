// DOM 检查器：DevTools 的 Elements 面板做的事，这里在应用内自己做一遍。
//   * 左边是被检查的页面（几层嵌套的元素，各有不同的外边距 / 边框 / 内边距），点任何一个元素就选中它（元素上加 data-picked，画一圈虚线框）；
//   * 右边把选中元素读回来：DOM.getElementById（标签、类、display、position、字号、颜色、背景、子元素数、深度、内联 style）与
//     DOM.getBoxModel（content / padding / border / margin 四层的四个角点，页面上把它们相减得到各边的数字）——都是进程内派发的 CDP 命令，
//     与外部的 DevTools 前端发的是同一条命令；
//   * 左下角像 Styles 面板那样改内联样式：CSS.setProperty / CSS.removeProperty，改完重新读，盒模型的数字立刻变；Reset 清掉整个 style 属性；
//   * DevTools 服务器在窗口创建后启动，角上显示端口与客户端数（不展示令牌与完整地址）；F12 在系统浏览器里打开完整的 DevTools。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cmath>
#include <string>
#include <vector>

#include "../devtools_runtime.h"

namespace {

constexpr const char* kEntryId = "native/devtools/02_inspector";

kui::Window* g_window = nullptr;
kui::Document* g_doc = nullptr;
std::string g_selected;     // 选中元素的 id（空 = 还没选）

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }
void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

namespace dt = kui::examples::devtools;

// 数字：整数不带小数点，其余保留一位小数。
std::string number(double value) {
    const double rounded = std::round(value);
    if (std::fabs(value - rounded) < 0.05) return std::to_string(static_cast<long long>(rounded));
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.1f", value);
    return buffer;
}

// 引擎给的颜色是 rgba(r,g,b,a)（a 两位小数）：显示成 #rrggbb；半透明在后面写 · 百分比，完全透明写 transparent。
std::string colorText(const std::string& css) {
    const auto open = css.find('(');
    if (open == std::string::npos) return css;
    double parts[4] = {0, 0, 0, 1};
    const char* cursor = css.c_str() + open + 1;
    for (int i = 0; i < 4 && *cursor; ++i) {
        char* end = nullptr;
        parts[i] = std::strtod(cursor, &end);
        if (end == cursor) break;
        cursor = end;
        while (*cursor == ',' || *cursor == ' ') ++cursor;
    }
    if (parts[3] < 0.005) return "transparent";
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "#%02x%02x%02x", static_cast<int>(parts[0]), static_cast<int>(parts[1]), static_cast<int>(parts[2]));
    std::string text = buffer;
    if (parts[3] < 0.995) text += " · " + std::to_string(static_cast<int>(std::lround(parts[3] * 100))) + "%";
    return text;
}

// 盒模型四层的四个角点（x1 y1 x2 y2 x3 y3 x4 y4）→ 某一层比里一层多出来的四条边（上 右 下 左）。
struct Quad {
    double x1 = 0, y1 = 0, x2 = 0, y2 = 0, x3 = 0, y3 = 0;
    bool ok = false;
};
Quad quadOf(const std::string& model, const char* key) {
    Quad quad;
    const std::vector<double> values = dt::jsonNumbers(model, key);
    if (values.size() < 8) return quad;
    quad.x1 = values[0];
    quad.y1 = values[1];
    quad.x2 = values[2];
    quad.y2 = values[3];
    quad.x3 = values[4];
    quad.y3 = values[5];
    quad.ok = true;
    return quad;
}

void setEdges(const char* top, const char* right, const char* bottom, const char* left, const Quad& outer, const Quad& inner) {
    setText(top, number(inner.y1 - outer.y1));
    setText(right, number(outer.x2 - inner.x2));
    setText(bottom, number(outer.y3 - inner.y3));
    setText(left, number(inner.x1 - outer.x1));
}

void clearDisplay() {
    for (const char* id : {"mT", "mR", "mB", "mL", "bT", "bR", "bB", "bL", "pT", "pR", "pB", "pL"}) setText(id, "0");
    setText("content", "0 × 0");
    setText("selDesc", "—");
    for (const char* id : {"pTag", "pClass", "pDisplay", "pPosition", "pFont", "pOpacity", "pColor", "pBackground", "pChildren", "pDepth"}) {
        setText(id, "—");
    }
    setText("inlineStyle", "style: (none)");
}

// 重新读选中元素：描述、盒模型、计算值、内联样式。
void refresh() {
    if (g_selected.empty()) {
        clearDisplay();
        return;
    }
    const std::string info = dt::resultOf(dt::devToolsCommand(*g_window, "DOM.getElementById", "{\"id\":\"" + dt::jsonEscape(g_selected) + "\"}"));
    const std::string tag = dt::jsonString(info, "tagName");
    if (tag.empty()) {
        clearDisplay();
        return;
    }
    const std::string className = dt::jsonString(info, "className");
    std::string classes;
    for (const char c : className) classes += c == ' ' ? '.' : c;
    setText("selDesc", tag + "#" + g_selected + (classes.empty() ? "" : "." + classes));
    setText("pTag", tag);
    setText("pClass", className.empty() ? "—" : className);
    setText("pDisplay", dt::jsonString(info, "display"));
    setText("pPosition", dt::jsonString(info, "position"));
    setText("pFont", number(dt::jsonNumber(info, "fontSize")) + "px");
    setText("pOpacity", number(dt::jsonNumber(info, "opacity", 1)));
    setText("pColor", colorText(dt::jsonString(info, "textColor")));
    setText("pBackground", colorText(dt::jsonString(info, "backgroundColor")));
    setText("pChildren", number(dt::jsonNumber(info, "childCount")));
    setText("pDepth", number(dt::jsonNumber(info, "depth")));
    const std::string style = dt::jsonString(info, "style");
    setText("inlineStyle", "style: " + (style.empty() ? std::string("(none)") : style));

    const std::string model = dt::resultOf(dt::devToolsCommand(*g_window, "DOM.getBoxModel", "{\"selector\":\"#" + dt::jsonEscape(g_selected) + "\"}"));
    const Quad margin = quadOf(model, "margin");
    const Quad border = quadOf(model, "border");
    const Quad padding = quadOf(model, "padding");
    const Quad content = quadOf(model, "content");
    if (margin.ok && border.ok && padding.ok && content.ok) {
        setEdges("mT", "mR", "mB", "mL", margin, border);
        setEdges("bT", "bR", "bB", "bL", border, padding);
        setEdges("pT", "pR", "pB", "pL", padding, content);
        setText("content", number(content.x2 - content.x1) + " × " + number(content.y3 - content.y1));
    }
}

void select(const std::string& id) {
    if (!g_selected.empty()) {
        if (auto* previous = g_doc->getElementById(g_selected)) previous->removeAttribute("data-picked");
    }
    g_selected = id;
    if (auto* element = g_doc->getElementById(id)) element->setAttribute("data-picked", "");
    refresh();
}

void setMessage(const std::string& text) { setText("editMsg", text); }

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return text.substr(0, text.find_last_not_of(" \t\r\n") + 1).substr(first);
}

void onApply() {
    const std::string property = trim(kui::examples::controlValue(byId("prop")));
    const std::string value = trim(kui::examples::controlValue(byId("val")));
    if (g_selected.empty()) return setMessage("Select an element first.");
    if (property.empty()) return setMessage("Type a property name first.");
    if (value.empty()) return setMessage("Type a value, or use Remove property.");
    const std::string response = dt::devToolsCommand(
        *g_window, "CSS.setProperty",
        "{\"id\":\"" + dt::jsonEscape(g_selected) + "\",\"property\":\"" + dt::jsonEscape(property) + "\",\"value\":\"" + dt::jsonEscape(value) + "\"}");
    const bool ok = response.find("\"ok\":true") != std::string::npos;
    setMessage(ok ? "Applied " + property + ": " + value + " to #" + g_selected + "." : "Could not apply: #" + g_selected + " was not found.");
    refresh();
}

void onRemove() {
    const std::string property = trim(kui::examples::controlValue(byId("prop")));
    if (g_selected.empty()) return setMessage("Select an element first.");
    if (property.empty()) return setMessage("Type a property name first.");
    const std::string response = dt::devToolsCommand(
        *g_window, "CSS.removeProperty",
        "{\"id\":\"" + dt::jsonEscape(g_selected) + "\",\"property\":\"" + dt::jsonEscape(property) + "\"}");
    const bool ok = response.find("\"ok\":true") != std::string::npos;
    setMessage(ok ? "Removed " + property + " from #" + g_selected + "." : "Could not remove: #" + g_selected + " was not found.");
    refresh();
}

void onReset() {
    if (g_selected.empty()) return setMessage("Select an element first.");
    if (auto* element = g_doc->getElementById(g_selected)) element->removeAttribute("style");
    setMessage("Cleared the inline style of #" + g_selected + ".");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();
    kui::Platform::setF12DevToolsEnabled(true);   // F12 起 DevTools 服务器并在系统浏览器里打开它

    auto window = kui::Window::create({
        .title  = "KUI — DOM Inspector",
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

    // 点被检查页面里的任何元素：选中最近的有 id 的那个（#sample 自己也行）。
    byId("sample")->addEventListener("click", [](kui::Event& e) {
        auto* sample = byId("sample");
        for (auto* element = kui::examples::eventTarget(e); element; element = element->parentElement()) {
            const std::string id = element->id();
            if (!id.empty()) {
                select(id);
                return;
            }
            if (element == sample) break;
        }
    });
    select("profile");

    for (const char* id : {"chip1", "chip2", "chip3", "chip4"}) {
        byId(id)->addEventListener("click", [](kui::Event& e) {
            auto* chip = kui::examples::eventTarget(e);
            if (!chip) return;
            kui::examples::setControlValue(byId("prop"), chip->getAttribute("data-prop"));
            kui::examples::setControlValue(byId("val"), chip->getAttribute("data-val"));
        });
    }
    byId("applyBtn")->addEventListener("click", [](kui::Event&) { onApply(); });
    byId("removeBtn")->addEventListener("click", [](kui::Event&) { onRemove(); });
    byId("resetBtn")->addEventListener("click", [](kui::Event&) { onReset(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
        refresh();
    });

    return kui::Platform::run();
}
