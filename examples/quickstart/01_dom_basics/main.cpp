// KUI Quick Start — DOM Basics：不开窗口，把页面（程序旁 assets/quickstart/01_dom_basics/page.html）加载进一个文档，
// 查元素、读写文本 / 属性 / 内联样式、监听与派发事件，逐行打印看到的结果，跑完退出（成功 0，失败 1，找不到页面 2）。
//
// 单文件、只用公开 API（<kui/kui.h>）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份。两边有两处不同，都用 KUI_CPP_WRAPPER 分开：
// 读回行内样式（Wrapper 直接给字符串，原生给 CSSValue）；派发一个合成事件：
// Wrapper 的 Element::dispatchEvent（C ABI kui_element_dispatch_event），原生 C++ 走文档的 EventDispatcher::dispatchSyntheticEvent
// （同一条路径）。Wrapper 出错时抛异常，原生 C++ 不抛，所以整段放在 try 里。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/01_dom_basics/，打印的每一行与这里一字不差（同一份用例核对五种语言的输出）。
#include <kui/kui.h>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>

namespace {

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

bool fireClick(kui::Element& element) {
#ifdef KUI_CPP_WRAPPER
    return element.dispatchEvent("click", true, true);
#else
    kui::Event event("click", true, true);
    return element.ownerDocument()->eventDispatcher()->dispatchSyntheticEvent(&element, event);
#endif
}

// 读回一个行内样式的值（序列化后的文本）：Wrapper 的 getPropertyValue 直接给字符串，原生 C++ 给 CSSValue，serialize() 成文本。
std::string inlineStyle(kui::Element& element, const char* property) {
#ifdef KUI_CPP_WRAPPER
    return element.style()->getPropertyValue(property);
#else
    return std::string(element.style()->getPropertyValue(property).serialize());
#endif
}

int run(const std::filesystem::path& page) {
    auto doc = kui::Document::create();
    doc->loadFile(utf8(page));
    std::printf("page loaded: assets/quickstart/01_dom_basics/page.html\n");

    // 查元素：按 id 取到的是文档里的元素（文档持有它，这里只借用）
    kui::Element* title = doc->getElementById("title");
    kui::Element* message = doc->getElementById("message");
    if (!title || !message) {
        std::fprintf(stderr, "FAILED: page.html has no #title / #message\n");
        return 1;
    }
    std::printf("#title text: %s\n", title->textContent().c_str());

    // 属性：有的读出值；没有的用 hasAttribute 判断（读一个不存在的属性得到空串，分不出「没有」与「空」）
    std::printf("#title class: %s\n", title->getAttribute("class").c_str());
    std::printf("#title has data-missing: %s\n", title->hasAttribute("data-missing") ? "yes" : "no");

    // 改文本、改属性，再读回来
    title->setTextContent("Hello from KUI");
    title->setAttribute("data-step", "changed");
    message->setTextContent("Changed by the program");
    std::printf("#title text now: %s\n", title->textContent().c_str());
    std::printf("#title data-step: %s\n", title->getAttribute("data-step").c_str());
    std::printf("#message text now: %s\n", message->textContent().c_str());

    // 内联样式：写一个属性再读回来（读的是内联声明本身，不是计算样式；长度带单位原样读回，颜色会被规整成别的写法，所以这里用长度）
    message->style()->setProperty("padding-left", "12px");
    std::printf("#message inline padding-left: %s\n", inlineStyle(*message, "padding-left").c_str());

    // 事件：登记监听器、派发两次 click、移除后再派发一次（移除要同时给事件名与登记时拿到的 id）
    int clicks = 0;
    const auto id = title->addEventListener("click", [&clicks](kui::Event& event) {
        ++clicks;
        std::printf("listener: %s #%d\n", event.type().c_str(), clicks);
    });
    fireClick(*title);
    fireClick(*title);
    std::printf("click listener calls: %d\n", clicks);
    title->removeEventListener("click", id);
    fireClick(*title);
    std::printf("after removal: %d\n", clicks);

    std::printf("PASS\n");
    return clicks == 2 ? 0 : 1;
}

// 页面随程序分发：可执行文件旁 assets/quickstart/01_dom_basics/page.html（共享样式在 assets/_shared/）。程序目录取自 argv[0]；
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/01_dom_basics/page.html";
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
        std::fprintf(stderr, "page not found: assets/quickstart/01_dom_basics/page.html\n");
        return 2;
    }
    try {
        return run(page);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAILED: %s\n", error.what());
        return 1;
    }
}
