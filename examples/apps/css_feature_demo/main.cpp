// CSS Feature Demo：十二组常用 CSS 特性（选择器、盒模型、定位、文字、背景与边框、Flexbox、Grid、视觉效果、变换、过渡与动画、颜色、单位与函数），
// 一次看一组。演示全是页面里的 CSS（同目录 page.html，各语言共用）；宿主负责：
// - 导航：左侧按钮、Previous / Next（到头时禁用）切换当前组（只切 section 与导航项的类），状态行写「第几组 / 共几组 · 组名」；
// - 读回：每组 section 的 data-probes 列出「元素 id:CSS 属性」，宿主切到这一组时用 getComputedStyle 现读，写进页面底部的读回区；
// - 交互：过渡组切 #trStage 的 on 类（过渡跑到新值 / 跑回去），动画组切 #animStage 的 paused 类（animation-play-state 暂停 / 继续）；
//   单位组的滑块把容器宽度写成内联 width（20%～100%），calc() / clamp() / min() 跟着容器变，读回区现读它们的宽度；
// - 右上角按钮切明暗主题（演示颜色多数取共享样式的主题 token，一起换）。
#include <kui/kui.h>

#include <functional>
#include <string>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/css_feature_demo";
const char* const kGroups[] = {"selectors", "box", "position", "text", "background", "flexbox",
                               "grid", "effects", "transforms", "motion", "colors", "units"};
constexpr int kGroupCount = static_cast<int>(sizeof(kGroups) / sizeof(kGroups[0]));

kui::Document* g_doc = nullptr;
int g_current = 0;

kui::Element* byId(const std::string& id) { return g_doc->getElementById(id); }

void setText(const std::string& id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string trim(const std::string& text) {
    const auto a = text.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    const auto b = text.find_last_not_of(" \t\r\n");
    return text.substr(a, b - a + 1);
}

// 读回区：当前组 section 的 data-probes 是空格分隔的「id:属性」，每项一行「#id 属性: 计算值」。
void refreshReadout() {
    auto* section = byId(std::string("sec-") + kGroups[g_current]);
    if (!section) return;
    const std::string probes = section->getAttribute("data-probes");
    std::string text;
    std::size_t start = 0;
    while (start < probes.size()) {
        std::size_t end = probes.find(' ', start);
        if (end == std::string::npos) end = probes.size();
        const std::string probe = probes.substr(start, end - start);
        start = end + 1;
        const auto colon = probe.find(':');
        if (probe.empty() || colon == std::string::npos) continue;
        const std::string id = probe.substr(0, colon);
        const std::string property = probe.substr(colon + 1);
        auto* element = byId(id);
        const std::string value = element ? trim(std::string(element->computedStylePropertyValue(property))) : std::string("(missing)");
        if (!text.empty()) text += "\n";
        text += "#" + id + " " + property + ": " + value;
    }
    setText("readout", text);
}

void setDisabled(const char* id, bool disabled) {
    auto* element = byId(id);
    if (!element) return;
    if (disabled) element->setAttribute("disabled", "");
    else element->removeAttribute("disabled");
}

void showGroup(int index) {
    if (index < 0 || index >= kGroupCount) return;
    g_current = index;
    for (int i = 0; i < kGroupCount; ++i) {
        const bool on = i == index;
        byId(std::string("nav-") + kGroups[i])->setClassName(on ? "nav-item active" : "nav-item");
        byId(std::string("sec-") + kGroups[i])->setClassName(on ? "feature kx-card" : "feature kx-card kx-hidden");
    }
    const std::string title = byId(std::string("sec-") + kGroups[index])->getAttribute("data-title");
    setText("status", "Group " + std::to_string(index + 1) + " of " + std::to_string(kGroupCount) + " \xC2\xB7 " + title);
    setDisabled("prevBtn", index == 0);
    setDisabled("nextBtn", index == kGroupCount - 1);
    refreshReadout();
}

// 切换一个元素的某个类（类名列表里有就去掉、没有就加上），返回切换后是否带着它。
bool toggleClass(const char* id, const std::string& base, const std::string& extra) {
    auto* element = byId(id);
    if (!element) return false;
    const bool on = std::string(element->className()) == base;
    element->setClassName(on ? base + " " + extra : base);
    return on;
}

void on(const std::string& id, const char* event, std::function<void()> fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event&) { fn(); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — CSS Feature Demo",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();
    g_doc = doc;

    for (int i = 0; i < kGroupCount; ++i) {
        on(std::string("nav-") + kGroups[i], "click", [i] { showGroup(i); });
    }
    on("prevBtn", "click", [] { showGroup(g_current - 1); });
    on("nextBtn", "click", [] { showGroup(g_current + 1); });

    // 过渡：类一变，三个过渡（transform / background-color / width）从当前值跑到新值。
    on("trToggle", "click", [] {
        const bool on = toggleClass("trStage", "track", "on");
        setText("trToggle", on ? "Reverse transitions" : "Play transitions");
    });
    // 动画：paused 类把 animation-play-state 设成 paused，动画停在当前帧；再点继续。
    on("animToggle", "click", [] {
        const bool paused = toggleClass("animStage", "track", "paused");
        setText("animToggle", paused ? "Resume animations" : "Pause animations");
        refreshReadout();
    });
    // 单位：滑块值（20～100）写成容器的内联 width 百分比。
    on("widthRange", "input", [] {
        const std::string value = kui::examples::controlValue(byId("widthRange"));
        byId("unitsStage")->style()->setProperty("width", value + "%");
        setText("widthText", value + "%");
        refreshReadout();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    on("themeBtn", "click", [] {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
        refreshReadout();
    });

    showGroup(0);
    return kui::Platform::run();
}
