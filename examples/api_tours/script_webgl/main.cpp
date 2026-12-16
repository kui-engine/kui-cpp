// API 巡览：脚本引擎控制与宿主驱动的 WebGL 页面（examples/api_tours/script_webgl）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/script_webgl/。
// 启动时宿主与页面里的 Lua 交换每种脚本值、双向调用（宿主调 Lua、Lua 调宿主）、试指令数 / 内存上限、print、evalFile 与文档重新绑定，
// 再看 WebGL 场景前进、暂停、继续。每条检查在 #tour-log 写一行，#tour-result 最后是「PASS n/n」。面板按钮手动重复这些调用。
//
// 这份源码同时编成原生 C++（kui_api_script_webgl）与 C++ Wrapper（kui_cpp_api_script_webgl）。两边的脚本值、ScriptResult、
// registerFunction / setGlobal / getGlobal / callFunction 形状相同；差异只有一处：「上一次的错误」（get_last_error.cleared）——Wrapper 读
// ScriptEngine::lastError，原生 C++ 的引擎没有这个状态，核等价语义「成功的调用不带错误」（见 last_error_after）。
// 函数值：C++ 函数交给 Lua（setGlobal / registerFunction）时成为 KUI 函数；从 Lua 取回的函数值（getGlobal、调用结果）可以直接调用；
// 每次 getGlobal 取回一个函数就多持有一份，ScriptValue 丢掉时放掉。注册的 C++ 函数抛异常，异常文字成为 Lua 错误。
// setPrintHandler 换掉旧处理器时释放它（set_print_handler.release 看第一个处理器捕获的状态过期）。
#include <kui/kui.h>

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "../../native/common/tour_runtime.h"

#ifdef KUI_HAS_SCRIPTING

namespace {

using kui::ScriptValue;
using kui::tour::cat;
using kui::tour::check;

constexpr const char* kEntryId = "api_tours/script_webgl";

kui::Document* g_doc = nullptr;
kui::ScriptEngine* g_script = nullptr;

std::string num(double value) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "%g", value);
    return buf;
}

void set_text(const char* id, const std::string& text) {
    if (kui::Element* element = g_doc->getElementById(id)) element->setTextContent(text);
}

std::string get_text(const char* id) {
    kui::Element* element = g_doc->getElementById(id);
    return element ? element->textContent() : std::string();
}

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

// ---- Script value helpers -----------------------------------------------------------------

const char* const k_kind_names[] = {"nil", "bool", "int", "float", "string", "function", "userdata"};

const char* kind_name(const ScriptValue& value) {
    const int kind = static_cast<int>(value.type);
    return kind >= 0 && kind <= ScriptValue::UserData ? k_kind_names[kind] : "?";
}

bool is_function(const ScriptValue& value) { return value.type == ScriptValue::Function; }

kui::ScriptResult eval(const std::string& code) { return g_script->eval(code, "tour"); }

bool eval_bool(const std::string& code) {
    const kui::ScriptResult result = eval(code);
    return result.success && result.value.type == ScriptValue::Bool && result.value.asBool();
}

kui::ScriptResult call(const std::string& name, const std::vector<ScriptValue>& args = {}) {
    return g_script->callFunction(name, args);
}

std::int64_t frame_count() {
    const kui::ScriptResult result = call("getFrameCount");
    return result.success ? result.value.asInt() : -1;
}

// Calls a function value that came back from Lua (kui_script_function_call).
ScriptValue invoke(const ScriptValue& function, const std::vector<ScriptValue>& args = {}) {
    if (!is_function(function)) return ScriptValue::nil();
    return function.asFunction()(args);
}

// 「上一次的错误」：Wrapper 有 ScriptEngine::lastError（C ABI kui_script_engine_get_last_error）；原生 C++ 的引擎没有这个状态，
// 每次调用的错误都在它自己的 ScriptResult::error 里——原生侧核的是等价语义「成功的调用不带错误」。
std::string last_error_after(const kui::ScriptResult& result) {
#ifdef KUI_CPP_WRAPPER
    (void)result;
    return g_script->lastError();
#else
    return result.error;
#endif
}

// ---- Host functions Lua can call (registerFunction / function values) --------------------

int g_reports = 0;

void register_host_functions() {
    // host_report(frames, fps): Lua's render loop reports progress; the host shows it.
    g_script->registerFunction("host_report", [](const std::vector<ScriptValue>& args) {
        char text[96];
        g_reports++;
        std::snprintf(text, sizeof text, "frames=%.0f | fps=%.0f", args.size() > 0 ? args[0].asFloat() : 0.0,
                      args.size() > 1 ? args[1].asFloat() : 0.0);
        set_text("gl-report", text);
        return ScriptValue::nil();
    });
    // host_kind(v): names the kind of value the host received.
    g_script->registerFunction("host_kind", [](const std::vector<ScriptValue>& args) {
        return ScriptValue::from(args.empty() ? "nil" : kind_name(args[0]));
    });
    // host_fail(): a host error becomes a Lua error with this message.
    g_script->registerFunction("host_fail", [](const std::vector<ScriptValue>&) -> ScriptValue {
        throw std::runtime_error("host says no");
    });
}

// host_double(x): a host function handed to Lua as a value.
ScriptValue host_double(const std::vector<ScriptValue>& args) {
    if (args.empty()) throw std::runtime_error("host_double needs an argument");
    return args[0].type == ScriptValue::Int ? ScriptValue::from(args[0].asInt() * 2)
                                            : ScriptValue::from(args[0].asFloat() * 2);
}

// ---- Globals: every value kind through setGlobal / getGlobal ------------------------------

void check_globals() {
    g_script->setGlobal("t_nil", ScriptValue::nil());
    {
        const ScriptValue value = g_script->getGlobal("t_nil");
        const ScriptValue missing = g_script->getGlobal("no_such_global");
        check("global.nil", value.isNil() && missing.isNil(),
              cat("types ", static_cast<int>(value.type), " / ", static_cast<int>(missing.type)));
    }

    g_script->setGlobal("t_bool", ScriptValue::from(true));
    {
        const ScriptValue value = g_script->getGlobal("t_bool");
        check("global.bool", value.type == ScriptValue::Bool && value.asBool() && eval_bool("return t_bool == true"),
              cat("type ", static_cast<int>(value.type), " value ", value.asBool()));
    }

    g_script->setGlobal("t_int", ScriptValue::from(static_cast<kui::i64>(42)));
    {
        const ScriptValue value = g_script->getGlobal("t_int");
        check("global.int", value.type == ScriptValue::Int && value.asInt() == 42 &&
              eval_bool("return math.type(t_int) == 'integer'"),
              cat("type ", static_cast<int>(value.type), " value ", value.asInt()));
    }

    g_script->setGlobal("t_float", ScriptValue::from(2.5));
    {
        const ScriptValue value = g_script->getGlobal("t_float");
        check("global.float", value.type == ScriptValue::Float && value.asFloat() == 2.5 &&
              eval_bool("return math.type(t_float) == 'float'"),
              cat("type ", static_cast<int>(value.type), " value ", num(value.asFloat())));
    }

    const std::string hello = "h\xc3\xa9llo, KUI";
    g_script->setGlobal("t_str", ScriptValue::from(hello));
    {
        const ScriptValue value = g_script->getGlobal("t_str");
        check("global.string", value.asString() == hello && value.asString().size() == 11 &&
              eval_bool("return #t_str == 11"),
              cat("text '", value.asString(), "' length ", value.asString().size()));
    }

    // The page's own globals are what the scene reads every frame.
    {
        const ScriptValue value = g_script->getGlobal("gl_ready");
        check("webgl.page_ready", value.type == ScriptValue::Bool && value.asBool(),
              cat("gl_ready type ", static_cast<int>(value.type), ", #gl-status '", get_text("gl-status"), "'"));
    }
}

// ---- Calls: host -> Lua (callFunction) and Lua -> host (registerFunction) ----------------

void check_calls() {
    {
        const kui::ScriptResult result = call("setSpeed", {ScriptValue::from(1.5)});
        const ScriptValue speed = g_script->getGlobal("speed");
        check("call_function.setSpeed", result.success && result.value.asFloat() == 1.5 && speed.asFloat() == 1.5,
              cat("ok ", result.success, " returned ", num(result.value.asFloat()), ", global speed ",
                  num(speed.asFloat())));
    }
    call("setSpeed", {ScriptValue::from(1.0)});

    {
        const kui::ScriptResult first = call("togglePause");
        const kui::ScriptResult second = call("togglePause");
        check("call_function.togglePause", first.value.type == ScriptValue::Bool && first.value.asBool() &&
              second.value.type == ScriptValue::Bool && !second.value.asBool(),
              cat("first ", static_cast<int>(first.value.type), "/", first.value.asBool(), " second ",
                  static_cast<int>(second.value.type), "/", second.value.asBool()));
    }

    {
        const kui::ScriptResult result = call("noSuchFunction");
        check("get_last_error.missing_function", !result.success && has(result.error, "noSuchFunction"),
              cat("ok ", result.success, " error '", result.error, "'"));
    }
    {
        const kui::ScriptResult result = call("getFrameCount");
        const std::string text = last_error_after(result);
        check("get_last_error.cleared", result.success && result.value.type == ScriptValue::Int && text.empty(),
              cat("ok ", result.success, " type ", static_cast<int>(result.value.type), " error '", text, "'"));
    }

    register_host_functions();
    {
        const kui::ScriptResult result = eval("return hostKinds()");
        check("register_function.kinds",
              result.success && result.value.asString() == "nil,bool,int,float,string,function",
              cat("ok ", result.success, " kinds '", result.value.asString(), "' ", result.error));
    }
    {
        const kui::ScriptResult result =
            eval("local ok, e = pcall(host_fail) return (not ok) and tostring(e) or 'no error'");
        check("register_function.error", result.success && has(result.value.asString(), "host says no"),
              cat("ok ", result.success, " '", result.value.asString(), "'"));
    }
}

// ---- Function values: create, call, retain, release (host and Lua functions) --------------

ScriptValue g_counter;  // a Lua closure the "Lua counter++" button keeps calling
ScriptValue g_double;   // host_double as Lua holds it (the global host_double)

void check_functions() {
    // A C++ function handed to Lua as a value (kui_script_function_create inside setGlobal).
    g_script->setGlobal("host_double", ScriptValue::fromFunction(host_double));
    {
        const kui::ScriptResult result = eval("return applyTwice(host_double, 5)");
        check("function_create.as_lua_value", result.success && result.value.asInt() == 20,
              cat("ok ", result.success, " value ", result.value.asInt(), " ", result.error));
    }

    // The same function read back from Lua is a KUI function handle; calling it goes through KUI.
    g_double = g_script->getGlobal("host_double");
    {
        const ScriptValue value = invoke(g_double, {ScriptValue::from(static_cast<kui::i64>(21))});
        check("function_call.host", is_function(g_double) && value.type == ScriptValue::Int && value.asInt() == 42,
              cat("handle ", is_function(g_double), " type ", static_cast<int>(value.type), " value ", value.asInt()));
    }

    // A second owned handle (another getGlobal) works on its own and is released when dropped;
    // the first handle and Lua's reference are independent of it.
    {
        ScriptValue copy = g_script->getGlobal("host_double");
        const bool retained = is_function(copy);
        const ScriptValue value = invoke(copy, {ScriptValue::from(static_cast<kui::i64>(4))});
        copy = ScriptValue::nil();  // releases the second handle
        const ScriptValue again = invoke(g_double, {ScriptValue::from(static_cast<kui::i64>(5))});
        check("function_retain_release", retained && value.asInt() == 8 && again.asInt() == 10 &&
              eval_bool("return host_double(3) == 6"),
              cat("retain ", retained, " value ", value.asInt(), " first handle after release ", again.asInt()));
    }

    // getGlobal returns a Lua function as an owned value; keep it to call it later.
    {
        const ScriptValue make = g_script->getGlobal("makeCounter");
        const ScriptValue counter = invoke(make);
        if (is_function(counter)) g_counter = counter;
        std::int64_t got[3] = {0, 0, 0};
        for (int index = 0; index < 3 && is_function(g_counter); ++index) got[index] = invoke(g_counter).asInt();
        check("get_global.function", is_function(make) && is_function(g_counter) && got[0] == 1 && got[1] == 2 &&
              got[2] == 3,
              cat("makeCounter ", is_function(make), " counter ", is_function(g_counter), " values ", got[0], ",",
                  got[1], ",", got[2]));
    }

    // A Lua error inside a Lua function yields nil (kui_c.h, as in native C++).
    {
        const ScriptValue fails = g_script->getGlobal("luaFails");
        ScriptValue value = ScriptValue::from(static_cast<kui::i64>(-1));
        std::string error;
        try {
            value = invoke(fails);
        } catch (const std::exception& thrown) {
            error = thrown.what();
        }
        check("function_call.lua_error_is_nil", is_function(fails) && value.isNil(),
              cat("handle ", is_function(fails), " type ", static_cast<int>(value.type), " ", error));
    }
}

// ---- Limits and resource usage -----------------------------------------------------------

// ---- Timers: the engine runs due timers only when the host ticks it ---------------------------

void check_timers() {
    // A timer is due `delay` after the engine's clock when the script scheduled it; ticking the
    // current time first makes the test independent of any earlier tick.
    const double now = kui::Platform::now();
    g_script->tickTimers(now);
    const kui::ScriptResult scheduled = eval("tour_timer_fired = false; setTimeout(function() tour_timer_fired = true end, 50)");
    g_script->tickTimers(now + 10.0);
    const bool before = eval_bool("return tour_timer_fired == false");
    g_script->tickTimers(now + 100.0);
    const bool after = eval_bool("return tour_timer_fired == true");
    check("timers.tick_timers", scheduled.success && before && after,
          cat("scheduled ", scheduled.success, ", fired too early ", !before, ", fired after the tick ", after));
}

void check_limits() {
    const std::size_t memory = g_script->memoryUsageBytes();
    const std::size_t memory_limit = g_script->memoryLimitBytes();
    const std::uint64_t instructions = g_script->instructionLimit();
    check("get_resource_usage.defaults", memory > 0 && memory_limit == 256u * 1024 * 1024 &&
          instructions == 100000000u,
          cat("memory ", memory, " limit ", memory_limit, " instructions ", instructions));

    g_script->setInstructionLimit(10000);
    std::uint64_t instructions_now = g_script->instructionLimit();
    {
        const kui::ScriptResult result = eval("while true do end");
        check("set_instruction_limit.stops_loop", instructions_now == 10000 && !result.success &&
              has(result.error, "instruction limit"),
              cat("limit ", instructions_now, " ok ", result.success, " error '", result.error, "'"));
    }
    g_script->setInstructionLimit(instructions);
    instructions_now = g_script->instructionLimit();
    {
        const kui::ScriptResult result = eval("local n = 0 for i = 1, 100000 do n = n + i end return n");
        check("set_instruction_limit.restore", instructions_now == instructions && result.success &&
              result.value.asInt() == 5000050000LL,
              cat("limit ", instructions_now, " ok ", result.success, " value ", result.value.asInt()));
    }

    g_script->setMemoryLimit(memory + 1024 * 1024);
    std::size_t memory_limit_now = g_script->memoryLimitBytes();
    {
        const kui::ScriptResult result = eval("local s = string.rep('x', 16 * 1024 * 1024) return #s");
        check("set_memory_limit.refuses", memory_limit_now == memory + 1024 * 1024 && !result.success &&
              has(result.error, "memory"),
              cat("limit ", memory_limit_now, " ok ", result.success, " error '", result.error, "'"));
    }
    g_script->setMemoryLimit(memory_limit);
    memory_limit_now = g_script->memoryLimitBytes();
    {
        const kui::ScriptResult result = eval(
            "local s = string.rep('x', 16 * 1024 * 1024) local n = #s s = nil collectgarbage() return n");
        check("set_memory_limit.restore", memory_limit_now == memory_limit && result.success &&
              result.value.asInt() == 16 * 1024 * 1024,
              cat("limit ", memory_limit_now, " ok ", result.success, " value ", result.value.asInt()));
    }
}

// ---- print, evalFile, document binding ----------------------------------------------------

int g_prints = 0;

// The handler kept after the tour: shows Lua's print() output in #print-out.
void show_print(const std::string& message) { set_text("print-out", cat("#", ++g_prints, " ", message)); }

// Writes a small Lua file into the temp directory; returns its path (empty on failure).
std::string write_lua_file() {
    std::string dir = kui::examples::environmentValue("TEMP");
    if (dir.empty()) dir = kui::examples::environmentValue("TMPDIR");
    if (dir.empty()) dir = "/tmp";
    const std::string path = dir + "/kui_api_script_webgl_cpp.lua";
    std::ofstream file(path, std::ios::binary);
    if (!file) return {};
    file << "from_file = 'loaded'\nreturn 6 * 7\n";
    return file ? path : std::string();
}

void check_print_file_binding() {
    {
        auto printed = std::make_shared<std::string>();
        std::weak_ptr<std::string> watch = printed;
        g_script->setPrintHandler([printed](const std::string& message) { *printed = message; });
        eval("print('hello', 42)");
        const std::string captured = *printed;
        printed.reset();  // the handler now holds the only reference
        check("set_print_handler.captures", captured == "hello\t42", cat("captured '", captured, "'"));
        // kui_c.h: replacing the handler releases the old one (here: frees the std::function).
        g_script->setPrintHandler(show_print);
        check("set_print_handler.release", watch.expired(), "the replaced handler was not released");
    }

    {
        const std::string path = write_lua_file();
        kui::ScriptResult result;
        if (!path.empty()) result = g_script->evalFile(path);
        const ScriptValue loaded = g_script->getGlobal("from_file");
        check("eval_file.runs", result.success && result.value.type == ScriptValue::Int &&
              result.value.asInt() == 42 && loaded.asString() == "loaded",
              cat("ok ", result.success, " value ", result.value.asInt(), " from_file '", loaded.asString(), "'"));
        if (!path.empty()) std::remove(path.c_str());
    }
    {
        const kui::ScriptResult result = g_script->evalFile("no/such/file.lua");
        check("eval_file.missing", !result.success && !result.error.empty(),
              cat("ok ", result.success, " error '", result.error, "'"));
    }

    g_script->unbindDocument();
    check("unbind_document", eval_bool("return document == nil"), "document still bound");
    g_script->bindDocument(g_doc);
    check("bind_document.again", eval_bool("return document:getElementById('gl-canvas') ~= nil"),
          "document not usable after re-binding");
}

// ---- Asynchronous part: the WebGL scene advances, pauses and resumes ---------------------

std::int64_t g_frames_mark = 0;

void phase_resumed() {
    const std::int64_t now = frame_count();
    check("webgl.resume", now > g_frames_mark, cat("frames ", now, " after resume, ", g_frames_mark, " while paused"));
    kui::tour::finish();
}

void phase_paused() {
    const std::int64_t now = frame_count();
    check("webgl.pause_stops", now == g_frames_mark, cat("frames ", g_frames_mark, " -> ", now, " while paused"));
    call("togglePause");
    kui::Platform::setTimeout([] { phase_resumed(); }, 400);
}

void phase_pausing() {
    g_frames_mark = frame_count();
    kui::Platform::setTimeout([] { phase_paused(); }, 300);
}

void phase_running() {
    const std::int64_t now = frame_count();
    check("webgl.frames_advance", now > g_frames_mark, cat("frames ", g_frames_mark, " -> ", now));
    const std::string report = get_text("gl-report");
    check("register_function.host_report", g_reports > 0 && report.rfind("frames=", 0) == 0,
          cat("host_report calls ", g_reports, ", #gl-report '", report, "'"));
    call("togglePause");
    const ScriptValue paused = g_script->getGlobal("paused");
    check("webgl.paused_global", paused.type == ScriptValue::Bool && paused.asBool(),
          cat("paused type ", static_cast<int>(paused.type), " value ", paused.asBool()));
    // Let a frame already in flight land before taking the paused mark.
    kui::Platform::setTimeout([] { phase_pausing(); }, 100);
}

// ---- Panel buttons -----------------------------------------------------------------------

void on_gl_pause() {
    const kui::ScriptResult result = call("togglePause");
    set_text("gl-state", result.value.asBool() ? "paused" : "running");
}

void on_gl_speed() {
    const kui::ScriptResult result = call("setSpeed", {ScriptValue::from(3.0)});
    set_text("gl-out", "speed=" + num(result.value.asFloat()));
}

void on_gl_tint() {
    static const char* const tints[] = {"sky", "rose", "lime"};
    const std::string current = g_script->getGlobal("tint").asString();
    int index = 0;
    while (index < 3 && current != tints[index]) ++index;
    const char* next = tints[(index + 1) % 3];
    g_script->setGlobal("tint", ScriptValue::from(next));
    set_text("gl-out", cat("tint=", next));
}

void on_gl_scale() {
    const double next = g_script->getGlobal("scale").asFloat() < 0.65 ? 0.8 : 0.5;
    g_script->setGlobal("scale", ScriptValue::from(next));
    set_text("gl-out", "scale=" + num(next));
}

void on_gl_frames() { set_text("gl-out", cat("frames=", frame_count())); }

void on_val_roundtrip() {
    static const char* const globals[] = {"t_nil", "t_bool", "t_int", "t_float", "t_str", "makeCounter"};
    std::string text;
    for (const char* name : globals) text += (text.empty() ? "" : ",") + std::string(kind_name(g_script->getGlobal(name)));
    set_text("val-out", text);
}

void on_val_kinds() { set_text("val-out", "host saw: " + eval("return hostKinds()").value.asString()); }

void on_val_double() {
    const ScriptValue value = invoke(g_double, {ScriptValue::from(static_cast<kui::i64>(21))});
    set_text("val-out", cat("host_double(21) = ", value.asInt()));
}

void on_val_counter() { set_text("val-out", cat("counter=", invoke(g_counter).asInt())); }

void on_lim_loop() {
    const std::uint64_t saved = g_script->instructionLimit();
    g_script->setInstructionLimit(10000);
    const kui::ScriptResult result = eval("while true do end");
    g_script->setInstructionLimit(saved);
    set_text("lim-out", "stopped: " + result.error);
}

void on_lim_mem() {
    const std::size_t memory = g_script->memoryUsageBytes();
    const std::size_t saved = g_script->memoryLimitBytes();
    g_script->setMemoryLimit(memory + 1024 * 1024);
    const kui::ScriptResult result = eval("local s = string.rep('x', 16 * 1024 * 1024) return #s");
    g_script->setMemoryLimit(saved == SIZE_MAX ? 0 : saved);
    set_text("lim-out", "refused: " + result.error);
}

void on_lim_usage() {
    set_text("lim-out", cat("memory=", g_script->memoryUsageBytes() / 1024, " KiB | limit=",
                            g_script->memoryLimitBytes() / (1024 * 1024), " MiB | instructions=",
                            g_script->instructionLimit()));
}

void on_lim_error() { set_text("lim-out", "last error: " + call("noSuchFunction").error); }

void on_io_print() { eval("print('hello from Lua', frames > 0)"); }

void on_io_file() {
    const std::string path = write_lua_file();
    long long value = -1;
    if (!path.empty()) {
        const kui::ScriptResult result = g_script->evalFile(path);
        if (result.success) value = result.value.asInt();
        std::remove(path.c_str());
    }
    set_text("io-out", cat("eval_file -> ", value));
}

void on_io_rebind() {
    g_script->unbindDocument();
    const bool unbound = eval_bool("return document == nil");
    g_script->bindDocument(g_doc);
    const bool rebound = eval_bool("return document ~= nil");
    set_text("io-out", cat("unbound: document=", unbound ? "nil" : "set", " | rebound: document=",
                           rebound ? "set" : "nil"));
}

// Clicks on #id run `handler` (a missing button is reported as a failed check; a throwing
// Wrapper call is reported on stderr instead of escaping the listener).
void on_click(const char* id, void (*handler)()) {
    kui::Element* button = g_doc->getElementById(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler, id](kui::Event&) {
        try {
            handler();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "kui_api_script_webgl: #%s: %s\n", id, error.what());
        }
    });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — script engine & WebGL",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);
    g_script = host.script();
    if (!g_script) {
        check("script.available", false, "no script engine");
        kui::tour::finish();
        return kui::Platform::run();
    }

    kui::tour::runGroup("global", check_globals);
    kui::tour::runGroup("call", check_calls);
    kui::tour::runGroup("function", check_functions);
    kui::tour::runGroup("limit", check_limits);
    kui::tour::runGroup("timers", check_timers);
    kui::tour::runGroup("io", check_print_file_binding);
    // 剩下的要等帧：场景必须前进、暂停时停住、继续后再走。
    g_frames_mark = frame_count();
    kui::Platform::setTimeout([] { kui::tour::runGroup("webgl", phase_running); }, 600);

    on_click("btn-gl-pause", on_gl_pause);
    on_click("btn-gl-speed", on_gl_speed);
    on_click("btn-gl-tint", on_gl_tint);
    on_click("btn-gl-scale", on_gl_scale);
    on_click("btn-gl-frames", on_gl_frames);
    on_click("btn-val-roundtrip", on_val_roundtrip);
    on_click("btn-val-kinds", on_val_kinds);
    on_click("btn-val-double", on_val_double);
    on_click("btn-val-counter", on_val_counter);
    on_click("btn-lim-loop", on_lim_loop);
    on_click("btn-lim-mem", on_lim_mem);
    on_click("btn-lim-usage", on_lim_usage);
    on_click("btn-lim-error", on_lim_error);
    on_click("btn-io-print", on_io_print);
    on_click("btn-io-file", on_io_file);
    on_click("btn-io-rebind", on_io_rebind);
    return kui::Platform::run();
}

#else  // 原生 C++ 构建没开脚本（KUI_ENABLE_SCRIPTING=OFF）：这个巡览整个讲的就是脚本引擎，只显示页面并如实判 FAIL。

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — script engine & WebGL",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load("api_tours/script_webgl")) return 2;
    host.start();
    kui::tour::begin(*window->document());
    kui::tour::bindThemeButton(*window->document());
    kui::tour::check("script.available", false, "this build has no script engine (KUI_ENABLE_SCRIPTING=OFF)");
    kui::tour::finish();
    return kui::Platform::run();
}

#endif  // KUI_HAS_SCRIPTING
