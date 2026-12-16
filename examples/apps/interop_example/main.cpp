// Lua Interop：宿主与页面的 Lua 互相调用，只用各语言（C++ 原生、C++ Wrapper、C、Go、Rust）都有的通用脚本接口。
// - Lua → 宿主：宿主用 ScriptEngine::registerFunction 登记全局函数 host_add / host_reverse / host_sum / host_is_prime，
//   页面 Lua 直接按全局函数调用；参数不对时返回 nil（记为一次失败），调用没登记的名字在 Lua 里是普通的运行错误（页面用 pcall 接住）。
// - 宿主 → Lua：宿主用 ScriptEngine::callFunction 按名字调页面定义的 luaGreet / luaFactorial / luaFibonacci / luaUpper；
//   名字不存在时结果的 success 为假、error 是错误文字，不会崩。
// - 事件与属性往返：Lua 在 #eventBox 上写 data-op / data-value 并派发自定义事件 host-request；宿主的监听器读属性、算出结果，
//   写回 data-result 与 data-replies（第几次答复），再派发 host-reply，页面的 Lua 监听器把结果写进日志。
// - 异步任务调度：Lua 调 host_schedule(n) 排一个「数 n 以下有多少个素数」的任务，拿到任务号；宿主的定时器每 30 ms 做 2000 个数，
//   每做完一批调 Lua 的 onTask(id, "running" | "done", 已做, 总数, 已找到) 汇报进度；任务按排队顺序一个一个做。host_cancel(id) 取消还没做完的任务，
//   返回取消时已做的个数（任务已经做完或不存在时返回 false）。
// - 往返耗时：宿主调 10000 次 luaAdd，再让 Lua 的 luaHostLoop 连调 10000 次 host_add，用 Platform::now 计时。
// - 调用次数：宿主自己数每个宿主函数被 Lua 调了几次、失败几次，以及宿主调每个 Lua 函数几次、失败几次（Reset 清零）。
// 页面（同目录 page.html，各语言共用）里是 Lua 函数与界面行为；宿主函数、任务队列与统计在这里。
// 旧版演示的 InteropBridge（registerNative / batchCall / benchmark）要直接写 Lua C API，SDK 不带 Lua 头文件，C / Go / Rust 也没有对应接口，
// 所以本示例只演示上面这些通用接口。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/interop_example";

#ifdef KUI_HAS_SCRIPTING

constexpr int kTaskBatch = 2000;      // 每拍做多少个数
constexpr unsigned kTaskIntervalMs = 30;
constexpr int kTaskMax = 1000000;     // host_schedule 接受的上限
constexpr int kBenchCalls = 10000;

using kui::ScriptValue;

kui::Document* g_doc = nullptr;
kui::ScriptEngine* g_script = nullptr;

// ---- 调用次数（宿主函数被 Lua 调用 / 宿主调 Lua 函数），按固定顺序显示 ----
struct Counter {
    const char* name;
    int calls = 0;
    int failed = 0;
};
std::vector<Counter> g_hostCounters = {{"host_add"}, {"host_reverse"}, {"host_sum"}, {"host_is_prime"}, {"host_schedule"}, {"host_cancel"}};
std::vector<Counter> g_luaCounters = {{"luaGreet"}, {"luaFactorial"}, {"luaFibonacci"}, {"luaUpper"}, {"noSuchFunction"},
                                      {"luaAdd"}, {"luaHostLoop"}, {"onTask"}};
bool g_statsQueued = false;

Counter& counter(std::vector<Counter>& list, const std::string& name) {
    for (auto& item : list)
        if (name == item.name) return item;
    return list.front();   // 只会传上面列出的名字
}

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void renderStats() {
    g_statsQueued = false;
    std::string html;
    const auto group = [&html](const char* title, const std::vector<Counter>& list) {
        html += "<tr class=\"group\"><td colspan=\"3\">" + std::string(title) + "</td></tr>";
        for (const auto& item : list)
            html += "<tr id=\"stat-" + std::string(item.name) + "\"><td>" + item.name + "</td><td class=\"num\">" +
                    std::to_string(item.calls) + "</td><td class=\"num\">" + std::to_string(item.failed) + "</td></tr>";
    };
    group("Lua \xE2\x86\x92 host", g_hostCounters);
    group("Host \xE2\x86\x92 Lua", g_luaCounters);
    if (auto* body = byId("statsBody")) body->setInnerHTML(html);
}

// 计数随调用随时变（往返计时一次就是上万次），表格不逐次重画：登记一次重画，当前这段代码跑完之后的下一个定时器回调里画。
void queueStats() {
    if (g_statsQueued) return;
    g_statsQueued = true;
    kui::Platform::setTimeout([] { renderStats(); }, 0);
}

// 宿主函数的统一包装：计数，结果是 nil 时记一次失败（参数不对）。
void registerHost(const char* name, std::function<ScriptValue(const std::vector<ScriptValue>&)> body) {
    g_script->registerFunction(name, [name, body](const std::vector<ScriptValue>& args) {
        auto& item = counter(g_hostCounters, name);
        ++item.calls;
        ScriptValue result = body(args);
        if (result.isNil()) ++item.failed;
        queueStats();
        return result;
    });
}

// 宿主调 Lua 的统一包装：计数，success 为假时记一次失败。
kui::ScriptResult callLua(const char* name, const std::vector<ScriptValue>& args = {}) {
    auto& item = counter(g_luaCounters, name);
    ++item.calls;
    auto result = g_script->callFunction(name, args);
    if (!result.success) ++item.failed;
    queueStats();
    return result;
}

bool isNumber(const ScriptValue& value) { return value.type == ScriptValue::Int || value.type == ScriptValue::Float; }

bool isPrime(std::int64_t n) {
    if (n < 2) return false;
    for (std::int64_t d = 2; d * d <= n; ++d)
        if (n % d == 0) return false;
    return true;
}

// UTF-8 字符串按码点切开（反转、数长度都按码点，中文不会被切坏）。
std::vector<std::string> codePoints(const std::string& text) {
    std::vector<std::string> points;
    for (std::size_t i = 0; i < text.size();) {
        std::size_t length = 1;
        const auto lead = static_cast<unsigned char>(text[i]);
        if (lead >= 0xF0) length = 4;
        else if (lead >= 0xE0) length = 3;
        else if (lead >= 0xC0) length = 2;
        length = std::min(length, text.size() - i);
        points.push_back(text.substr(i, length));
        i += length;
    }
    return points;
}

std::string reversed(const std::string& text) {
    auto points = codePoints(text);
    std::string out;
    for (auto it = points.rbegin(); it != points.rend(); ++it) out += *it;
    return out;
}

// 结果在日志里的写法：字符串加引号，整数原样，失败写 failed: 错误文字。
std::string shown(const kui::ScriptResult& result) {
    if (!result.success) return "failed: " + std::string(result.error);
    const auto& value = result.value;
    switch (value.type) {
        case ScriptValue::String: return "\"" + std::string(value.asString()) + "\"";
        case ScriptValue::Int: return std::to_string(value.asInt());
        case ScriptValue::Bool: return value.asBool() ? "true" : "false";
        case ScriptValue::Nil: return "nil";
        default: return "(other)";
    }
}

// ---- 宿主函数（给 Lua 调） ----
void registerHostFunctions() {
    // 两个整数相加得整数；有小数就按小数加；不是两个数返回 nil
    registerHost("host_add", [](const std::vector<ScriptValue>& args) {
        if (args.size() != 2 || !isNumber(args[0]) || !isNumber(args[1])) return ScriptValue::nil();
        if (args[0].type == ScriptValue::Int && args[1].type == ScriptValue::Int)
            return ScriptValue::from(static_cast<std::int64_t>(args[0].asInt() + args[1].asInt()));
        return ScriptValue::from(args[0].asFloat() + args[1].asFloat());
    });
    registerHost("host_reverse", [](const std::vector<ScriptValue>& args) {
        if (args.size() != 1 || args[0].type != ScriptValue::String) return ScriptValue::nil();
        return ScriptValue::from(reversed(std::string(args[0].asString())));
    });
    // 任意多个数求和（全是整数得整数）
    registerHost("host_sum", [](const std::vector<ScriptValue>& args) {
        std::int64_t whole = 0;
        double real = 0;
        bool allInt = true;
        for (const auto& arg : args) {
            if (!isNumber(arg)) return ScriptValue::nil();
            if (arg.type == ScriptValue::Int) whole += arg.asInt();
            else allInt = false;
            real += arg.asFloat();
        }
        return allInt ? ScriptValue::from(whole) : ScriptValue::from(real);
    });
    // 只收 0 ～ 2^31-1 的整数（试除到平方根，最多四万多次）
    registerHost("host_is_prime", [](const std::vector<ScriptValue>& args) {
        if (args.size() != 1 || args[0].type != ScriptValue::Int) return ScriptValue::nil();
        const auto n = args[0].asInt();
        if (n < 0 || n > 2147483647) return ScriptValue::nil();
        return ScriptValue::from(isPrime(n));
    });
}

// ---- 异步任务：排队，定时器分批做，进度回调 Lua 的 onTask ----
struct Task {
    int id;
    int total;
    int done = 0;
    int found = 0;
};
std::vector<Task> g_tasks;
int g_nextTask = 1;
unsigned g_taskTimer = 0;

void stopTaskTimer() {
    if (g_taskTimer) kui::Platform::clearTimer(g_taskTimer);
    g_taskTimer = 0;
}

void taskTick() {
    if (g_tasks.empty()) {
        stopTaskTimer();
        return;
    }
    Task task = g_tasks.front();
    const int end = std::min(task.done + kTaskBatch, task.total);
    for (int n = task.done; n < end; ++n)
        if (isPrime(n)) ++task.found;
    task.done = end;
    const bool finished = task.done == task.total;
    if (finished) g_tasks.erase(g_tasks.begin());
    else g_tasks.front() = task;
    if (g_tasks.empty()) stopTaskTimer();
    callLua("onTask", {ScriptValue::from(task.id), ScriptValue::from(finished ? "done" : "running"), ScriptValue::from(task.done),
                       ScriptValue::from(task.total), ScriptValue::from(task.found)});
}

void registerTaskFunctions() {
    registerHost("host_schedule", [](const std::vector<ScriptValue>& args) {
        if (args.size() != 1 || args[0].type != ScriptValue::Int) return ScriptValue::nil();
        const auto total = args[0].asInt();
        if (total < 2 || total > kTaskMax) return ScriptValue::nil();
        g_tasks.push_back({g_nextTask, static_cast<int>(total)});
        if (!g_taskTimer) g_taskTimer = kui::Platform::setInterval([] { taskTick(); }, kTaskIntervalMs);
        return ScriptValue::from(g_nextTask++);
    });
    registerHost("host_cancel", [](const std::vector<ScriptValue>& args) {
        if (args.size() != 1 || args[0].type != ScriptValue::Int) return ScriptValue::nil();
        const auto id = args[0].asInt();
        for (auto it = g_tasks.begin(); it != g_tasks.end(); ++it) {
            if (it->id != id) continue;
            const int done = it->done;
            g_tasks.erase(it);
            if (g_tasks.empty()) stopTaskTimer();
            return ScriptValue::from(done);
        }
        return ScriptValue::from(false);
    });
}

// ---- 宿主 → Lua ----
void runHostCalls() {
    std::string log;
    const auto line = [&log](const std::string& call, const kui::ScriptResult& result) {
        if (!log.empty()) log += '\n';
        log += call + (result.success ? " = " : " ") + shown(result);
    };
    line("luaGreet(\"KUI\")", callLua("luaGreet", {ScriptValue::from("KUI")}));
    line("luaFactorial(10)", callLua("luaFactorial", {ScriptValue::from(10)}));
    line("luaFibonacci(20)", callLua("luaFibonacci", {ScriptValue::from(20)}));
    line("luaUpper(\"hello world\")", callLua("luaUpper", {ScriptValue::from("hello world")}));
    line("noSuchFunction()", callLua("noSuchFunction"));
    setText("hostLog", log);
}

// ---- 事件与属性往返 ----
std::string answer(const std::string& op, const std::string& value) {
    if (op == "upper") {
        std::string out = value;
        for (auto& c : out)
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        return out;
    }
    if (op == "length") return std::to_string(codePoints(value).size());
    if (op == "words") {
        int words = 0;
        bool inWord = false;
        for (unsigned char c : value) {
            const bool space = c == ' ' || c == '\t' || c == '\n' || c == '\r';
            if (!space && !inWord) ++words;
            inWord = !space;
        }
        return std::to_string(words);
    }
    return "unknown op";
}

int g_replies = 0;

void onHostRequest() {
    auto* box = byId("eventBox");
    if (!box) return;
    const std::string result = answer(box->getAttribute("data-op"), box->getAttribute("data-value"));
    box->setAttribute("data-result", result);
    box->setAttribute("data-replies", std::to_string(++g_replies));
#ifdef KUI_CPP_WRAPPER
    box->dispatchEvent("host-reply", false, false);
#else
    kui::Event reply("host-reply", false, false);
    g_doc->eventDispatcher()->dispatchSyntheticEvent(box, reply);
#endif
}

// ---- 往返耗时 ----
std::string timing(const char* direction, const char* name, double ms, bool ok) {
    char text[160];
    std::snprintf(text, sizeof text, "%s: %d calls of %s in %.1f ms (%.2f \xC2\xB5s per call)%s", direction, kBenchCalls, name, ms,
                  ms * 1000.0 / kBenchCalls, ok ? "" : ", wrong results");
    return text;
}

void runBench() {
    bool ok = true;
    double start = kui::Platform::now();
    for (int i = 0; i < kBenchCalls; ++i) {
        const auto result = callLua("luaAdd", {ScriptValue::from(i), ScriptValue::from(1)});
        if (!result.success || result.value.asInt() != i + 1) ok = false;
    }
    setText("benchHost", timing("host \xE2\x86\x92 Lua", "luaAdd", kui::Platform::now() - start, ok));
    start = kui::Platform::now();
    const auto loop = callLua("luaHostLoop", {ScriptValue::from(kBenchCalls)});
    setText("benchLua", timing("Lua \xE2\x86\x92 host", "host_add", kui::Platform::now() - start,
                               loop.success && loop.value.asInt() == kBenchCalls));
}

void resetStats() {
    for (auto& item : g_hostCounters) item.calls = item.failed = 0;
    for (auto& item : g_luaCounters) item.calls = item.failed = 0;
    renderStats();
}

#endif // KUI_HAS_SCRIPTING

void on(kui::Document* doc, const char* id, const char* event, std::function<void()> fn) {
    if (auto* element = doc->getElementById(id)) element->addEventListener(event, [fn](kui::Event&) { fn(); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Lua Interop",
        .width  = 900,
        .height = 700,
    });
    // 脚本引擎由本示例自己建（宿主函数要登记在它上面），两个引擎不能同时绑一个窗口，所以测试开关不再替它建。
    kui::examples::TestHooks hooks(*window, 1, /*bindScript=*/false);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;

#ifdef KUI_HAS_SCRIPTING
    auto scriptEngine = kui::ScriptEngine::create();
    if (!scriptEngine) {
        std::fprintf(stderr, "[interop_example] ScriptEngine::create() failed; nothing to call.\n");
        return 3;
    }
    scriptEngine->setErrorHandler([](const kui::String& error, const kui::String& source, int line) {
        std::fprintf(stderr, "[Lua Error] %s:%d  %s\n", source.c_str(), line, error.c_str());
    });
    g_doc = doc;
    g_script = scriptEngine.get();
    scriptEngine->bindDocument(doc);
    // 宿主函数先登记，页面脚本里的按钮处理函数才调得到它们。
    registerHostFunctions();
    registerTaskFunctions();
    scriptEngine->executeScripts();
    window->setScriptEngine(scriptEngine.get());
    renderStats();

    on(doc, "hostRun", "click", [] { runHostCalls(); });
    on(doc, "eventBox", "host-request", [] { onHostRequest(); });
    on(doc, "benchRun", "click", [] { runBench(); });
    on(doc, "statsReset", "click", [] { resetStats(); });
#else
    std::fprintf(stderr, "[interop_example] KUI_HAS_SCRIPTING is off; this example needs the script engine.\n");
#endif
    hooks.start();

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    on(doc, "themeBtn", "click", [doc] {
        auto* root = doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        if (auto* button = doc->getElementById("themeBtn")) button->setTextContent(dark ? "Dark theme" : "Light theme");
    });

    const int code = kui::Platform::run();
#ifdef KUI_HAS_SCRIPTING
    stopTaskTimer();
#endif
    return code;
}
