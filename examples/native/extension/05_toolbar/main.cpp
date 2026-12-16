// 扩展工具栏：扩展方法是带类型的——参数与结果是整数 / 浮点 / 字符串 / 布尔 / nil，宿主按插件登记的参数个数先检查，方法不存在是另一个状态。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   工具栏  每个按钮调 #target（一个 <kui-hello>）的一个方法，参数取自三个输入框与一个勾选框（读实时值，不是 value 属性）：
//             greet(text)  add(A, B)  describe(text)  describe(A)  upper(text)  reverse(text)  repeat(text, B)  wordCount(text)  toggle(flag)
//             add(A)（故意少一个参数）  noSuchMethod()（故意调不存在的方法）
//           A / B 的类型：只有 [-]数字（整数）传整数；能整个解析成浮点数的传浮点；其余传 nil。text 传字符串，flag 传布尔。
//   结果区  Call = 调用的写法（字符串带双引号：add(20, 22)、upper("kui")）；Arguments = 每个参数「类型 值」（int 20、float 0.500、string "kui"、bool false，nil 只写 nil），没有参数写「(none)」；
//           Status = 成功写 Success（class ok），失败写「Failed: <引擎给的错误文字>」（class bad）：参数个数不对是「invalid argument count for kui-hello.add」，
//           方法不存在是「extension method not found: kui-hello.noSuchMethod」（宿主按插件登记的 minArgs / maxArgs 在进扩展之前就拒绝）；
//           Results = 每个结果「类型 值」用逗号隔开（浮点 %.3f），失败或没有结果写「(none)」。
//   历史    #history 一行一次调用：成功「<调用> -> <结果>」（多个结果用逗号隔开，没有结果写 (none)），失败「<调用> -> failed」，最多 6 行、最新在最后。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/05_toolbar";
constexpr size_t kMaxHistory = 6;

struct State {
    kui::Document* doc = nullptr;
    kui::ExtensionManager* manager = nullptr;
    std::deque<std::string> history;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

std::string trim(const std::string& text) {
    const auto begin = text.find_first_not_of(" \t");
    if (begin == std::string::npos) return "";
    return text.substr(begin, text.find_last_not_of(" \t") - begin + 1);
}

// 一个带类型的值，连同它的显示写法（调用里的、参数列表里的、结果里的）。
struct Typed {
    kui::ExtensionValue value;
    std::string typeName;   // int / float / string / bool / nil
    std::string shown;      // 值的文字：20、0.500、"kui"、false、nil
};

// 「类型 值」的写法；nil 只写 nil。
std::string labelOf(const Typed& typed) { return typed.typeName == "nil" ? std::string("nil") : typed.typeName + " " + typed.shown; }

Typed typedString(const std::string& text) { return {kui::ExtensionValue::string(text), "string", "\"" + text + "\""}; }
Typed typedBool(bool flag) { return {kui::ExtensionValue::boolean(flag), "bool", flag ? "true" : "false"}; }

std::string floatText(double value) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%.3f", value);
    return buffer;
}

// 输入框里的数字：整数 → int，能整个解析成浮点 → float，其余 → nil。
Typed typedNumber(const std::string& raw) {
    const std::string text = trim(raw);
    if (!text.empty()) {
        char* end = nullptr;
        const long long integer = std::strtoll(text.c_str(), &end, 10);
        if (end && *end == '\0') return {kui::ExtensionValue::integer(integer), "int", std::to_string(integer)};
        end = nullptr;
        const double number = std::strtod(text.c_str(), &end);
        if (end && *end == '\0') return {kui::ExtensionValue::number(number), "float", floatText(number)};
    }
    return {kui::ExtensionValue::nullValue(), "nil", "nil"};
}

// 结果值的类型枚举：原生是 C 协议的 KUI_VAL_*，Wrapper 是 ExtensionValueType::Integer / Number / String / Boolean。
#ifdef KUI_CPP_WRAPPER
#define KT_INT kui::ExtensionValueType::Integer
#define KT_FLOAT kui::ExtensionValueType::Number
#define KT_STRING kui::ExtensionValueType::String
#define KT_BOOL kui::ExtensionValueType::Boolean
#else
#define KT_INT KUI_VAL_INT
#define KT_FLOAT KUI_VAL_FLOAT
#define KT_STRING KUI_VAL_STRING
#define KT_BOOL KUI_VAL_BOOL
#endif

Typed typedResult(const kui::ExtensionValue& value) {
    if (value.type == KT_INT) return {value, "int", std::to_string(static_cast<long long>(value.intValue))};
    if (value.type == KT_FLOAT) return {value, "float", floatText(value.floatValue)};
    if (value.type == KT_STRING) return {value, "string", "\"" + value.stringValue + "\""};
    if (value.type == KT_BOOL) return {value, "bool", value.boolValue ? "true" : "false"};
    return {value, "nil", "nil"};
}

std::string joined(const std::vector<std::string>& parts, const char* separator) {
    std::string out;
    for (const auto& part : parts) out += (out.empty() ? "" : separator) + part;
    return out;
}

void addHistory(const std::string& line) {
    g.history.push_back(line);
    while (g.history.size() > kMaxHistory) g.history.pop_front();
    std::string text;
    for (const auto& entry : g.history) text += (text.empty() ? "" : "\n") + entry;
    setText("history", text);
}

// 调一次方法并把这一次调用原样列在结果区。
void call(const std::string& method, const std::vector<Typed>& args) {
    std::vector<kui::ExtensionValue> values;
    std::vector<std::string> shownArgs, shownTypes;
    for (const auto& arg : args) {
        values.push_back(arg.value);
        shownArgs.push_back(arg.shown);
        shownTypes.push_back(labelOf(arg));
    }
    const std::string callText = method + "(" + joined(shownArgs, ", ") + ")";
    const auto result = g.manager->invoke(byId("target"), method, values);
    setText("rCall", callText);
    setText("rArgs", args.empty() ? std::string("(none)") : joined(shownTypes, ", "));
    auto* status = byId("rStatus");
    if (result) {
        std::vector<std::string> typedResults, shownResults;
        for (const auto& value : result.values) {
            const Typed typed = typedResult(value);
            typedResults.push_back(labelOf(typed));
            shownResults.push_back(typed.shown);
        }
        status->setClassName("ok");
        setText("rStatus", "Success");
        setText("rResults", result.values.empty() ? std::string("(none)") : joined(typedResults, ", "));
        addHistory(callText + " -> " + (result.values.empty() ? std::string("(none)") : joined(shownResults, ", ")));
    } else {
        status->setClassName("bad");
        setText("rStatus", "Failed: " + result.error);
        setText("rResults", "(none)");
        addHistory(callText + " -> failed");
    }
}

std::string text() { return kui::examples::controlValue(byId("text")); }
Typed numberA() { return typedNumber(kui::examples::controlValue(byId("a"))); }
Typed numberB() { return typedNumber(kui::examples::controlValue(byId("b"))); }

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Extension Toolbar",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    doc->initExtensions(kui_examples_internal::findExtensionsDir("kui_ext_hello"));
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.manager = doc->extensionManager();

    byId("bGreet")->addEventListener("click", [](kui::Event&) { call("greet", {typedString(text())}); });
    byId("bAdd")->addEventListener("click", [](kui::Event&) { call("add", {numberA(), numberB()}); });
    byId("bDescribeText")->addEventListener("click", [](kui::Event&) { call("describe", {typedString(text())}); });
    byId("bDescribeA")->addEventListener("click", [](kui::Event&) { call("describe", {numberA()}); });
    byId("bUpper")->addEventListener("click", [](kui::Event&) { call("upper", {typedString(text())}); });
    byId("bReverse")->addEventListener("click", [](kui::Event&) { call("reverse", {typedString(text())}); });
    byId("bRepeat")->addEventListener("click", [](kui::Event&) { call("repeat", {typedString(text()), numberB()}); });
    byId("bWords")->addEventListener("click", [](kui::Event&) { call("wordCount", {typedString(text())}); });
    byId("bToggle")->addEventListener("click", [](kui::Event&) { call("toggle", {typedBool(kui::examples::controlChecked(byId("flag")))}); });
    byId("bBadArgs")->addEventListener("click", [](kui::Event&) { call("add", {numberA()}); });      // add 要 2 个参数：宿主按登记的个数拒绝
    byId("bMissing")->addEventListener("click", [](kui::Event&) { call("noSuchMethod", {}); });      // 没有这个方法

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
