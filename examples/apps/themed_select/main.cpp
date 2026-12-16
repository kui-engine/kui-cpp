// Themed Select：<select> 的下拉弹层怎么跟着主题走。
// 弹层每次打开都按 select 的计算样式取字体与字号（行高 = max(28, 字号 + 14)）；作者给 select 上了色或写了 --kui-popup-* 自定义属性时，
// 弹层配色由它们决定。--kui-popup-* 和任何 CSS 变量一样会继承：页面把暗色（Catppuccin Mocha）/ 亮色（Latte）两套弹层配色写在 body 上，
// 宿主只切 html 的 data-theme，所有上了色的下拉一起换肤。Planet 下面的两个下拉演示单项覆盖：宿主在 body 上内联写 --kui-popup-selected-fg
// （选「Theme default」时把内联删掉，回到主题里的值），或给 Planet 下拉写内联 font-size（弹层行高跟着变）。
// 右边「Read back」是宿主读回的 Planet 下拉现在的值与计算样式（背景、文字色、字号、弹层行高、body 上内联的 --kui-popup-selected-fg），
// 「change events」记录两个下拉的 change 事件（最近 5 条）。没上色的对照下拉保持经典浅色弹层，不受主题影响。
#include <kui/kui.h>

#include <deque>
#include <functional>
#include <string>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/themed_select";
constexpr std::size_t kLogLines = 5;

kui::Document* g_doc = nullptr;
std::deque<std::string> g_log;
int g_events = 0;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string trim(const std::string& text) {
    const auto a = text.find_first_not_of(" \t");
    if (a == std::string::npos) return {};
    const auto b = text.find_last_not_of(" \t");
    return text.substr(a, b - a + 1);
}

// 选项的 value 是小写英文，显示名就是首字母大写。
std::string label(const std::string& value) {
    if (value.empty()) return value;
    std::string out = value;
    if (out[0] >= 'a' && out[0] <= 'z') out[0] = static_cast<char>(out[0] - 'a' + 'A');
    return out;
}

std::string computed(const char* id, const char* property) {
    auto* element = byId(id);
    return element ? trim(std::string(element->computedStylePropertyValue(property))) : std::string();
}

// "14px" -> 14（只取开头的整数部分）。
int pixels(const std::string& text) {
    int value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') break;
        value = value * 10 + (c - '0');
    }
    return value;
}

// 选中行文字色的单项覆盖：读 body 的内联样式（getComputedStyle 读不到自定义属性，见工作日志），没有内联就是主题里的值。
std::string selectedOverride() {
    // 内联样式的读法两套 API 不同：原生返回 CSSValue（serialize() 成文字），Wrapper 直接返回文字。
#ifdef KUI_CPP_WRAPPER
    const std::string raw = g_doc->body()->style()->getPropertyValue("--kui-popup-selected-fg");
#else
    const std::string raw = g_doc->body()->style()->getPropertyValue("--kui-popup-selected-fg").serialize();
#endif
    const std::string inlineValue = trim(raw);
    return inlineValue.empty() ? std::string("theme default") : inlineValue + " (inline on body)";
}

void refreshReadout() {
    const std::string value = kui::examples::controlValue(byId("selPlanet"));
    const std::string fontSize = computed("selPlanet", "font-size");
    const int size = pixels(fontSize);
    const int row = size + 14 > 28 ? size + 14 : 28;
    setText("readout", "Value        " + label(value) + "\n" +
                       "Background   " + computed("selPlanet", "background-color") + "\n" +
                       "Text         " + computed("selPlanet", "color") + "\n" +
                       "Font size    " + fontSize + "\n" +
                       "Popup row    " + std::to_string(row) + "px\n" +
                       "Selected fg  " + selectedOverride());
}

void logChange(const std::string& what) {
    ++g_events;
    g_log.push_back(std::to_string(g_events) + ". " + what);
    while (g_log.size() > kLogLines) g_log.pop_front();
    std::string text;
    for (const auto& line : g_log) {
        if (!text.empty()) text += "\n";
        text += line;
    }
    setText("log", text);
}

void on(const char* id, const char* event, std::function<void()> fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event&) { fn(); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Themed Select",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    refreshReadout();
    setText("log", "No change yet");

    on("selPlanet", "change", [] {
        logChange("Planet: " + label(kui::examples::controlValue(byId("selPlanet"))));
        refreshReadout();
    });
    on("selPlain", "change", [] {
        logChange("Untouched: " + label(kui::examples::controlValue(byId("selPlain"))));
    });

    // 单项覆盖：在 body 上内联写 --kui-popup-selected-fg（继承给所有下拉）；「Theme default」把内联删掉。
    on("accentSel", "change", [] {
        const std::string color = kui::examples::controlValue(byId("accentSel"));
        auto* body = g_doc->body();
        if (color.empty()) body->style()->removeProperty("--kui-popup-selected-fg");
        else body->style()->setProperty("--kui-popup-selected-fg", color);
        refreshReadout();
    });
    // 字号只写在 Planet 下拉上：弹层的字体与行高跟着它的计算样式走。
    on("sizeSel", "change", [] {
        byId("selPlanet")->style()->setProperty("font-size", kui::examples::controlValue(byId("sizeSel")));
        refreshReadout();
    });

    // 明暗两套主题只差根元素上的 data-theme：共享样式的 --kx-* 与页面里两套 --kui-popup-* 一起换。
    on("themeBtn", "click", [] {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
        refreshReadout();
    });

    return kui::Platform::run();
}
