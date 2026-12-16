// Font Awesome Showcase：图标字体就是普通的 @font-face + ::before 伪元素。页面原样带 Font Awesome Free 6.5.1 的 css/all.min.css 与 webfonts/（页面旁素材，
// 运行期在 assets/apps/font_awesome_showcase/ 下保持同样的相对路径），all.min.css 用 url(../webfonts/fa-*.ttf) 声明 Solid / Regular / Brands 三套字体。
// 网格是静态标记：每个图标按钮带名字（data-name）、码位（data-code）、有哪些风格（data-styles）。宿主按搜索词（去空格、转小写、名字包含）与风格过滤，
// 给 <i> 换风格类（fa-solid / fa-regular / fa-brands），用 CSS 变量 --icon-size 改字号（滑块 16～48），工具栏写「显示几个 / 共几个」；
// 点一个图标在右边显示名字、类名、码位（U+XXXX）与有哪些风格，「Copy class」把类名写进系统剪贴板并读回显示。
#include <kui/kui.h>

#include <functional>
#include <string>
#include <vector>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/font_awesome_showcase";

kui::Document* g_doc = nullptr;
std::string g_style = "solid";
std::string g_selected;   // 选中图标的名字（空 = 没选）

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string attr(kui::Element* element, const char* name) { return std::string(element->getAttribute(name)); }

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

// data-styles 是空格分隔的风格名单（"solid regular"、"brands"）。
bool hasStyle(const std::string& styles, const std::string& style) {
    return (" " + styles + " ").find(" " + style + " ") != std::string::npos;
}

std::string firstStyle(const std::string& styles) { return styles.substr(0, styles.find(' ')); }

// 网格里的全部图标按钮（querySelectorAll 的返回值两套 API 不同，这里统一成指针表）。
std::vector<kui::Element*> icons() {
    std::vector<kui::Element*> out;
    auto list = byId("grid")->querySelectorAll(".icon");
#ifdef KUI_CPP_WRAPPER
    for (auto& item : list) out.push_back(item.get());
#else
    for (kui::u32 i = 0; i < list->length(); ++i) out.push_back(static_cast<kui::Element*>(list->item(i)));
#endif
    return out;
}

kui::Element* findIcon(const std::string& name) {
    for (auto* icon : icons()) {
        if (attr(icon, "data-name") == name) return icon;
    }
    return nullptr;
}

// 详情：类名用当前风格（这个图标没有当前风格时用它自己的第一种风格）。
void renderDetail() {
    auto* icon = g_selected.empty() ? nullptr : findIcon(g_selected);
    if (!icon) return;
    const std::string styles = attr(icon, "data-styles");
    const std::string style = hasStyle(styles, g_style) ? g_style : firstStyle(styles);
    const std::string cls = "fa-" + style + " fa-" + g_selected;
    std::string code = attr(icon, "data-code");
    for (char& c : code) {
        if (c >= 'a' && c <= 'f') c = static_cast<char>(c - 'a' + 'A');
    }
    std::string styleList = styles;
    for (std::size_t at = styleList.find(' '); at != std::string::npos; at = styleList.find(' ', at + 2)) styleList.replace(at, 1, ", ");
    setText("detailName", g_selected);
    setText("detailClass", cls);
    setText("detailCode", "U+" + code);
    setText("detailStyles", styleList);
    byId("previewIcon")->setClassName(cls);
}

void applyFilter() {
    const std::string query = lower(trim(kui::examples::controlValue(byId("search"))));
    int shown = 0;
    int total = 0;
    for (auto* icon : icons()) {
        ++total;
        const std::string name = attr(icon, "data-name");
        const bool available = hasStyle(attr(icon, "data-styles"), g_style);
        const bool match = available && (query.empty() || name.find(query) != std::string::npos);
        if (match) ++shown;
        icon->setClassName(std::string("icon") + (match ? "" : " off") + (name == g_selected ? " selected" : ""));
        if (available) {
            if (auto glyph = icon->querySelector("i")) glyph->setClassName("fa-" + g_style + " fa-" + name);
        }
    }
    setText("count", std::to_string(shown) + " of " + std::to_string(total) + " icons");
}

void setStyle(const std::string& style) {
    g_style = style;
    byId("styleSolid")->setClassName(style == "solid" ? "kx-btn kx-btn-sm on" : "kx-btn kx-btn-sm");
    byId("styleRegular")->setClassName(style == "regular" ? "kx-btn kx-btn-sm on" : "kx-btn kx-btn-sm");
    byId("styleBrands")->setClassName(style == "brands" ? "kx-btn kx-btn-sm on" : "kx-btn kx-btn-sm");
    applyFilter();
    renderDetail();
}

void on(const char* id, const char* event, std::function<void()> fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event&) { fn(); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Font Awesome Showcase",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();
    g_doc = doc;
    applyFilter();

    on("search", "input", [] { applyFilter(); });
    on("styleSolid", "click", [] { setStyle("solid"); });
    on("styleRegular", "click", [] { setStyle("regular"); });
    on("styleBrands", "click", [] { setStyle("brands"); });
    on("size", "input", [] {
        const std::string value = kui::examples::controlValue(byId("size"));
        byId("grid")->style()->setProperty("--icon-size", value + "px");
        setText("sizeRead", value + "px");
    });

    // 点图标：事件委托，从点到的元素往上找 .icon。
    byId("grid")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* icon = target ? target->closest(".icon") : nullptr;
        if (!icon) return;
        g_selected = attr(icon, "data-name");
        applyFilter();
        renderDetail();
        byId("copyBtn")->removeAttribute("disabled");
        setText("copyRead", "Ready to copy");
    });
    // 复制类名：写进系统剪贴板，再从剪贴板读回来显示（读到的就是别的程序粘贴时拿到的）。
    on("copyBtn", "click", [] {
        if (g_selected.empty()) return;
        kui::Platform::setClipboardText(std::string(byId("detailClass")->textContent()));
        setText("copyRead", "Clipboard: " + std::string(kui::Platform::clipboardText()));
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    on("themeBtn", "click", [] {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
