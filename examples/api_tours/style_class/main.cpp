// API 巡览：类、行内样式、计算样式、文档样式表与动画状态（examples/api_tours/style_class）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/style_class/。
// 启动时宿主把每个调用跑一遍、按文档核对结果，每条检查在 #tour-log 写一行；动画状态要等帧跑起来才看得到，
// 所以那几条在 400 ms 的定时器里核对，之后 #tour-result 变成「PASS n/n」。面板按钮手动重复这些调用。
//
// 这份源码同时编成原生 C++（kui_api_style_class）与 C++ Wrapper（kui_cpp_api_style_class），两边差异由
// ../../native/common/tour_runtime.h 抹平：行内样式的读法（inlineStyleValue）、清空作者样式表（clearStylesheets）。
// 两边的检查完全相同，没有只在一边做的检查。
#include <kui/kui.h>

#include <string>

#include "../../native/common/tour_runtime.h"

namespace {

using kui::tour::cat;
using kui::tour::check;
using kui::tour::contains;

constexpr const char* kEntryId = "api_tours/style_class";

kui::Document* g_doc = nullptr;

// ---- 小读数 ----------------------------------------------------------------------------------------

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }
std::string classOf(const kui::Element* element) { return element ? std::string(element->className()) : std::string(); }
bool hasClass(const kui::Element* element, const char* token) { return element && element->hasClass(token); }
std::string inlineValue(const kui::Element* element, const std::string& property) {
    return kui::tour::inlineStyleValue(element, property);
}
unsigned propertyCount(const kui::Element* element) { return element ? element->style()->length() : 0u; }
std::string styleTextOf(const kui::Element* element) { return element ? std::string(element->style()->cssText()) : std::string(); }
std::string computed(kui::Element* element, const char* property) {
    return element ? std::string(element->computedStylePropertyValue(property)) : std::string();
}
std::string computedById(const char* id, const char* property) { return computed(byId(id), property); }

void setText(const char* id, const std::string& text) {
    if (kui::Element* element = byId(id)) element->setTextContent(text);
}

// 「n: 名=值[ !important], ...」：行内样式的每个属性。
std::string describeInline(const kui::Element* element) {
    const unsigned count = propertyCount(element);
    std::string out = cat(count, ":");
    for (unsigned index = 0; index < count; ++index) {
        const std::string name = element->style()->item(index);
        out += cat(index ? "," : "", " ", name, "=", inlineValue(element, name),
                   element->style()->isImportant(name) ? " !important" : "");
    }
    return out;
}

// 清空全部作者样式表后把页面自己的表按 <head> 里的顺序加回去（<link> 引入的共享样式、<style> 的内容）。
// 返回加回去的张数；读不到的 <link> 文件记进 missing。
std::size_t clearAndRestorePageSheets(std::vector<std::string>* missing) {
    const std::vector<std::string> sheets = kui::tour::pageStylesheetTexts(*g_doc, missing);
    kui::tour::clearStylesheets(*g_doc);
    for (const std::string& css : sheets) g_doc->addStylesheet(css);
    return sheets.size();
}

// ---- 类：add / remove / toggle / contains、className 与 id ------------------------------------------

void checkClassList() {
    kui::Element* el = byId("sc-cls");
    std::string text = el ? std::string(el->id()) : std::string();
    check("el.get_id", text == "sc-cls", cat("id '", text, "'"));
    text = classOf(el);
    check("el.get_class_name", text == "a b", cat("className '", text, "'"));
    if (!el) return;

    el->addClass("c");
    text = classOf(el);
    check("el.class_list_add", text == "a b c" && hasClass(el, "c"), cat("className '", text, "'"));
    el->addClass("a");
    text = classOf(el);
    check("el.class_list_add-duplicate", text == "a b c", cat("className '", text, "'"));

    el->removeClass("b");
    text = classOf(el);
    check("el.class_list_remove", text == "a c" && !hasClass(el, "b"),
          cat("className '", text, "', contains(b) ", hasClass(el, "b")));
    check("el.class_list_contains", hasClass(el, "a") && !hasClass(el, "zz"),
          cat("contains(a) ", hasClass(el, "a"), ", contains(zz) ", hasClass(el, "zz")));

    el->toggleClass("d");
    const bool on = hasClass(el, "d");
    el->toggleClass("d");
    const bool off = hasClass(el, "d");
    check("el.class_list_toggle", on && !off, cat("after toggles ", on, " then ", off));

    el->setClassName("tour-wide");
    text = classOf(el);
    check("el.set_class_name", text == "tour-wide" && !hasClass(el, "a"), cat("className '", text, "'"));
    // 页面样式表给 #sc-cls.tour-wide 定宽 77px。
    text = computed(el, "width");
    check("el.class_drives_style", text == "77px", cat("computed width '", text, "'"));
}

// ---- 行内样式：属性、!important、枚举、整段声明文本 -----------------------------------------------------

void checkInlineStyle() {
    kui::Element* el = byId("sc-style");
    if (!el) {
        check("el.style-fixture", false, "#sc-style missing");
        return;
    }
    auto* style = el->style();

    std::string value = inlineValue(el, "color");
    check("el.get_style_property-missing", value.empty(), cat("color '", value, "'"));

    // 具名颜色读回来是十六进制，长度保留单位。
    style->setProperty("color", "red");
    value = inlineValue(el, "color");
    check("el.set_get_style_property", value == "#ff0000", cat("color '", value, "'"));
    style->setProperty("width", "100px");
    value = inlineValue(el, "width");
    check("el.get_style_property-length", value == "100px", cat("width '", value, "'"));

    const bool important = style->isImportant("color");
    style->setProperty("background-color", "#00ff00", true);
    const bool after = style->isImportant("background-color");
    check("el.style_property_is_important", !important && after,
          cat("color ", important, ", background-color ", after));

    const unsigned count = style->length();
    std::string names;
    for (unsigned index = 0; index < count; ++index) names += (index ? "," : "") + std::string(style->item(index));
    check("el.get_style_property_count_name",
          count == 3 && contains(names, "color") && contains(names, "width") && contains(names, "background-color"),
          cat("count ", count, ", names '", names, "'"));

    value = style->cssText();
    check("el.get_style_text", contains(value, "width") && contains(value, "100px") && contains(value, "background-color") &&
          contains(value, "!important"), cat("cssText '", value, "'"));

    // setCssText 替换整段声明。
    style->setCssText("margin-left: 4px; padding-top: 2px");
    value = inlineValue(el, "margin-left");
    const std::string color = inlineValue(el, "color");
    check("el.set_style_text", style->length() == 2 && value == "4px" && color.empty(),
          cat("count ", style->length(), ", margin-left '", value, "', color '", color, "'"));

    style->removeProperty("margin-left");
    value = inlineValue(el, "margin-left");
    check("el.remove_style_property", value.empty() && style->length() == 1,
          cat("margin-left '", value, "', count ", style->length()));
}

// ---- 计算样式：级联之后的值 ------------------------------------------------------------------------

void checkComputed() {
    kui::Element* el = byId("cs-target");
    const std::string display = computed(el, "display");
    const std::string width = computed(el, "width");
    const std::string font = computed(el, "font-size");
    std::string padding = computed(el, "padding-left");
    check("el.get_computed_style_value", display == "flex" && width == "240px" && font == "15px" && padding == "8px",
          cat("display '", display, "', width '", width, "', font-size '", font, "', padding-left '", padding, "'"));
    // 不认识的属性名：成功、值为空。
    const std::string unknown = computed(el, "no-such-property");
    check("el.get_computed_style_value-unknown", el && unknown.empty(), cat("value '", unknown, "'"));

    // 行内样式同样参与级联。
    padding = computedById("sc-style", "padding-top");
    check("el.get_computed_style_value-inline", padding == "2px", cat("padding-top '", padding, "'"));
}

// ---- 样式表与样式配置：加一张、清空全部作者样式表、把页面自己的加回去 ------------------------------------------

void checkStylesheets() {
    using Profile = kui::Document::StyleProfile;
    const Profile profile = g_doc->styleProfile();
    check("doc.get_style_profile", profile == Profile::NativeGui, cat("profile ", static_cast<int>(profile)));

    // 切到 BrowserCompat、读回，再在同一次调用里立刻切回（中间没有帧），后面的检查看到的页面不变。
    g_doc->setStyleProfile(Profile::BrowserCompat);
    const Profile switched = g_doc->styleProfile();
    g_doc->setStyleProfile(profile);
    const Profile restored = g_doc->styleProfile();
    check("doc.set_style_profile", switched == Profile::BrowserCompat && restored == profile,
          cat("switched ", static_cast<int>(switched), ", restored ", static_cast<int>(restored)));

    std::vector<std::string> missing;
    const std::vector<std::string> sheets = kui::tour::pageStylesheetTexts(*g_doc, &missing);
    g_doc->addStylesheet("#sc-sheet { width: 123px; }");
    std::string width = computedById("sc-sheet", "width");
    check("doc.add_stylesheet", width == "123px", cat("width '", width, "'"));

    // 页面自己的样式表：<link> 引入的共享样式与 <style>，按 <head> 里的顺序都读得到。
    const bool pageSheet = sheets.size() == 2 && missing.empty() && contains(sheets.back(), "#cs-target") &&
                           contains(sheets.front(), "--kx-");
    check("head.page_css", pageSheet, cat(sheets.size(), " sheets, ", missing.size(), " unreadable links"));

    // 清空会连页面的表一起去掉：#cs-target 退回 display:block。
    kui::tour::clearStylesheets(*g_doc);
    std::string display = computedById("cs-target", "display");
    width = computedById("sc-sheet", "width");
    check("doc.clear_stylesheets", display == "block" && width != "123px",
          cat("display '", display, "', width '", width, "'"));

    for (const std::string& css : sheets) g_doc->addStylesheet(css);
    display = computedById("cs-target", "display");
    width = computedById("sc-sheet", "width");
    check("doc.add_stylesheet-restore", pageSheet && display == "flex" && width != "123px",
          cat(sheets.size(), " sheets, display '", display, "', width '", width, "'"));
}

// ---- 动画状态：要等帧跑起来，在定时器里核对 ---------------------------------------------------------

void checkAnimation() {
    kui::AnimationManager* animations = g_doc->animationManager();
    kui::TransitionManager* transitions = g_doc->transitionManager();
    kui::Element* box = byId("anim-box");
    kui::Element* bar = byId("sc-trans");
    kui::Element* idle = byId("cls-target");

    bool animating = animations->hasActiveAnimations(box);
    bool transitioning = transitions->hasActiveTransitions(box);
    check("el.get_animation_state-animation", box && animating, cat("animating ", animating, ", transitioning ", transitioning));
    animating = animations->hasActiveAnimations(bar);
    transitioning = transitions->hasActiveTransitions(bar);
    check("el.get_animation_state-transition", bar && transitioning,
          cat("animating ", animating, ", transitioning ", transitioning));
    animating = animations->hasActiveAnimations(idle);
    transitioning = transitions->hasActiveTransitions(idle);
    check("el.get_animation_state-idle", idle && !animating && !transitioning,
          cat("animating ", animating, ", transitioning ", transitioning));
    const kui::u32 running = animations->activeAnimationCount();
    const kui::u32 moving = transitions->activeTransitionCount();
    check("doc.get_animation_counts", running >= 1 && moving >= 1, cat("animations ", running, ", transitions ", moving));
}

// 给 #anim-box 加 .spinning 开始动画、给 #sc-trans 起一个 2 s 的宽度过渡（行内样式压过样式表里的 40px）。
// 放在样式表检查之后，那几条看到的是安静的页面；清掉存着正在运行动画的 @keyframes 的表是安全的（引擎会取消那个动画）。
void startAnimationChecks() {
    if (kui::Element* box = byId("anim-box")) box->addClass("spinning");
    computedById("sc-trans", "width");  // 先把旧值落定
    if (kui::Element* bar = byId("sc-trans")) bar->style()->setProperty("width", "200px");
    try {
        kui::Platform::setTimeout([] {
            kui::tour::runGroup("animation", checkAnimation);
            kui::tour::finish();
        }, 400);
    } catch (const std::exception& error) {  // 只有 Wrapper 会抛（kui::Error）
        check("animation.timer", false, cat("Platform::setTimeout failed: ", error.what()));
        kui::tour::finish();
    }
}

// ---- 面板按钮 ----------------------------------------------------------------------------------------

void showClasses() {
    kui::Element* el = byId("cls-target");
    setText("cls-out", cat("#", el ? std::string(el->id()) : std::string(), " class=\"", classOf(el),
                           "\" | accent=", hasClass(el, "accent") ? "yes" : "no"));
}

void showStyleText() {
    const std::string text = styleTextOf(byId("st-target"));
    setText("st-out", text.empty() ? std::string("(no inline style)") : text);
}

void onCsRead() {
    kui::Element* el = byId("cs-target");
    setText("cs-out", cat("display=", computed(el, "display"), " | width=", computed(el, "width"),
                          " | font-size=", computed(el, "font-size"), " | color=", computed(el, "color")));
}

void onAnimRead() {
    const bool animating = g_doc->animationManager()->hasActiveAnimations(byId("anim-box"));
    const bool transitioning = g_doc->transitionManager()->hasActiveTransitions(byId("trans-box"));
    setText("anim-out", cat("box: animating=", animating ? "yes" : "no", " | bar: transitioning=",
                            transitioning ? "yes" : "no", " | doc: animations=",
                            g_doc->animationManager()->activeAnimationCount(), " transitions=",
                            g_doc->transitionManager()->activeTransitionCount()));
}

// 点 #id 调 handler（按钮缺了记一条失败的检查）。
template <typename Handler>
void onClick(const char* id, Handler handler) {
    kui::Element* button = byId(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler](kui::Event&) { handler(); });
}

void bindButtons() {
    onClick("btn-cls-toggle", [] {
        if (kui::Element* el = byId("cls-target")) el->toggleClass("accent");
        showClasses();
    });
    onClick("btn-cls-add", [] {
        if (kui::Element* el = byId("cls-target")) el->addClass("big");
        showClasses();
    });
    onClick("btn-cls-remove", [] {
        if (kui::Element* el = byId("cls-target")) el->removeClass("big");
        showClasses();
    });
    onClick("btn-cls-reset", [] {
        if (kui::Element* el = byId("cls-target")) el->setClassName("card");
        showClasses();
    });
    onClick("btn-st-set", [] {
        if (kui::Element* el = byId("st-target")) {
            el->style()->setProperty("color", "#b91c1c");
            el->style()->setProperty("background-color", "#fee2e2", true);
        }
        showStyleText();
    });
    onClick("btn-st-text", [] {
        if (kui::Element* el = byId("st-target")) el->style()->setCssText("background-color: #fef3c7; padding: 12px");
        showStyleText();
    });
    onClick("btn-st-remove", [] {
        if (kui::Element* el = byId("st-target")) el->style()->removeProperty("background-color");
        showStyleText();
    });
    onClick("btn-st-list", [] { setText("st-out", describeInline(byId("st-target"))); });
    onClick("btn-cs-read", onCsRead);
    onClick("btn-cs-wide", [] {
        if (kui::Element* el = byId("cs-target")) el->toggleClass("wide");
        onCsRead();
    });
    onClick("btn-sheet-add", [] {
        g_doc->addStylesheet("#sheet-probe { background-color: #dcfce7; border-left-color: #16a34a; }");
        setText("sheet-out", "host sheet added");
    });
    // #anim-box 正在动画时也安全：@keyframes 所在的表被清掉，那个动画就取消，页面的表加回来后重新开始。
    onClick("btn-sheet-clear", [] {
        std::vector<std::string> missing;
        const std::size_t restored = clearAndRestorePageSheets(&missing);
        setText("sheet-out", restored > 0 && missing.empty() ? std::string("cleared all sheets, page sheets restored")
                                                             : cat("cleared all sheets (", restored, " page sheets restored, ",
                                                                   missing.size(), " unreadable)"));
    });
    onClick("btn-sheet-profile", [] {
        setText("sheet-out", g_doc->styleProfile() == kui::Document::StyleProfile::BrowserCompat
                                 ? "style profile = browser-compat"
                                 : "style profile = native-gui");
    });
    onClick("btn-anim-toggle", [] {
        if (kui::Element* el = byId("anim-box")) el->toggleClass("spinning");
    });
    onClick("btn-trans-go", [] {
        if (kui::Element* el = byId("trans-box")) el->toggleClass("wide");
    });
    onClick("btn-anim-read", onAnimRead);
    kui::tour::bindThemeButton(*g_doc);
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — style & class",
        .width = 1100,
        .height = 760,
    });
    kui::tour::Host host(*window);
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_doc = window->document();
    kui::tour::begin(*g_doc);

    kui::tour::runGroup("class", checkClassList);
    kui::tour::runGroup("style", checkInlineStyle);
    kui::tour::runGroup("computed", checkComputed);
    kui::tour::runGroup("sheets", checkStylesheets);
    startAnimationChecks();  // 判定由它的定时器写
    kui::tour::runGroup("ui", bindButtons);
    return kui::Platform::run();
}
