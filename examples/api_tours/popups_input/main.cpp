// API 巡览：弹层、提示条与输入选择器（examples/api_tours/popups_input）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/popups_input/。
// 启动时宿主显示并关掉提示条（ToastManager）、tooltip 与右键菜单（PopupManager），每步之后读回弹层状态；设置 tooltip 的主题 / 延迟与
// 默认右键菜单开关（EventDispatcher）；驱动 <input> 的选择器面板（InputPicker：打开、翻页、时间、颜色、提交、关闭、启用），核对选择器状态与
// 输入框的值。每条检查在 #tour-log 写一行，提示条退场动画之后 #tour-result 变成「PASS n/n」；面板按钮带可见效果地重复这些调用。
//
// 这份源码同时编成原生 C++（kui_api_popups_input）与 C++ Wrapper（kui_cpp_api_popups_input），两边差异在本文件写明：
//   * 错误码：Wrapper 越界的 setter 抛 kui::Error（status() 是 C ABI 的 INVALID_ARG）；原生 API 不校验也不报错（tooltip 延迟 -5、圆角 -1、
//     月份 13、24:00、色相 400、弹层类型 9 原样写进去），这几次越界调用原生侧不做，同名检查只核两边都有的读回部分。
//     整条都靠错误码的 tooltip.bad_position（位置 7）原生侧 skip。
//   * 空菜单：Wrapper 的 showContextMenu 对空列表直接返回 0、不调 C ABI（C 版得 INVALID_ARG）；原生 PopupManager 不拒绝空列表（会先关掉已开的菜单、
//     再推一个空菜单），menu.no_items 原生侧 skip。菜单项 id 是项的序号，每项有自己的回调；菜单关掉时回调（与它们捕获的东西）一起销毁，
//     menu.release_fn 数的就是这个（Wrapper 在 C ABI 的 release_fn 里销毁）。
//   * 打开选择器的结果：InputPicker::open 两边都不回状态。要显示 / 核对状态的地方（拒绝、日期按钮、启用开关）Wrapper 调 C ABI
//     kui_element_open_input_picker；原生照那条 C ABI 的实现判定（不是 <input> 为 INVALID_ARG，选择器停用或这种输入没有面板为 NOT_SUPPORTED）。
//     原生 InputPicker::open 收 HTMLInputElement*（Wrapper 收 Element*）。
//   * 输入框的当前值：kui::examples::controlValue（Wrapper Element::value() 读当前值，原生 HTMLInputElement::value()）。
#include <kui/kui.h>
#ifndef KUI_CPP_WRAPPER
#include <kui/dom/html_input_element.h>
#include <kui/dom/input_picker.h>
#include <kui/dom/toast_manager.h>
#include <kui/popup/popup_manager.h>
#endif

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "../../native/common/tour_runtime.h"

namespace {

using kui::tour::check;
using kui::tour::kHasStatusCodes;
using kui::tour::kStatusInvalidArg;
using kui::tour::kStatusNotFound;
using kui::tour::kStatusNotSupported;
using kui::tour::kStatusOk;
using kui::tour::skip;
using kui::tour::statusOf;

constexpr const char* kEntryId = "api_tours/popups_input";

kui::Document* g_doc = nullptr;

std::string fmt(const char* format, ...) {
    char buffer[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof buffer, format, args);
    va_end(args);
    return buffer;
}

// ---- 小工具 --------------------------------------------------------------------------------------------

kui::PopupManager& popups() { return g_doc->popupManager(); }
kui::InputPicker& picker() { return g_doc->inputPicker(); }
kui::ToastManager& toasts() { return g_doc->toastManager(); }

bool nearF(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

// 选择器认的输入框：Wrapper 是元素本身，原生要 HTMLInputElement（不是 <input> 时为空指针，InputPicker::open 对空指针什么也不做）。
#ifdef KUI_CPP_WRAPPER
kui::Element* inputById(const char* id) { return byId(id); }
#else
kui::HTMLInputElement* inputById(const char* id) { return dynamic_cast<kui::HTMLInputElement*>(byId(id)); }
#endif

void setText(const char* id, const std::string& text) {
    if (kui::Element* element = byId(id)) element->setTextContent(text);
}

kui::Rect rectOf(const char* id) {
    kui::Element* element = byId(id);
    return element ? element->boundingClientRect() : kui::Rect{};
}

int hasType(kui::PopupType type) { return popups().hasPopupOfType(type) ? 1 : 0; }
int anyPopup() { return popups().hasActivePopups() ? 1 : 0; }
int toastCount() { return toasts().count(); }

// 输入框的当前值（选择器提交之后的值）。
std::string inputValue(const char* id) { return kui::examples::controlValue(byId(id)); }

const char* statusName(int status) {
    if (status == kStatusOk) return "OK";
    if (status == kStatusInvalidArg) return "INVALID_ARG";
    if (status == kStatusNotFound) return "NOT_FOUND";
    if (status == kStatusNotSupported) return "NOT_SUPPORTED";
    return "ERROR";
}

const char* modeName(kui::PickerMode mode) {
    switch (mode) {
        case kui::PickerMode::Date: return "date";
        case kui::PickerMode::Time: return "time";
        case kui::PickerMode::DateTimeLocal: return "datetime-local";
        case kui::PickerMode::Color: return "color";
        default: return "none";
    }
}

std::string hexRgb(const kui::Color& color) { return fmt("%02x%02x%02x", color.r, color.g, color.b); }

// ---- 提示条：显示两条，按 id 关一条，再全部关掉；数量读回 ----------------------------------------------------

kui::u32 g_toastIds[2];
int g_toastBase = 0;

kui::u32 showToast(const std::string& message, kui::ToastLevel level, int durationMs) {
    kui::ToastConfig config;
    config.message = message;
    config.title = "KUI API tour";
    config.level = level;
    config.durationMs = durationMs;
    config.closable = true;
    return toasts().show(config);
}

void checkToasts() {
    g_toastBase = toastCount();
    g_toastIds[0] = showToast("First toast (stays until dismissed)", kui::ToastLevel::Info, 0);
    g_toastIds[1] = showToast("Second toast", kui::ToastLevel::Success, 0);
    const int afterShow = toastCount();
    check("toast.get_toast_count",
          g_toastBase >= 0 && afterShow == g_toastBase + 2 && g_toastIds[0] && g_toastIds[1] && g_toastIds[0] != g_toastIds[1],
          fmt("count %d -> %d, ids %u %u", g_toastBase, afterShow, g_toastIds[0], g_toastIds[1]));
    int status = statusOf([] { toasts().dismiss(g_toastIds[0]); });
    check("toast.dismiss_toast", status == kStatusOk, fmt("status %d", status));
    status = statusOf([] { toasts().dismissAll(); });
    check("toast.dismiss_all_toasts", status == kStatusOk, fmt("status %d", status));
    // 关掉的提示条还在播退场动画、仍然计数；最后一步核对回到原值。
}

// ---- Tooltip：延迟与主题读回，按元素的矩形显示一个 tooltip --------------------------------------------------

bool themesEqual(const kui::TooltipTheme& a, const kui::TooltipTheme& b) {
    return a.bg == b.bg && a.fg == b.fg && a.border == b.border && nearF(a.radius, b.radius, 0.01);
}

kui::TooltipTheme purpleTheme() {
    kui::TooltipTheme theme;
    theme.bg = kui::Color(0x7c, 0x3a, 0xed, 0xff);
    theme.fg = kui::Color(0xff, 0xff, 0xff, 0xff);
    theme.border = kui::Color(0x5b, 0x21, 0xb6, 0xff);
    theme.radius = 8.0f;
    return theme;
}

const kui::TooltipTheme g_purple = purpleTheme();
kui::TooltipTheme g_defaultTheme;

void checkTooltip() {
    const double delay = popups().tooltipDelay();
    popups().setTooltipDelay(150.0);
    const double after = popups().tooltipDelay();
    int badStatus = kStatusInvalidArg;   // 越界值只有 Wrapper 报得出错误码，原生侧不调
    if (kHasStatusCodes) badStatus = statusOf([] { popups().setTooltipDelay(-5.0); });
    check("tooltip.delay", nearF(delay, 500.0, 0.01) && nearF(after, 150.0, 0.01) && badStatus == kStatusInvalidArg,
          fmt("default %.1f, after set(150) %.1f, set(-5) status %d", delay, after, badStatus));
    popups().setTooltipDelay(500.0);

    g_defaultTheme = popups().tooltipTheme();
    popups().setTooltipTheme(g_purple);
    const kui::TooltipTheme theme = popups().tooltipTheme();
    badStatus = kStatusInvalidArg;
    if (kHasStatusCodes) {
        badStatus = statusOf([] {
            kui::TooltipTheme bad = g_purple;
            bad.radius = -1.0f;
            popups().setTooltipTheme(bad);
        });
    }
    check("tooltip.theme", themesEqual(theme, g_purple) && badStatus == kStatusInvalidArg,
          fmt("read back %s/%s/%s r%.1f, radius -1 status %d", hexRgb(theme.bg).c_str(), hexRgb(theme.fg).c_str(),
              hexRgb(theme.border).c_str(), theme.radius, badStatus));
    popups().setTooltipTheme(g_defaultTheme);

    const kui::Rect anchor = rectOf("tip-anchor");
    kui::PopupId id = 0;
    int status = statusOf([&] { id = popups().showTooltip("Tooltip from the host", anchor, kui::PopupPosition::Bottom); });
    int shown = hasType(kui::PopupType::Tooltip);
    check("tooltip.show_tooltip", status == kStatusOk && id != 0 && shown == 1 && anchor.width > 0,
          fmt("status %d id %u has tooltip %d anchor %.0fx%.0f", status, id, shown, anchor.width, anchor.height));
    if (kHasStatusCodes) {
        badStatus = statusOf([&] { popups().showTooltip("x", anchor, static_cast<kui::PopupPosition>(7)); });
        check("tooltip.bad_position", badStatus == kStatusInvalidArg, fmt("status %d", badStatus));
    } else {
        skip("tooltip.bad_position", "an out-of-range position is refused with KUI_ERR_INVALID_ARG only through the C ABI");
    }
    popups().dismiss(id);
    shown = hasType(kui::PopupType::Tooltip);
    status = statusOf([] { popups().dismiss(987654u); });
    check("popup.dismiss_popup", shown == 0 && status == kStatusOk,
          fmt("has tooltip after dismiss %d, unknown id status %d", shown, status));
}

// ---- 右键菜单：默认菜单开关，宿主菜单显示后按类型关掉 ----------------------------------------------------------

int g_menuReleased = 0;
kui::PopupId g_menuId = 0;

// 一份菜单的每个回调都捕获它：菜单的回调被销毁时它跟着销毁（C 版数的是 release_fn）。
struct MenuLifetime {
    ~MenuLifetime() { g_menuReleased++; }
};

void onMenuChoice(unsigned itemId) {
    setText("menu-out", fmt("chose item %u (%s)", itemId, itemId == 1 ? "Red" : itemId == 2 ? "Green" : "?"));
}

// 在 #menu-spot 左上角打开宿主菜单：Red、Green、分隔线、Disabled。
kui::PopupId showMenu() {
    const kui::Rect spot = rectOf("menu-spot");
    auto lifetime = std::make_shared<MenuLifetime>();
    std::vector<kui::MenuItem> items(4);
    items[0].text = "Red";
    items[0].onClick = [lifetime] { onMenuChoice(1); };
    items[1].text = "Green";
    items[1].onClick = [lifetime] { onMenuChoice(2); };
    items[2].separator = true;
    items[3].text = "Disabled";
    items[3].disabled = true;
    items[3].onClick = [lifetime] { onMenuChoice(3); };
    lifetime.reset();
    return popups().showContextMenu(spot.x, spot.y, std::move(items));
}

void checkMenu() {
    kui::EventDispatcher* events = g_doc->eventDispatcher();
    const bool initial = events->isDefaultContextMenuEnabled();
    events->setDefaultContextMenuEnabled(true);
    const bool on = events->isDefaultContextMenuEnabled();
    events->setDefaultContextMenuEnabled(false);
    const bool off = events->isDefaultContextMenuEnabled();
    check("menu.default_enabled", !initial && on && !off, fmt("initial %d, after on %d, after off %d", initial, on, off));

    const int releasedBefore = g_menuReleased;
    const kui::PopupId id = showMenu();
    int open = hasType(kui::PopupType::ContextMenu);
    check("menu.show_context_menu", id != 0 && open == 1 && g_menuReleased == releasedBefore,
          fmt("id %u has menu %d released %d", id, open, g_menuReleased));
#ifdef KUI_CPP_WRAPPER
    // 没有菜单项：Wrapper 直接拒绝、什么也不开（C：KUI_ERR_INVALID_ARG）。
    const kui::PopupId empty = popups().showContextMenu(10, 10, {});
    check("menu.no_items", empty == 0 && hasType(kui::PopupType::ContextMenu) == 1, fmt("id %u", empty));
#else
    skip("menu.no_items", "the native PopupManager does not refuse an empty item list");
#endif
    popups().dismissByType(kui::PopupType::ContextMenu);
    open = hasType(kui::PopupType::ContextMenu);
    check("menu.release_fn", open == 0 && g_menuReleased == releasedBefore + 1,
          fmt("has menu %d, release calls %d -> %d", open, releasedBefore, g_menuReleased));
}

// ---- 弹层：两种同时显示，按类型、按 id、全部关掉 ------------------------------------------------------------

kui::PopupId g_tipId = 0;

void showBoth() {
    g_tipId = popups().showTooltip("Tooltip from the host", rectOf("tip-anchor"), kui::PopupPosition::Bottom);
    g_menuId = showMenu();
}

void checkPopupLayer() {
    showBoth();
    int any = anyPopup();
    int tip = hasType(kui::PopupType::Tooltip);
    int menu = hasType(kui::PopupType::ContextMenu);
    const int custom = hasType(kui::PopupType::Custom);
    check("popup.has_popups", any == 1 && tip == 1 && menu == 1 && custom == 0,
          fmt("any %d tooltip %d menu %d custom %d", any, tip, menu, custom));
    popups().dismissByType(kui::PopupType::Tooltip);
    tip = hasType(kui::PopupType::Tooltip);
    menu = hasType(kui::PopupType::ContextMenu);
    check("popup.dismiss_popups_of_type", tip == 0 && menu == 1, fmt("tooltip %d menu %d", tip, menu));
    popups().dismiss(g_menuId);
    any = anyPopup();
    check("popup.dismiss_popup-menu", any == 0, fmt("any %d", any));
    showBoth();
    popups().dismissAll();
    any = anyPopup();
    int badStatus = kStatusInvalidArg;
    if (kHasStatusCodes) badStatus = statusOf([] { popups().dismissByType(static_cast<kui::PopupType>(9)); });
    check("popup.dismiss_all_popups", any == 0 && badStatus == kStatusInvalidArg, fmt("any %d, bad type status %d", any, badStatus));
}

// ---- 输入选择器：按输入类型打开，翻页 / 时间 / 颜色，提交与关闭 ------------------------------------------------

int g_timeChanges = 0;
int g_timeInputs = 0;

// 选择器目标输入框的 id；关着时为空串（targetInput() 为空指针）。
std::string pickerTarget() {
    auto* target = picker().targetInput();
    return target ? std::string(target->id()) : std::string();
}

// 打开 #id 的选择器并回结果状态（两边的 InputPicker::open 都不回状态）：Wrapper 调 C ABI kui_element_open_input_picker；
// 原生照那条 C ABI 的实现判定。
int openStatus(const char* id) {
    kui::Element* element = byId(id);
    if (!element) return kStatusNotFound;
#ifdef KUI_CPP_WRAPPER
    return static_cast<int>(kui_element_open_input_picker(element->cHandle(), KUI_C_PICKER_NONE));
#else
    auto* input = dynamic_cast<kui::HTMLInputElement*>(element);
    if (!input) return kStatusInvalidArg;
    if (!picker().isEnabled()) return kStatusNotSupported;
    picker().open(input);
    if (!picker().isOpen() || picker().targetInput() != input) return kStatusNotSupported;
    g_doc->scheduleRepaint();
    return kStatusOk;
#endif
}

void checkPickerDate() {
    std::string target = pickerTarget();
    check("picker.initial_state", !picker().isOpen() && picker().isEnabled() && target.empty(),
          fmt("open %d enabled %d target '%s'", picker().isOpen(), picker().isEnabled(), target.c_str()));

    picker().open(inputById("in-date"));
    target = pickerTarget();
    kui::Element* panel = g_doc->querySelector("kui-picker");
    check("picker.open_date",
          picker().isOpen() && picker().mode() == kui::PickerMode::Date && picker().visibleYear() == 2025 &&
              picker().visibleMonth() == 3 && panel != nullptr,
          fmt("open %d mode %s page %d-%d panel %d", picker().isOpen(), modeName(picker().mode()), picker().visibleYear(),
              picker().visibleMonth(), panel != nullptr));
    check("picker.get_target", target == "in-date", fmt("target '%s'", target.c_str()));

    picker().setVisibleYearMonth(2026, 7);
    const int year = picker().visibleYear();
    const int month = picker().visibleMonth();
    int status = kStatusInvalidArg;
    if (kHasStatusCodes) status = statusOf([] { picker().setVisibleYearMonth(2026, 13); });
    check("picker.set_month", year == 2026 && month == 7 && status == kStatusInvalidArg,
          fmt("page %d-%d, month 13 status %d", year, month, status));

    picker().close();
    target = pickerTarget();
    const std::string value = inputValue("in-date");
    check("picker.close", !picker().isOpen() && target.empty() && value == "2025-03-21",
          fmt("open %d target '%s' value '%s'", picker().isOpen(), target.c_str(), value.c_str()));
}

void checkPickerTime() {
    picker().openTime(inputById("in-time"));
    check("picker.open_time",
          picker().isOpen() && picker().mode() == kui::PickerMode::Time && picker().timeHour() == 14 && picker().timeMinute() == 30,
          fmt("open %d mode %s time %d:%d", picker().isOpen(), modeName(picker().mode()), picker().timeHour(), picker().timeMinute()));
    picker().setTime(9, 5);
    const int hour = picker().timeHour();
    const int minute = picker().timeMinute();
    int badStatus = kStatusInvalidArg;
    if (kHasStatusCodes) badStatus = statusOf([] { picker().setTime(24, 0); });
    check("picker.set_time", hour == 9 && minute == 5 && badStatus == kStatusInvalidArg,
          fmt("time %d:%d, 24:00 status %d", hour, minute, badStatus));
    picker().commit();
    const std::string value = inputValue("in-time");
    check("picker.commit_time", !picker().isOpen() && value == "09:05", fmt("open %d value '%s'", picker().isOpen(), value.c_str()));
    check("picker.commit_time-events", g_timeInputs > 0 && g_timeChanges > 0, fmt("input %d change %d", g_timeInputs, g_timeChanges));
}

void checkPickerDatetime() {
    picker().open(inputById("in-dtl"));
    check("picker.open_datetime_local",
          picker().isOpen() && picker().mode() == kui::PickerMode::DateTimeLocal && picker().visibleYear() == 2025 &&
              picker().visibleMonth() == 3,
          fmt("open %d mode %s page %d-%d", picker().isOpen(), modeName(picker().mode()), picker().visibleYear(),
              picker().visibleMonth()));
    check("picker.open_datetime_local-time", picker().timeHour() == 14 && picker().timeMinute() == 30,
          fmt("time %d:%d, value 2025-03-21T14:30", picker().timeHour(), picker().timeMinute()));
    picker().setVisibleYearMonth(2026, 7);
    picker().setTime(8, 15);
    picker().commit();
    const std::string value = inputValue("in-dtl");
    check("picker.commit_datetime_local", value == "2026-07-21T08:15", fmt("value '%s'", value.c_str()));
}

void checkPickerColor() {
    picker().openColor(inputById("in-color"));
    // #3b82f6 = rgb(59,130,246)：h 217.2、s 0.760、v 0.965。
    check("picker.open_color",
          picker().isOpen() && picker().mode() == kui::PickerMode::Color && nearF(picker().colorH(), 217.2, 1.0) &&
              nearF(picker().colorS(), 0.760, 0.01) && nearF(picker().colorV(), 0.965, 0.01),
          fmt("open %d mode %s hsv %.1f %.3f %.3f (%s)", picker().isOpen(), modeName(picker().mode()), picker().colorH(),
              picker().colorS(), picker().colorV(), std::string(picker().colorHex()).c_str()));
    picker().setColorHsv(0.0f, 1.0f, 1.0f);
    const float h = picker().colorH(), s = picker().colorS(), v = picker().colorV();
    int badStatus = kStatusInvalidArg;
    if (kHasStatusCodes) badStatus = statusOf([] { picker().setColorHsv(400.0f, 1.0f, 1.0f); });
    check("picker.set_color_hsv", nearF(h, 0, 0.01) && nearF(s, 1, 0.01) && nearF(v, 1, 0.01) && badStatus == kStatusInvalidArg,
          fmt("hsv %.1f %.2f %.2f, h 400 status %d", h, s, v, badStatus));
    picker().commit();
    const std::string value = inputValue("in-color");
    check("picker.commit_color", value == "#ff0000", fmt("value '%s'", value.c_str()));
}

void checkPickerRefusals() {
    // 文本框（没有面板）与非输入元素：open 之后选择器仍关着；openStatus 分得出两种拒绝。
    picker().open(inputById("in-text"));
    const bool textOpen = picker().isOpen();
    picker().open(inputById("not-input"));
    const bool divOpen = picker().isOpen();
    const int textStatus = openStatus("in-text");
    const int divStatus = openStatus("not-input");
    check("picker.no_panel",
          !textOpen && !divOpen && textStatus == kStatusNotSupported && divStatus == kStatusInvalidArg,
          fmt("open after text %d / div %d, text input status %d, div status %d", textOpen, divOpen, textStatus, divStatus));
    picker().setEnabled(false);
    const bool offEnabled = picker().isEnabled();
    picker().openDate(inputById("in-date"));
    const bool offOpen = picker().isOpen();
    const int disabledStatus = openStatus("in-date");
    picker().setEnabled(true);
    const bool onEnabled = picker().isEnabled();
    check("picker.set_enabled", !offEnabled && disabledStatus == kStatusNotSupported && !offOpen && onEnabled,
          fmt("disabled %d open status %d open %d, re-enabled %d", !offEnabled, disabledStatus, offOpen, onEnabled));
}

// ---- 最后一步：关掉的提示条退场动画播完了 ----------------------------------------------------------------

void phaseToastsGone() {
    const int count = toastCount();
    check("toast.count_after_dismiss", count == g_toastBase, fmt("count %d (base %d)", count, g_toastBase));
    kui::tour::finish();
}

// ---- 面板按钮 ----------------------------------------------------------------------------------------

kui::u32 g_lastToast = 0;
int g_toastSerial = 0;

void reportToasts(const char* what) { setText("toast-out", fmt("%s count=%d", what, toastCount())); }

void onToastShow() {
    g_toastSerial++;
    g_lastToast = showToast(fmt("Toast #%d from the host", g_toastSerial), static_cast<kui::ToastLevel>(g_toastSerial % 4), 0);
    reportToasts(fmt("shown #%d", g_toastSerial).c_str());
}

void onToastDismiss() {
    toasts().dismiss(g_lastToast);
    reportToasts("dismissed last");
}

void onToastClear() {
    toasts().dismissAll();
    reportToasts("dismissed all");
}

void onToastCount() { reportToasts("now"); }

bool g_purpleOn = false;
int g_delayStep = 0;

void reportTooltip() {
    const kui::TooltipTheme theme = popups().tooltipTheme();
    setText("tip-out", fmt("theme=%s bg=#%s delay=%.0f tooltip=%d", g_purpleOn ? "purple" : "default", hexRgb(theme.bg).c_str(),
                           popups().tooltipDelay(), hasType(kui::PopupType::Tooltip)));
}

void onTipShow() {
    g_tipId = popups().showTooltip("Tooltip from the host", rectOf("tip-anchor"), kui::PopupPosition::Bottom);
    reportTooltip();
}

void onTipHide() {
    popups().dismiss(g_tipId);
    reportTooltip();
}

void onTipTheme() {
    g_purpleOn = !g_purpleOn;
    popups().setTooltipTheme(g_purpleOn ? g_purple : g_defaultTheme);
    onTipShow();   // 点击把 tooltip 关掉了：用新颜色再显示一次
}

void onTipDelay() {
    static const double delays[3] = {500.0, 150.0, 1000.0};
    g_delayStep = (g_delayStep + 1) % 3;
    popups().setTooltipDelay(delays[g_delayStep]);
    reportTooltip();
}

void onMenuShow() {
    g_menuId = showMenu();
    setText("menu-out", fmt("menu open=%d", hasType(kui::PopupType::ContextMenu)));
}

void onMenuDefault() {
    kui::EventDispatcher* events = g_doc->eventDispatcher();
    events->setDefaultContextMenuEnabled(!events->isDefaultContextMenuEnabled());
    setText("menu-out", events->isDefaultContextMenuEnabled() ? "default=on" : "default=off");
}

bool g_contextCustom = false;

void reportContextMenu() {
    setText("menu-out",
            fmt("contextmenu: %s menu open=%d", g_contextCustom ? "custom" : "default", hasType(kui::PopupType::ContextMenu)));
}

// 右键：默认菜单开着时弹内置菜单，关着时弹宿主自己的菜单。
void onContextMenu(kui::Event& event) {
    const bool enabled = g_doc->eventDispatcher()->isDefaultContextMenuEnabled();
    g_contextCustom = !enabled;
    if (!enabled) {
        event.preventDefault();
        g_menuId = showMenu();
    }
    kui::Platform::setTimeout([] { reportContextMenu(); }, 100);
}

// 任何点击都会先关掉已开的弹层，所以每个按钮先把两种都显示出来，再做自己的那种关闭；输出「之前 -> 之后」。
std::string popupCounts() {
    return fmt("popups=%d tooltip=%d menu=%d", anyPopup(), hasType(kui::PopupType::Tooltip), hasType(kui::PopupType::ContextMenu));
}

void reportPopups(const std::string& before) {
    setText("pop-out", before.empty() ? popupCounts() : before + " -> " + popupCounts());
}

void onPopBoth() {
    showBoth();
    reportPopups("");
}

void onPopTipOff() {
    showBoth();
    const std::string before = popupCounts();
    popups().dismissByType(kui::PopupType::Tooltip);
    reportPopups(before);
}

void onPopMenuId() {
    showBoth();
    const std::string before = popupCounts();
    popups().dismiss(g_menuId);
    reportPopups(before);
}

void onPopClear() {
    showBoth();
    const std::string before = popupCounts();
    popups().dismissAll();
    reportPopups(before);
}

void reportPicker(const std::string& what) {
    const std::string target = pickerTarget();
    setText("pick-out", what + fmt("open=%d enabled=%d mode=%s page=%04d-%02d target=%s", picker().isOpen(), picker().isEnabled(),
                                   modeName(picker().mode()), picker().visibleYear(), picker().visibleMonth(),
                                   target.empty() ? "-" : target.c_str()));
}

void reportValues() {
    setText("pick-values", "time=" + inputValue("in-time") + " dtl=" + inputValue("in-dtl") + " color=" + inputValue("in-color"));
}

void onPickDate() {
    const int status = openStatus("in-date");   // 显示状态
    reportPicker(fmt("status=%s ", statusName(status)));
}

void onPickClose() {
    picker().close();
    reportPicker("");
}

void onPickTime() {
    picker().openTime(inputById("in-time"));
    if (picker().isOpen()) {
        picker().setTime(18, 45);
        picker().commit();
    }
    reportPicker("");
    reportValues();
}

void onPickDtl() {
    picker().openDateTimeLocal(inputById("in-dtl"));
    if (picker().isOpen()) {
        picker().setVisibleYearMonth(2027, 1);
        picker().setTime(22, 10);
        picker().commit();
    }
    reportPicker("");
    reportValues();
}

void onPickColor() {
    picker().openColor(inputById("in-color"));
    if (picker().isOpen()) {
        picker().setColorHsv(120.0f, 1.0f, 1.0f);
        picker().commit();
    }
    reportPicker("");
    reportValues();
}

void onPickToggle() {
    picker().setEnabled(!picker().isEnabled());
    const int status = openStatus("in-date");   // 显示状态
    if (status == kStatusOk) picker().close();
    reportPicker(fmt("open(date) status=%s ", statusName(status)));
}

// 点 #id 时调 handler（按钮不在算一条失败的检查）。
void onClick(const char* id, void (*handler)()) {
    kui::Element* button = byId(id);
    if (!button) {
        check(std::string("ui.") + id, false, "button missing");
        return;
    }
    button->addEventListener("click", [handler, id](kui::Event&) {
        try {
            handler();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "%s: %s\n", id, error.what());
        }
    });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — popups, toasts & input pickers",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);
    // 弹层画在文档之上（默认；C 运行器同样这样设）。
    popups().setPopupMode(kui::PopupMode::Overlay);

    if (kui::Element* time = byId("in-time")) {
        time->addEventListener("change", [](kui::Event&) { g_timeChanges++; });
        time->addEventListener("input", [](kui::Event&) { g_timeInputs++; });
    }

    kui::tour::runGroup("toast", checkToasts);
    kui::tour::runGroup("tooltip", checkTooltip);
    kui::tour::runGroup("menu", checkMenu);
    kui::tour::runGroup("popup", checkPopupLayer);
    kui::tour::runGroup("picker", checkPickerDate);
    kui::tour::runGroup("picker", checkPickerTime);
    kui::tour::runGroup("picker", checkPickerDatetime);
    kui::tour::runGroup("picker", checkPickerColor);
    kui::tour::runGroup("picker", checkPickerRefusals);
    kui::tour::runGroup("picker", reportValues);
    // 提示条的退场动画要几百毫秒。
    kui::Platform::setTimeout([] { kui::tour::runGroup("toast", phaseToastsGone); }, 1200);

    onClick("btn-toast-show", onToastShow);
    onClick("btn-toast-dismiss", onToastDismiss);
    onClick("btn-toast-clear", onToastClear);
    onClick("btn-toast-count", onToastCount);
    onClick("btn-tip-show", onTipShow);
    onClick("btn-tip-hide", onTipHide);
    onClick("btn-tip-theme", onTipTheme);
    onClick("btn-tip-delay", onTipDelay);
    onClick("btn-menu-show", onMenuShow);
    onClick("btn-menu-default", onMenuDefault);
    if (kui::Element* spot = byId("menu-spot")) {
        spot->addEventListener("contextmenu", [](kui::Event& event) {
            try {
                onContextMenu(event);
            } catch (const std::exception& error) {
                std::fprintf(stderr, "menu-spot: %s\n", error.what());
            }
        });
    }
    onClick("btn-pop-both", onPopBoth);
    onClick("btn-pop-tip-off", onPopTipOff);
    onClick("btn-pop-menu-id", onPopMenuId);
    onClick("btn-pop-clear", onPopClear);
    onClick("btn-pick-date", onPickDate);
    onClick("btn-pick-close", onPickClose);
    onClick("btn-pick-time", onPickTime);
    onClick("btn-pick-dtl", onPickDtl);
    onClick("btn-pick-color", onPickColor);
    onClick("btn-pick-toggle", onPickToggle);
    return kui::Platform::run();
}
