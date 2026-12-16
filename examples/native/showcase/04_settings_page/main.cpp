// 设置页：宿主持有全部设置（8 个开关 / 复选框、7 个下拉、1 个音量滑块），页面上的每个控件都是这份状态的映射：每次用户改了任何设置，先改状态，再由 apply() 把整份状态推回页面——
// 开关（role="switch" 的按钮，aria-checked 就是状态）、下拉与滑块与复选框的值（静默设值，不会再触发 change）、依赖项的 disabled（Auto-save 关了间隔不可用；Notifications 关了 Sound / Digest 不可用；
// Sound 或 Notifications 关了 Volume 不可用）、整页主题（Dark mode 写根元素的 data-theme，顶部主题按钮与它同一个状态）、强调色（往根元素内联样式写 --kx-accent / --kx-accent-soft，Blue 是默认、去掉覆盖）、
// 字号（Small / Large 往根元素写 --kx-text-md，Medium 去掉覆盖）、Density 与 Reduce motion（#app 上的 compact / nomotion 类）、语言的问候预览、音量的数字、侧栏底部的改动次数，
// About 面板里 16 项当前设置的清单；Reset all settings 把一切恢复默认。侧栏切换五个面板（hidden 属性）。Clear history / Check for updates 各有自己的计数反馈。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/showcase/04_settings_page";

const char* const kIntervalValues[] = {"1", "5", "10"};
const char* const kIntervalLabels[] = {"1 min", "5 min", "10 min"};
const char* const kLangValues[] = {"en", "es", "it"};
const char* const kLangLabels[] = {"English", "Spanish", "Italian"};
const char* const kGreetings[] = {"Hello, welcome back!", "Hola, bienvenido de nuevo!", "Ciao, bentornato!"};
const char* const kAccentValues[] = {"blue", "green", "orange", "violet"};
const char* const kAccentLabels[] = {"Blue", "Green", "Orange", "Violet"};
const char* const kAccentColors[] = {"", "#10b981", "#f97316", "#8b5cf6"};  // Blue 没有覆盖
const char* const kAccentSofts[] = {"", "rgba(16, 185, 129, 0.2)", "rgba(249, 115, 22, 0.2)", "rgba(139, 92, 246, 0.2)"};
const char* const kFontValues[] = {"small", "medium", "large"};
const char* const kFontLabels[] = {"Small", "Medium", "Large"};
const char* const kFontSizes[] = {"13px", "", "16px"};  // Medium 没有覆盖
const char* const kDensityValues[] = {"comfortable", "compact"};
const char* const kDensityLabels[] = {"Comfortable", "Compact"};
const char* const kDigestValues[] = {"instant", "hourly", "daily"};
const char* const kDigestLabels[] = {"Instant", "Hourly", "Daily"};
const char* const kRetentionValues[] = {"30", "90", "365"};
const char* const kRetentionLabels[] = {"30 days", "90 days", "1 year"};
const char* const kPanels[] = {"general", "appearance", "notifications", "privacy", "about"};
const char* const kPanelIds[] = {"panelGeneral", "panelAppearance", "panelNotifications", "panelPrivacy", "panelAbout"};
const char* const kNavIds[] = {"navGeneral", "navAppearance", "navNotifications", "navPrivacy", "navAbout"};

struct Settings {
    bool email = true;
    bool autosave = true;
    bool dark = true;
    bool motion = false;
    bool notify = true;
    bool sound = true;
    bool analytics = false;
    bool crash = true;
    int interval = 1;  // 下标
    int lang = 0;
    int accent = 0;
    int font = 1;
    int density = 0;
    int digest = 0;
    int retention = 1;
    int volume = 60;
};

struct State {
    kui::Document* doc = nullptr;
    Settings s;
    int changes = 0;
    int clears = 0;
    int updates = 0;
    std::string panel = "general";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void setDisabled(const char* id, bool disabled) {
    auto* element = byId(id);
    if (disabled) element->setAttribute("disabled", "");
    else element->removeAttribute("disabled");
}

void setSwitch(const char* id, bool on) { byId(id)->setAttribute("aria-checked", on ? "true" : "false"); }

int indexOf(const char* const* values, int count, const std::string& value) {
    for (int i = 0; i < count; ++i) {
        if (value == values[i]) return i;
    }
    return 0;
}

std::string onOff(bool on) { return on ? "on" : "off"; }

std::string kv(const char* key, const std::string& value) { return std::string("<div class=\"kv\"><span class=\"k\">") + key + "</span><span class=\"v\">" + value + "</span></div>"; }

// 把整份状态推回页面。
void apply() {
    const Settings& s = g.s;
    auto* root = g.doc->documentElement();

    setSwitch("swEmail", s.email);
    setSwitch("swAutosave", s.autosave);
    setSwitch("swDark", s.dark);
    setSwitch("swMotion", s.motion);
    setSwitch("swNotify", s.notify);
    setSwitch("swSound", s.sound);
    setSwitch("swAnalytics", s.analytics);
    kui::examples::setControlChecked(byId("chkCrash"), s.crash);
    kui::examples::setControlValue(byId("selInterval"), kIntervalValues[s.interval]);
    kui::examples::setControlValue(byId("selLang"), kLangValues[s.lang]);
    kui::examples::setControlValue(byId("selAccent"), kAccentValues[s.accent]);
    kui::examples::setControlValue(byId("selFont"), kFontValues[s.font]);
    kui::examples::setControlValue(byId("selDensity"), kDensityValues[s.density]);
    kui::examples::setControlValue(byId("selDigest"), kDigestValues[s.digest]);
    kui::examples::setControlValue(byId("selRetention"), kRetentionValues[s.retention]);
    kui::examples::setControlValue(byId("rngVolume"), std::to_string(s.volume));

    // 依赖项。
    setDisabled("selInterval", !s.autosave);
    setDisabled("swSound", !s.notify);
    setDisabled("selDigest", !s.notify);
    setDisabled("rngVolume", !s.notify || !s.sound);

    // 主题、强调色、字号：都是根元素上的东西。
    root->setAttribute("data-theme", s.dark ? "dark" : "light");
    setText("themeBtn", s.dark ? "Light theme" : "Dark theme");
    auto* style = root->style();
    if (s.accent == 0) {
        style->removeProperty("--kx-accent");
        style->removeProperty("--kx-accent-soft");
    } else {
        style->setProperty("--kx-accent", kAccentColors[s.accent]);
        style->setProperty("--kx-accent-soft", kAccentSofts[s.accent]);
    }
    if (s.font == 1) style->removeProperty("--kx-text-md");
    else style->setProperty("--kx-text-md", kFontSizes[s.font]);
    byId("app")->setClassName(std::string("app kx-card") + (s.density == 1 ? " compact" : "") + (s.motion ? " nomotion" : ""));

    setText("greeting", std::string("Greeting preview: ") + kGreetings[s.lang]);
    setText("volumeVal", std::to_string(s.volume) + "%");
    setText("changes", g.changes == 0 ? std::string("No changes yet") : std::to_string(g.changes) + (g.changes == 1 ? " change" : " changes"));

    std::string summary;
    summary += kv("email", onOff(s.email));
    summary += kv("auto-save", onOff(s.autosave));
    summary += kv("interval", kIntervalLabels[s.interval]);
    summary += kv("language", kLangLabels[s.lang]);
    summary += kv("dark mode", onOff(s.dark));
    summary += kv("accent", kAccentLabels[s.accent]);
    summary += kv("font size", kFontLabels[s.font]);
    summary += kv("density", kDensityLabels[s.density]);
    summary += kv("reduce motion", onOff(s.motion));
    summary += kv("notifications", onOff(s.notify));
    summary += kv("sound", onOff(s.sound));
    summary += kv("volume", std::to_string(s.volume) + "%");
    summary += kv("digest", kDigestLabels[s.digest]);
    summary += kv("analytics", onOff(s.analytics));
    summary += kv("crash reports", onOff(s.crash));
    summary += kv("retention", kRetentionLabels[s.retention]);
    byId("summary")->setInnerHTML(summary);
}

void showPanel(const std::string& name) {
    g.panel = name;
    for (int i = 0; i < 5; ++i) {
        const bool current = name == kPanels[i];
        auto* panel = byId(kPanelIds[i]);
        if (current) panel->removeAttribute("hidden");
        else panel->setAttribute("hidden", "");
        byId(kNavIds[i])->setAttribute("aria-current", current ? "page" : "false");
    }
}

void changed() {
    ++g.changes;
    apply();
}

bool* flagOf(const std::string& key) {
    Settings& s = g.s;
    if (key == "email") return &s.email;
    if (key == "autosave") return &s.autosave;
    if (key == "dark") return &s.dark;
    if (key == "motion") return &s.motion;
    if (key == "notify") return &s.notify;
    if (key == "sound") return &s.sound;
    if (key == "analytics") return &s.analytics;
    return nullptr;
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Settings Page",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    apply();
    showPanel("general");

    byId("nav")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* item = target ? target->closest(".nav-item") : nullptr;
        if (item && item->hasAttribute("data-panel")) showPanel(std::string(item->getAttribute("data-panel")));
    });

    // 开关：事件委托，data-key 决定是哪个设置。
    byId("panels")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* button = target ? target->closest("button.sw") : nullptr;
        if (!button || !button->hasAttribute("data-key") || button->hasAttribute("disabled")) return;
        if (bool* flag = flagOf(std::string(button->getAttribute("data-key")))) {
            *flag = !*flag;
            changed();
        }
    });
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        g.s.dark = !g.s.dark;
        changed();
    });
    byId("chkCrash")->addEventListener("change", [](kui::Event&) {
        g.s.crash = kui::examples::controlChecked(byId("chkCrash"));
        changed();
    });

    byId("selInterval")->addEventListener("change", [](kui::Event&) {
        g.s.interval = indexOf(kIntervalValues, 3, kui::examples::controlValue(byId("selInterval")));
        changed();
    });
    byId("selLang")->addEventListener("change", [](kui::Event&) {
        g.s.lang = indexOf(kLangValues, 3, kui::examples::controlValue(byId("selLang")));
        changed();
    });
    byId("selAccent")->addEventListener("change", [](kui::Event&) {
        g.s.accent = indexOf(kAccentValues, 4, kui::examples::controlValue(byId("selAccent")));
        changed();
    });
    byId("selFont")->addEventListener("change", [](kui::Event&) {
        g.s.font = indexOf(kFontValues, 3, kui::examples::controlValue(byId("selFont")));
        changed();
    });
    byId("selDensity")->addEventListener("change", [](kui::Event&) {
        g.s.density = indexOf(kDensityValues, 2, kui::examples::controlValue(byId("selDensity")));
        changed();
    });
    byId("selDigest")->addEventListener("change", [](kui::Event&) {
        g.s.digest = indexOf(kDigestValues, 3, kui::examples::controlValue(byId("selDigest")));
        changed();
    });
    byId("selRetention")->addEventListener("change", [](kui::Event&) {
        g.s.retention = indexOf(kRetentionValues, 3, kui::examples::controlValue(byId("selRetention")));
        changed();
    });
    byId("rngVolume")->addEventListener("input", [](kui::Event&) {
        g.s.volume = std::stoi(kui::examples::controlValue(byId("rngVolume")));
        changed();
    });

    byId("clearBtn")->addEventListener("click", [](kui::Event&) {
        ++g.clears;
        setText("clearNote", "History cleared (" + std::to_string(g.clears) + ")");
    });
    byId("updateBtn")->addEventListener("click", [](kui::Event&) {
        ++g.updates;
        setText("updateNote", "Up to date (checked " + std::to_string(g.updates) + (g.updates == 1 ? " time)" : " times)"));
    });
    byId("resetBtn")->addEventListener("click", [](kui::Event&) {
        g.s = Settings();
        g.changes = 0;
        apply();
    });

    return kui::Platform::run();
}
