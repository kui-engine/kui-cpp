// KUI Quick Start — Custom Element：不开窗口，宿主先注册自定义元素 <x-counter>（观察 value 属性），再把页面（程序旁
// assets/quickstart/05_custom_element/page.html）加载进文档：解析到 <x-counter> 时元素接入文档（connected 回调）；宿主改一次 value，
// 收到一次 attributeChanged；回调记下的事写进页面的日志并逐行打印，跑完退出（成功 0，失败 1，找不到页面 2）。
//
// 单文件、只用公开 API（<kui/kui.h> 与自定义元素的公开头）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份，两边写法相同。
// 原生 C++ 的定义必须带 factory（没有时 CustomElementRegistry::define 返回 false）；Wrapper 不用它（C ABI 自己装一个），写上也无妨。
// Wrapper 出错时抛异常，原生 C++ 不抛，所以整段放在 try 里。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/05_custom_element/，打印的每一行与这里一字不差（同一份用例核对五种语言的输出）。
#include <kui/kui.h>
#include <kui/component/custom_element.h>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>

namespace {

int g_connected = 0;
int g_changed = 0;
std::string g_log;   // 回调里只记下发生了什么；改 DOM 留给宿主在回调之外做

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

int run(const std::filesystem::path& page) {
    auto doc = kui::Document::create();

    // 注册要在页面加载之前：解析到 <x-counter> 时元素就按这份定义创建并接入文档。
    kui::CustomElementDefinition definition;
    definition.factory = [](kui::Document* owner) { return kui::Element::create(owner, "x-counter"); };
    definition.observedAttributes = {"value"};   // 只有这些属性的变化触发 attributeChanged
    definition.connectedCallback = [](kui::Element*) {
        ++g_connected;
        g_log += "connected\n";
    };
    definition.attributeChangedCallback = [](kui::Element*, const std::string& name, const std::string&,
                                             const std::string& newValue) {
        ++g_changed;
        g_log += "attributeChanged " + name + " = " + newValue + "\n";
    };
    if (!doc->customElements()->define("x-counter", definition)) {
        std::fprintf(stderr, "FAILED: define(x-counter)\n");
        return 1;
    }
    doc->loadFile(utf8(page));
    std::printf("page loaded: assets/quickstart/05_custom_element/page.html\n");

    kui::Element* counter = doc->getElementById("counter");
    kui::Element* log = doc->getElementById("log");
    if (!counter || !log) {
        std::fprintf(stderr, "FAILED: page.html has no #counter / #log\n");
        return 1;
    }
    counter->setAttribute("value", "42");
    counter->setAttribute("title", "not observed");   // 不在 observedAttributes 里：没有回调
    counter->setTextContent("value = " + counter->getAttribute("value"));
    log->setTextContent(g_log);

    std::printf("%s", g_log.c_str());
    std::printf("connected=%d attribute_changed=%d\n", g_connected, g_changed);
    if (g_connected != 1 || g_changed != 1) return 1;
    std::printf("PASS\n");
    return 0;
}

// 页面随程序分发：可执行文件旁 assets/quickstart/05_custom_element/page.html（共享样式在 assets/_shared/）。
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/05_custom_element/page.html";
    for (const auto& base : {std::filesystem::absolute(argv0).parent_path(), std::filesystem::current_path()}) {
        if (std::filesystem::is_regular_file(base / relative)) return base / relative;
    }
    return {};
}

} // namespace

int main(int argc, char** argv) {
    (void)argc;
    const std::filesystem::path page = findPage(argv[0]);
    if (page.empty()) {
        std::fprintf(stderr, "page not found: assets/quickstart/05_custom_element/page.html\n");
        return 2;
    }
    try {
        return run(page);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAILED: %s\n", error.what());
        return 1;
    }
}
