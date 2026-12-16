// Tray Icon Example：系统托盘图标——提示文字、右键菜单、气泡通知、四种托盘事件，关窗口第一次缩到托盘。
// 页面是同目录的 page.html（各语言共用，共享样式 examples/_shared/kui-example.css），本文件是宿主逻辑：
//   * 托盘图标：TrayIcon::create（空图标路径 = 应用默认图标）、提示文字在三种之间循环、图标显示 / 隐藏；左边的「Tray icon」卡片现读
//     isActive / isVisible 与窗口 isVisible。这台桌面没有托盘（Linux 没有托盘宿主）时 create 失败，页面写明，示例照常运行。
//   * 托盘事件：单击切换窗口显示 / 隐藏，双击与点气泡把窗口带回来并聚焦，右键弹出菜单（系统负责弹）；四个计数器各记一种。
//     「Tray events」卡片的四个按钮调 TrayIcon::simulate*，走的是同一个处理函数——没有托盘、或想不点托盘就看效果时用。
//   * 右键菜单：一张命令表同时生成托盘菜单（setContextMenu）和页面右边的同名按钮，两边点的是同一个命令。
//   * 关闭请求：窗口的 close 事件里第一次 preventDefault 否决，改为隐藏到托盘并弹气泡；之后再关（或菜单 Quit）才真正退出。
//   * 窗口可见时同时弹一个应用内 Toast；日志最新的在最上面，最多 10 条，每条带本地时间。
#include <kui/kui.h>
#include <kui/dom/toast_manager.h>
#include <kui/platform/menu_bar.h>
#include <kui/platform/tray_icon.h>

#include <chrono>
#include <cstdio>
#include <ctime>
#include <string>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/tray_icon_example";
constexpr int kMaxLog = 10;
constexpr const char* kTooltips[3] = {"KUI Tray Icon Example — Idle", "KUI Tray Icon Example — Syncing…",
                                      "KUI Tray Icon Example — All done ✓"};
constexpr const char* kTooltipLabels[3] = {"Idle", "Busy", "OK"};

kui::Window* g_window = nullptr;
kui::Document* g_doc = nullptr;
bool g_trayInstalled = false;
bool g_iconShown = true;
bool g_closeHinted = false;  // 第一次关闭已经缩到托盘；之后的关闭真正退出
int g_tooltip = 0;
int g_counts[4] = {0, 0, 0, 0};  // 单击 / 双击 / 右键 / 点气泡

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string timeStamp() {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const std::time_t seconds = system_clock::to_time_t(now);
    const int millis = static_cast<int>(duration_cast<milliseconds>(now.time_since_epoch()).count() % 1000);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &seconds);
#else
    localtime_r(&seconds, &local);
#endif
    char text[16];
    std::snprintf(text, sizeof text, "%02d:%02d:%02d.%03d", local.tm_hour, local.tm_min, local.tm_sec, millis);
    return text;
}

// 日志：新条目插在最上面，超过 10 条删最旧的。
void log(const std::string& message) {
    auto* list = byId("log");
    if (!list) return;
    auto item = g_doc->createElement("li");
    item->setTextContent(timeStamp() + "  " + message);
    if (auto* first = list->firstElementChild()) list->insertBefore(item, first);
    else list->appendChild(item);
    while (list->childElementCount() > kMaxLog) {
        auto* last = list->lastElementChild();
        if (!last) break;
        (void)list->removeChild(last);
    }
}

// 「Tray icon」卡片：托盘与窗口的现读状态。
void readState() {
    auto& tray = g_window->trayIcon();
    const bool active = tray.isActive();
    setText("trayActive", active ? "Yes" : "No — this desktop has no system tray");
    setText("trayVisible", !active ? "–" : tray.isVisible() ? "Shown" : "Hidden");
    setText("tooltipText", kTooltipLabels[g_tooltip]);
    setText("menuState", g_trayInstalled ? "6 commands" : "–");
    setText("windowState", g_window->isVisible() ? "Shown" : "Hidden");
    if (auto* item = byId("trayActive")) item->setAttribute("class", active ? "" : "off");
}

void toastIfVisible(kui::ToastLevel level, const std::string& message) {
    if (!g_window->isVisible()) return;
    kui::ToastConfig config;
    config.message = message;
    config.level = level;
    config.position = "bottom-left";
    config.durationMs = 2500;
    g_doc->toastManager().show(config);
}

void showWindow() {
    g_window->show();
    g_window->focus();
    readState();
}

void hideWindow() {
    g_window->hide();
    readState();
}

void count(int index, const char* id) {
    setText(id, std::to_string(++g_counts[index]));
}

// ---- 托盘事件（真实托盘与 simulate* 走同一个处理函数）------------------------------------------------------------
void onTrayClick() {
    count(0, "cntClick");
    log("[tray] click");
    toastIfVisible(kui::ToastLevel::Info, "Tray: click");
    if (g_window->isVisible()) hideWindow();
    else showWindow();
}

void onTrayDoubleClick() {
    count(1, "cntDouble");
    log("[tray] double-click");
    showWindow();
    toastIfVisible(kui::ToastLevel::Success, "Window restored");
}

void onTrayRightClick() {
    count(2, "cntRight");
    log("[tray] right-click");
}

void onTrayBalloonClick() {
    count(3, "cntBalloon");
    log("[tray] balloon click");
    showWindow();
    toastIfVisible(kui::ToastLevel::Info, "Balloon clicked");
}

// ---- 菜单命令（托盘右键菜单与页面右边的按钮共用）--------------------------------------------------------------
void cmdToggleWindow() {
    if (g_window->isVisible()) {
        log("[menu] hide window");
        hideWindow();
    } else {
        log("[menu] show window");
        showWindow();
    }
}

void cmdBalloon(int iconType, const char* title, const char* body) {
    log(std::string("[menu] balloon: ") + title);
    g_window->trayIcon().showBalloon(title, body, iconType, 4000);
}

void cmdAbout() {
    log("[menu] about");
    g_window->trayIcon().showBalloon("About Tray Icon Example", "A KUI system tray icon: tooltip, context menu, balloons.", 1, 5000);
}

void cmdQuit() {
    log("[menu] quit");
    g_window->trayIcon().destroy();
    g_window->close();
    kui::Platform::quit(0);
}

struct Command {
    const char* buttonId;  // 页面右边对应的按钮；nullptr = 分隔线
    const char* label;
    void (*run)();
};

const Command kCommands[] = {
    {"menuToggle", "Show / Hide Window", cmdToggleWindow},
    {nullptr, nullptr, nullptr},
    {"menuInfo", "Send Info Balloon", [] { cmdBalloon(1, "Info", "Hello from the system tray."); }},
    {"menuWarn", "Send Warning Balloon", [] { cmdBalloon(2, "Warning", "Something may need attention."); }},
    {"menuError", "Send Error Balloon", [] { cmdBalloon(3, "Error", "An example error has occurred."); }},
    {nullptr, nullptr, nullptr},
    {"menuAbout", "About…", cmdAbout},
    {nullptr, nullptr, nullptr},
    {"menuQuit", "Quit", cmdQuit},
};

bool installTray() {
    auto& tray = g_window->trayIcon();
    kui::TrayIconConfig config;
    config.iconPath = "";  // 空 = 应用默认图标
    config.tooltip = kTooltips[0];
    config.visible = true;
    if (!tray.create(g_window, config)) return false;

    tray.onClick(onTrayClick);
    tray.onDoubleClick(onTrayDoubleClick);
    tray.onRightClick(onTrayRightClick);
    tray.onBalloonClick(onTrayBalloonClick);

    std::vector<kui::MenuItemDef> items;
    for (const auto& command : kCommands) {
        if (!command.buttonId) items.push_back(kui::MenuItemDef::separator());
        else items.emplace_back(command.label, command.run);
    }
    kui::MenuBarDef menu;
    menu.addMenu("", items);
    tray.setContextMenu(menu);
    return true;
}

void on(const char* id, void (*run)()) {
    if (auto* element = byId(id)) element->addEventListener("click", [run](kui::Event&) { run(); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Tray Icon Example",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);
    g_window = window.get();
    g_doc = window->document();
    if (!kui::examples::loadExamplePage(*g_doc, kEntryId)) return 2;
    hooks.start();

    g_trayInstalled = installTray();
    if (g_trayInstalled) {
        log("[init] tray icon installed");
    } else {
        std::fprintf(stderr, "[tray_icon_example] failed to register the tray icon - this desktop may have no system tray.\n");
        log("[init] no system tray on this desktop");
        for (const char* id : {"btnTooltip", "btnIcon", "btnHide", "simClick", "simDouble", "simRight", "simBalloon", "menuInfo",
                               "menuWarn", "menuError", "menuAbout"}) {
            if (auto* button = byId(id)) button->setAttribute("disabled", "");
        }
    }

    // 页面上的按钮
    on("btnTooltip", [] {
        g_tooltip = (g_tooltip + 1) % 3;
        g_window->trayIcon().setTooltip(kTooltips[g_tooltip]);
        log(std::string("[ui] tooltip: ") + kTooltipLabels[g_tooltip]);
        readState();
    });
    on("btnIcon", [] {
        g_iconShown = !g_iconShown;
        g_window->trayIcon().setVisible(g_iconShown);
        setText("btnIcon", g_iconShown ? "Hide icon" : "Show icon");
        log(g_iconShown ? "[ui] icon shown" : "[ui] icon hidden");
        readState();
    });
    on("btnHide", [] {
        log("[ui] hidden to tray");
        hideWindow();
    });
    on("simClick", [] { g_window->trayIcon().simulateClick(); });
    on("simDouble", [] { g_window->trayIcon().simulateDoubleClick(); });
    on("simRight", [] { g_window->trayIcon().simulateRightClick(); });
    on("simBalloon", [] { g_window->trayIcon().simulateBalloonClick(); });
    for (const auto& command : kCommands) {
        if (command.buttonId) on(command.buttonId, command.run);
    }
    on("themeBtn", [] {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    // 关闭请求（标题栏的 X、Alt+F4、任务栏）：第一次否决，缩到托盘并弹气泡；之后的关闭真正退出。没有托盘时不否决。
    window->addEventListener("close", [](kui::Event& event) {
        if (g_trayInstalled && !g_closeHinted) {
            g_closeHinted = true;
            event.preventDefault();
            log("[close] hidden to tray");
            hideWindow();
            g_window->trayIcon().showBalloon("Still running",
                                             "Tray Icon Example is in the system tray. Double-click the icon to bring it back, "
                                             "or right-click for Quit.",
                                             1, 5000);
            return;
        }
        if (g_trayInstalled) g_window->trayIcon().destroy();
    });

    readState();
    log("[init] ready");
    return kui::Platform::run();
}
