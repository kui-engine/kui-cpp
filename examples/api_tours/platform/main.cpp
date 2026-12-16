// API 巡览：平台服务——单调时钟、定时器、空闲与跨线程任务、手动泵事件循环、剪贴板、显示器、系统对话框与外壳（examples/api_tours/platform）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/platform/。
// 启动时宿主把每个调用跑一遍、按文档核对结果（剪贴板放回原样），每条检查在 #tour-log 写一行；定时器在 700 ms 后收尾，
// #tour-result 变成「PASS n/n」。消息框、文件对话框与 openUrl 只放在虚线按钮后面（模态 / 打开系统浏览器），自检不按。
//
// 这份源码同时编成原生 C++（kui_api_platform）与 C++ Wrapper（kui_cpp_api_platform），两边差异由 ../../native/common/tour_runtime.h 抹平：
// 错误码（statusOf：Wrapper 取 kui::Error 的 status()，原生不抛、恒为 0，检查落在读回的结果上）、加载文件（loadFileStatus）、
// 库版本（runtimeVersionText）。只在一边做的检查：Wrapper 侧的 diag.disable_ime（原生 Platform 没有 disableIme）与
// mon.get_monitor_from_window-null（原生不报错误码），原生侧记 skip。
// Platform::clipboardText() 与 monitors() 自己定缓冲区 / 下标，所以 C 版的小缓冲区与越界下标两条检查 C++ 没有对应写法，不做。
#include <kui/kui.h>
#ifndef KUI_CPP_WRAPPER
#include <kui/devtools/console.h>
#include <kui/diagnostics/crash_reporter.h>
#include <kui/diagnostics/stack_trace.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <vector>

#include "../../native/common/tour_runtime.h"

namespace {

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;

// ---- Self-check bookkeeping: check / skip / finish / runGroup from tour_runtime.h. This tour keeps its own cat()
// (fixed, one decimal: the timings in the details) and fixed().

template <typename... Parts>
std::string cat(const Parts&... parts) {
    std::ostringstream out;
    out.setf(std::ios::fixed);
    out.precision(1);
    (out << ... << parts);
    return out.str();
}

std::string fixed(double value, int digits) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "%.*f", digits, value);
    return buf;
}

using kui::tour::check;
using kui::tour::finish;
using kui::tour::runGroup;
using kui::tour::skip;



void set_text(const char* id, const std::string& text) {
    if (kui::Element* element = g_doc->getElementById(id)) element->setTextContent(text);
}

double now_ms() { return kui::Platform::now(); }

int st(int status) { return status; }

// ---- Clock, timers, idle callbacks, posted tasks ------------------------------------------

double g_timeout_started = 0.0;
double g_timeout_elapsed = -1.0;
int g_interval_ticks = 0;
kui::u32 g_interval_id = 0;
int g_cancelled_fired = 0;
int g_idle_ran = 0;
int g_posted_ran = 0;

void check_clock_and_timers() {
    double first = 0.0;
    const int status = kui::tour::statusOf([&] { first = kui::Platform::now(); });
    const double second = now_ms();
    // The library version goes into the detail text.
    check("time.now", status == 0 && first > 0.0 && second >= first,
          cat("status ", st(status), " now ", fixed(first, 3), " then ", fixed(second, 3), " (KUI ", kui::tour::runtimeVersionText(), ")"));

    g_timeout_started = now_ms();
    const kui::u32 timer = kui::Platform::setTimeout([] { g_timeout_elapsed = now_ms() - g_timeout_started; }, 50);
    check("time.set_timeout", timer != 0, cat("id ", timer));
    // Clears itself on the third tick.
    g_interval_id = kui::Platform::setInterval([] {
        if (++g_interval_ticks == 3) kui::Platform::clearTimer(g_interval_id);
    }, 30);
    check("time.set_interval", g_interval_id != 0 && g_interval_id != timer, cat("id ", g_interval_id));
    const kui::u32 cancelled = kui::Platform::setTimeout([] { g_cancelled_fired++; }, 40);
    const int cleared = kui::tour::statusOf([&] { kui::Platform::clearTimer(cancelled); });
    check("time.clear_timer", cleared == 0, cat("status ", st(cleared)));
    const int idle = kui::tour::statusOf([&] { kui::Platform::requestIdle([] { g_idle_ran++; }); });
    check("time.request_idle", idle == 0, cat("status ", st(idle)));
}

// ---- Pumping the loop by hand: a posted task runs inside pollEvents / waitEvents -----------

void check_event_loop() {
    kui::Platform::postToMainThread([] { g_posted_ran++; });
    check("loop.post_to_main_thread-async", g_posted_ran == 0,
          cat("ran ", g_posted_ran, " time(s) before the loop"));
    int status = kui::tour::statusOf([] { kui::Platform::pollEvents(); });
    check("loop.poll_events-runs-posted-task", status == 0 && g_posted_ran == 1,
          cat("status ", st(status), ", posted task ran ", g_posted_ran, " time(s)"));

    double started = now_ms();
    status = kui::tour::statusOf([] { kui::Platform::waitEvents(0.05); });
    double elapsed = now_ms() - started;
    check("loop.wait_events-timeout", status == 0 && elapsed < 1000.0,
          cat("status ", st(status), " returned after ", elapsed, " ms"));
    // A posted task wakes a waiting loop at once.
    const int before = g_posted_ran;
    kui::Platform::postToMainThread([] { g_posted_ran++; });
    started = now_ms();
    status = kui::tour::statusOf([] { kui::Platform::waitEvents(2.0); });
    elapsed = now_ms() - started;
    if (g_posted_ran == before) kui::Platform::pollEvents();
    check("loop.wait_events-woken-by-post", status == 0 && g_posted_ran == before + 1 && elapsed < 1500.0,
          cat("status ", st(status), ", ran ", before, " -> ", g_posted_ran, ", waited ", elapsed, " ms of 2000"));
}

// ---- Clipboard round trip (original text restored) -----------------------------------------

const char* const k_sample = "KUI clipboard \xe4\xbd\xa0\xe5\xa5\xbd 42";

// Saves, writes the sample, reads it back, restores. Returns the summary line; *outcome is
// 1 (round trip ok), 0 (failed) or -1 (the clipboard holds no text and was left alone).
std::string clipboard_round_trip(bool self_check, int* outcome) {
    if (!kui::Platform::hasClipboardText()) {
        *outcome = -1;
        return "clipboard holds no text: left alone";
    }
    std::string original;
    if (kui::tour::statusOf([&] { original = kui::Platform::clipboardText(); }) != 0) {
        *outcome = 0;
        return "could not read the clipboard";
    }
    const int status = kui::tour::statusOf([] { kui::Platform::setClipboardText(k_sample); });
    const bool has_after = kui::Platform::hasClipboardText();
    std::string read_back;
    const bool read_ok = kui::tour::statusOf([&] { read_back = kui::Platform::clipboardText(); }) == 0;
    const bool ok = status == 0 && has_after && read_ok && read_back == k_sample;
    if (self_check) {
        check("clip.set_clipboard_text", status == 0 && has_after,
              cat("status ", st(status), " has ", has_after ? 1 : 0));
        check("clip.get_clipboard_text", read_ok && read_back == k_sample,
              cat("read back '", read_ok ? read_back : std::string("(null)"), "'"));
    }
    kui::Platform::setClipboardText(original);
    std::string restored;
    const bool restored_ok = kui::tour::statusOf([&] { restored = kui::Platform::clipboardText(); }) == 0 &&
                             restored == original;
    if (self_check) {
        check("clip.restored", restored_ok,
              cat("original of ", original.size(), " bytes, now ", restored.size(), " bytes"));
    }
    *outcome = ok ? 1 : 0;
    return cat("round trip ", ok ? "ok" : "FAILED", " (sample of ", std::string(k_sample).size(),
               " bytes), original text (", original.size(), " bytes) restored=", restored_ok ? 1 : 0);
}

void check_clipboard() {
    bool has = false;
    const int status = kui::tour::statusOf([&] { has = kui::Platform::hasClipboardText(); });
    check("clip.has_clipboard_text", status == 0, cat("status ", st(status), " has ", has ? 1 : 0));
    int outcome = 0;
    clipboard_round_trip(true, &outcome);
    if (outcome < 0) skip("clip.round-trip", "the clipboard holds no text now; it is not overwritten");
}

// ---- Monitors ---------------------------------------------------------------------------------

using Monitor = kui::Platform::MonitorInfo;

bool same_rect(const Monitor& a, const Monitor& b) {
    return a.bounds.x == b.bounds.x && a.bounds.y == b.bounds.y && a.bounds.width == b.bounds.width &&
           a.bounds.height == b.bounds.height;
}

bool contains(const Monitor& m, float x, float y) {
    return x >= m.bounds.x && y >= m.bounds.y && x < m.bounds.x + m.bounds.width && y < m.bounds.y + m.bounds.height;
}

std::string describe(const Monitor& m) {
    return cat(m.name, m.name.empty() ? "" : ": ", fixed(m.bounds.width, 0), "x", fixed(m.bounds.height, 0), " at (",
               fixed(m.bounds.x, 0), ", ", fixed(m.bounds.y, 0), ") work ", fixed(m.workArea.width, 0), "x",
               fixed(m.workArea.height, 0), " scale ", fixed(m.scale, 2), m.isPrimary ? " primary" : "");
}

std::string bounds_text(const Monitor& m) {
    return cat(fixed(m.bounds.width, 0), "x", fixed(m.bounds.height, 0), " at (", fixed(m.bounds.x, 0), ", ",
               fixed(m.bounds.y, 0), ")");
}

// ---- Diagnostics: console, stack trace writer, crash reporter, input method -------------------

void check_diagnostics() {
    auto& console = kui::Console::instance();
    const int console_status = kui::tour::statusOf([&] {
        console.setEnabled(true);
        console.setStderrOutput(false);
        console.setMinLevel(kui::LogLevel::Debug);
    });
    check("diag.console_configure", console_status == 0, cat("status ", static_cast<int>(console_status)));

    bool stack_installed = false;
    const int stack_status = kui::tour::statusOf([&] {
        kui::StackTrace::Config config;
        config.outputMode = kui::StackTrace::WriteToStderr;
        stack_installed = kui::StackTrace::install(config);
        kui::StackTrace::uninstall();
    });
    check("diag.stack_trace_install_uninstall", stack_status == 0,
          cat("status ", static_cast<int>(stack_status), ", installed ", stack_installed));

    // Without crashpad_handler next to the executable the call succeeds and reports false.
    bool crash_installed = false;
    const int crash_status = kui::tour::statusOf([&] {
        crash_installed = kui::CrashReporter::install();
        kui::CrashReporter::uninstall();
    });
    check("diag.crash_reporter_install_uninstall", crash_status == 0,
          cat("status ", static_cast<int>(crash_status), ", installed ", crash_installed));

    // Windows turns the input method off for this thread; other platforms report NOT_SUPPORTED.
#ifdef KUI_CPP_WRAPPER
    const int ime_status = kui::tour::statusOf([] { kui::Platform::disableIme(); });
    check("diag.disable_ime", ime_status == 0 || ime_status == kui::tour::kStatusNotSupported,
          cat("status ", static_cast<int>(ime_status)));
#else
    skip("diag.disable_ime", "the native Platform has no disableIme");
#endif
}

void check_monitors() {
    std::vector<Monitor> list;
    const int status = kui::tour::statusOf([&] { list = kui::Platform::monitors(); });
    check("mon.get_monitor_count", status == 0 && !list.empty(),
          cat("status ", st(status), " count ", list.size()));
    int primaries = 0;
    bool valid = true;
    Monitor listed_primary;
    for (const Monitor& monitor : list) {
        if (monitor.bounds.width <= 0.0f || monitor.bounds.height <= 0.0f || monitor.workArea.width <= 0.0f ||
            monitor.workArea.width > monitor.bounds.width || monitor.scale <= 0.0f) {
            valid = false;
        }
        if (monitor.isPrimary) {
            primaries++;
            listed_primary = monitor;
        }
    }
    check("mon.get_monitor", valid && primaries == 1, cat("valid ", valid ? 1 : 0, ", ", primaries,
                                                           " primary monitor(s)"));

    Monitor primary;
    int result = kui::tour::statusOf([&] { primary = kui::Platform::primaryMonitor(); });
    check("mon.get_primary_monitor", result == 0 && primary.isPrimary && same_rect(primary, listed_primary),
          cat("status ", st(result), " bounds ", bounds_text(primary)));
    check("mon.get_primary_monitor_name", !primary.name.empty() && primary.name == listed_primary.name,
          cat("name '", primary.name, "', the monitor list says '", listed_primary.name, "'"));

    const float cx = primary.bounds.x + primary.bounds.width * 0.5f;
    const float cy = primary.bounds.y + primary.bounds.height * 0.5f;
    Monitor from_point;
    result = kui::tour::statusOf([&] { from_point = kui::Platform::monitorFromPoint(cx, cy); });
    check("mon.get_monitor_from_point", result == 0 && same_rect(from_point, primary) && from_point.isPrimary,
          cat("status ", st(result), " bounds ", bounds_text(from_point)));

    const kui::Point position = g_window->position();
    const float wx = position.x + static_cast<float>(g_window->width()) * 0.5f;
    const float wy = position.y + static_cast<float>(g_window->height()) * 0.5f;
    Monitor from_window;
    result = kui::tour::statusOf([&] { from_window = kui::Platform::monitorFromWindow(g_window->nativeHandle()); });
    check("mon.get_monitor_from_window", result == 0 && contains(from_window, wx, wy),
          cat("status ", st(result), " window centre (", fixed(wx, 0), ", ", fixed(wy, 0), "), monitor ",
              bounds_text(from_window)));
    if (kui::tour::kHasStatusCodes) {
        result = kui::tour::statusOf([] { kui::Platform::monitorFromWindow(nullptr); });
        check("mon.get_monitor_from_window-null", result == kui::tour::kStatusInvalidArg, cat("status ", st(result)));
    } else {
        skip("mon.get_monitor_from_window-null", "the native Platform::monitorFromWindow reports no error status");
    }
}

// ---- F12 DevTools switch (default off) ------------------------------------------------------

void check_f12() {
    const int on = kui::tour::statusOf([] { kui::Platform::setF12DevToolsEnabled(true); });
    const int off = kui::tour::statusOf([] { kui::Platform::setF12DevToolsEnabled(false); });
    check("shell.set_f12_devtools_enabled", on == 0 && off == 0, cat("on ", st(on), " off ", st(off)));
}

// ---- Document::loadFile on a separate document (C++-only check) ---------------------------
// Never on the tour's own document (that would replace the page): a detached Document::create()
// loads a small HTML file written to the temp directory; the file is removed afterwards.

void check_load_file() {
    std::error_code ec;
    const std::filesystem::path file =
        std::filesystem::temp_directory_path(ec) / "kui_api_platform_load_file.html";
    {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out << "<!doctype html><html><body><p id=\"lf-probe\">loaded from file</p></body></html>";
    }
    const auto utf8 = file.u8string();
    const std::string path(utf8.begin(), utf8.end());
    std::string text = "<missing>";
    kui::RefPtr<kui::Document> scratch = kui::Document::create();
    const int result = kui::tour::loadFileStatus(*scratch, path);
    if (kui::Element* probe = scratch->getElementById("lf-probe")) text = probe->textContent();
    std::filesystem::remove(file, ec);
    check("doc.load_file", result == 0 && text == "loaded from file",
          cat("status ", st(result), ", #lf-probe '", text, "'"));
}

// ---- Verdict once the timers have had their turn ----------------------------------------

void finalize() {
    check("time.set_timeout-fired", g_timeout_elapsed >= 45.0,
          cat("fired after ", g_timeout_elapsed, " ms (-1 = never)"));
    check("time.set_interval-ticks", g_interval_ticks == 3, cat(g_interval_ticks, " tick(s), cleared on the third"));
    check("time.clear_timer-cancelled", g_cancelled_fired == 0,
          cat("cleared timeout ran ", g_cancelled_fired, " time(s)"));
    check("time.request_idle-ran", g_idle_ran == 1, cat("idle callback ran ", g_idle_ran, " time(s)"));
    finish();
}

// ---- Panel buttons ------------------------------------------------------------------------

double g_button_started = 0.0;
int g_button_ticks = 0;
kui::u32 g_button_interval = 0;
int g_poll_ran = 0;

void on_timeout_btn() {
    g_button_started = now_ms();
    kui::Platform::setTimeout([] {
        set_text("time-out", cat("timeout fired after ", now_ms() - g_button_started >= 95.0 ? ">= " : "< ", "100 ms"));
    }, 100);
    set_text("time-out", "waiting 100 ms...");
}

void on_interval_btn() {
    g_button_ticks = 0;
    g_button_interval = kui::Platform::setInterval([] {
        if (++g_button_ticks == 3) kui::Platform::clearTimer(g_button_interval);
        set_text("time-out", cat("interval tick ", g_button_ticks, " of 3"));
    }, 50);
}

void on_cancel_btn() {
    const kui::u32 id = kui::Platform::setTimeout([] { set_text("time-out", "the cleared timer fired (bug)"); }, 30);
    const int status = kui::tour::statusOf([&] { kui::Platform::clearTimer(id); });
    set_text("time-out", cat("timer set and cleared: status ", st(status)));
}

void on_poll_btn() {
    const int before = g_poll_ran;
    kui::Platform::postToMainThread([] { g_poll_ran++; });
    kui::Platform::pollEvents();
    set_text("loop-out", cat("posted task ran inside poll_events: ", g_poll_ran == before + 1 ? "yes" : "no"));
}

void on_wait_btn() {
    const double started = now_ms();
    const int status = kui::tour::statusOf([] { kui::Platform::waitEvents(0.05); });
    set_text("loop-out", cat("wait_events(0.05): status ", st(status), ", returned within 1 s: ",
                             now_ms() - started < 1000.0 ? "yes" : "no"));
}

void on_clip_read() {
    const bool has = kui::Platform::hasClipboardText();
    std::string copy;
    if (has) kui::tour::statusOf([&] { copy = kui::Platform::clipboardText(); });
    set_text("clip-out", cat("has text=", has ? 1 : 0, " (", copy.size(), " bytes)"));
}

void on_clip_trip() {
    int outcome = 0;
    set_text("clip-out", clipboard_round_trip(false, &outcome));
}

void on_mon_list() {
    const std::vector<Monitor> list = kui::Platform::monitors();
    std::string text = cat(list.size(), " monitor(s)");
    for (const Monitor& monitor : list) text += " | " + describe(monitor);
    set_text("mon-out", text);
}

void on_mon_window() {
    Monitor monitor;
    if (kui::tour::statusOf([&] { monitor = kui::Platform::monitorFromWindow(g_window->nativeHandle()); }) != 0) {
        set_text("mon-out", "monitor lookup failed");
        return;
    }
    set_text("mon-out", "this window: " + describe(monitor));
}

// Manual: modal.
void on_msg() {
    const kui::Platform::MsgBoxResult result = kui::Platform::messageBox(
        "KUI API tour", "Do you like message boxes?", kui::Platform::MsgBoxType::Question,
        kui::Platform::MsgBoxButtons::YesNo);
    set_text("shell-out", cat("message box answer: ", result == kui::Platform::MsgBoxResult::Yes ? "yes" : "no"));
}

const std::vector<std::string> k_filters = {"HTML pages|*.html;*.htm", "All files|*.*"};

void show_path(const char* what, const kui::Optional<std::string>& path) {
    set_text("shell-out", path ? cat(what, ": status 0 ", *path) : cat(what, ": cancelled"));
}

// Manual: the three file dialogs are modal.
void on_open() {
    show_path("open", kui::Platform::openFileDialog(kui::Platform::FileDialogOptions("Open a page", "", k_filters)));
}

// The multi-selection Open dialog: every chosen path, in the order the system reports them.
void on_open_many() {
    const std::vector<std::string> paths =
        kui::Platform::openFilesDialog(kui::Platform::FileDialogOptions("Open pages", "", k_filters));
    std::string text = paths.empty() ? std::string("open several: cancelled")
                                     : cat("open several: ", paths.size(), " file(s)");
    for (const std::string& path : paths) text += " | " + path;
    set_text("shell-out", text);
}

void on_save() {
    show_path("save", kui::Platform::saveFileDialog(
                          kui::Platform::FileDialogOptions("Save the page as", "tour.html", k_filters)));
}

void on_folder() { show_path("folder", kui::Platform::selectFolderDialog("Pick a folder")); }

// Manual: opens the system browser.
void on_url() {
    const int status = kui::tour::statusOf([] { kui::Platform::openUrl("https://example.com/"); });
    set_text("shell-out", cat("open_url: status ", st(status)));
}

// Clicks on #id run `handler` (a missing button is reported as a failed check).
void on_click(const char* id, std::function<void()> handler) {
    kui::Element* button = g_doc->getElementById(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler](kui::Event&) {
        try {
            handler();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "kui_api_platform: %s\n", error.what());
        }
    });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — Platform services",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load("api_tours/platform")) return 2;
    host.start();
    g_doc = window->document();
    g_window = window.get();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);

    runGroup("time", check_clock_and_timers);
    runGroup("loop", check_event_loop);
    runGroup("clip", check_clipboard);
    runGroup("mon", check_monitors);
    runGroup("shell", check_f12);
    runGroup("doc", check_load_file);
    runGroup("diag", check_diagnostics);
    kui::Platform::setTimeout(finalize, 700);

    on_click("btn-timeout", on_timeout_btn);
    on_click("btn-interval", on_interval_btn);
    on_click("btn-cancel", on_cancel_btn);
    on_click("btn-idle", [] { kui::Platform::requestIdle([] { set_text("time-out", "idle callback ran"); }); });
    on_click("btn-post", [] {
        kui::Platform::postToMainThread([] { set_text("time-out", "posted task ran on the UI thread"); });
    });
    on_click("btn-poll", on_poll_btn);
    on_click("btn-wait", on_wait_btn);
    on_click("btn-clip-read", on_clip_read);
    on_click("btn-clip-trip", on_clip_trip);
    on_click("btn-mon-list", on_mon_list);
    on_click("btn-mon-window", on_mon_window);
    on_click("btn-msg", on_msg);
    on_click("btn-open", on_open);
    on_click("btn-open-many", on_open_many);
    on_click("btn-save", on_save);
    on_click("btn-folder", on_folder);
    on_click("btn-url", on_url);
    on_click("btn-f12-on", [] {
        set_text("shell-out", kui::tour::statusOf([] { kui::Platform::setF12DevToolsEnabled(true); }) == 0
                                  ? "F12 enabled: F12 opens DevTools in the browser"
                                  : "set_f12_devtools_enabled failed");
    });
    on_click("btn-f12-off", [] {
        set_text("shell-out", kui::tour::statusOf([] { kui::Platform::setF12DevToolsEnabled(false); }) == 0
                                  ? "F12 disabled"
                                  : "set_f12_devtools_enabled failed");
    });
    return kui::Platform::run();
}
