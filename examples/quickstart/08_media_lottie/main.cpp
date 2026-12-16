// KUI Quick Start — Media & Lottie：开一扇窗口加载页面（程序旁 assets/quickstart/08_media_lottie/page.html），给页面里的 <audio> 打开控件、
// 设音量并读回状态，给 <lottie-player> 设动画源（页面旁的 pulse.json）并播放，读回的状态写进页面，然后进事件循环，关窗口就退出。
// 命令行给一个秒数（例如 1）就在这么多秒后自己退出，无人值守也能跑。
//   没有声卡也能跑：这里只读状态、不出声（能否解码取决于程序旁有没有部署 kui_media_* 后端，结果写在「Media backend」一行）；
//   「Pause」/「Play」：暂停 / 继续动画；
//   主题按钮：只切根元素的 data-theme，颜色全部来自共享样式里的 --kx-* 主题色。
// Lottie 由渲染后端解码：窗口的文档才有渲染后端，单独 Document::create() 的文档里 Lottie 载入不了，所以这个示例开窗。
// 标准输出：window opened: 800x600、audio volume: 0.50、audio readyState: 0、media backend available: yes|no、
// lottie loaded: yes, 200 x 200, playing: yes、（给了秒数时）auto quit after N s、退出前 event loop returned <退出码>。
// 音量读回不是 0.50 或动画没载入 / 没在播放时退出码 1，找不到页面 2。
//
// 单文件、只用公开 API（<kui/kui.h> 与媒体元素、Lottie 元素的公开头）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份。两边有一处不同，用
// KUI_CPP_WRAPPER 分开：原生 C++ 的媒体与 Lottie 成员在各自的元素类（HTMLMediaElement / HTMLLottieElement）上，Wrapper 都放在 Element 上。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/08_media_lottie/，行为与输出一字不差（同一份用例核对五种语言）。
#include <kui/kui.h>
#include <kui/dom/html_lottie_element.h>
#include <kui/media/html_media_element.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

#ifdef KUI_CPP_WRAPPER
using Media = kui::Element;
using Lottie = kui::Element;
Media* asMedia(kui::Element* element) { return element; }
Lottie* asLottie(kui::Element* element) { return element; }
#else
using Media = kui::HTMLMediaElement;
using Lottie = kui::HTMLLottieElement;
Media* asMedia(kui::Element* element) { return dynamic_cast<Media*>(element); }
Lottie* asLottie(kui::Element* element) { return dynamic_cast<Lottie*>(element); }
#endif

kui::Document* g_doc = nullptr;
Lottie* g_lottie = nullptr;

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

const char* yesNo(bool value) { return value ? "yes" : "no"; }

// 页面随程序分发：可执行文件旁 assets/quickstart/08_media_lottie/page.html（动画 pulse.json 在页面旁，共享样式在 assets/_shared/）。
// 程序目录取自 argv[0]；argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/08_media_lottie/page.html";
    for (const auto& base : {std::filesystem::absolute(argv0).parent_path(), std::filesystem::current_path()}) {
        if (std::filesystem::is_regular_file(base / relative)) return base / relative;
    }
    return {};
}

} // namespace

int main(int argc, char** argv) {
    const int seconds = argc > 1 ? std::atoi(argv[1]) : 0;
    const std::filesystem::path page = findPage(argv[0]);
    if (page.empty()) {
        std::fprintf(stderr, "page not found: assets/quickstart/08_media_lottie/page.html\n");
        return 2;
    }

    kui::Platform::init();
    auto window = kui::Window::create({
        .title  = "KUI Quick Start — Media & Lottie",
        .width  = 800,
        .height = 600,
    });
    // 测试开关：设了 KUI_EXAMPLE_DEVTOOLS_PORT=<端口>（scripts/verify_example_ports.py 会设）就在这个端口起 DevTools，
    // 自动化用例才能点按钮、读回 DOM；平时没设，什么也不做。
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)   // getenv：只读一个环境变量
#endif
    const char* port = std::getenv("KUI_EXAMPLE_DEVTOOLS_PORT");
#ifdef _MSC_VER
#pragma warning(pop)
#endif
    if (port && *port) window->startDevTools(static_cast<kui::u16>(std::atoi(port)));

    g_doc = window->document();
    g_doc->loadFile(utf8(page));
    std::printf("window opened: 800x600\n");

    // <audio>：打开控件、音量设成一半再读回（读回是 0～1 的小数，按两位打印）；没有设 src，readyState 是 0（HAVE_NOTHING）
    Media* audio = asMedia(g_doc->getElementById("audio"));
    audio->setControls(true);
    audio->setVolume(0.5f);
    char volume[16];
    std::snprintf(volume, sizeof volume, "%.2f", static_cast<double>(audio->volume()));
    const int readyState = static_cast<int>(audio->readyState());
    const bool backend = audio->isMediaAvailable();
    setText("volume", volume);
    setText("ready", std::to_string(readyState));
    setText("backend", backend ? "available" : "not available");
    std::printf("audio volume: %s\n", volume);
    std::printf("audio readyState: %d\n", readyState);
    std::printf("media backend available: %s\n", yesNo(backend));

    // <lottie-player>：动画源用相对路径，按页面所在目录解析（pulse.json 就在 page.html 旁边），设完即载入；再开始播放
    g_lottie = asLottie(g_doc->getElementById("lottie"));
    g_lottie->setSrc("pulse.json");
    g_lottie->play();
    const std::string size = std::to_string(g_lottie->naturalWidth()) + " x " + std::to_string(g_lottie->naturalHeight());
    setText("loaded", yesNo(g_lottie->complete()));
    setText("size", size);
    setText("playing", yesNo(g_lottie->isPlaying()));
    std::printf("lottie loaded: %s, %s, playing: %s\n", yesNo(g_lottie->complete()), size.c_str(), yesNo(g_lottie->isPlaying()));

    int code = 1;
    if (std::string(volume) != "0.50" || !g_lottie->complete() || !g_lottie->isPlaying()) {
        std::fprintf(stderr, "FAILED: the volume did not read back as 0.50, or the animation did not load and play\n");
    } else {
        // 「Pause」/「Play」：暂停与继续动画，按钮文字与 Playing 一行跟着变
        g_doc->getElementById("pauseBtn")->addEventListener("click", [](kui::Event&) {
            if (g_lottie->isPlaying()) g_lottie->pause();
            else g_lottie->play();
            setText("playing", yesNo(g_lottie->isPlaying()));
            setText("pauseBtn", g_lottie->isPlaying() ? "Pause" : "Play");
        });
        // 明暗两套主题只差根元素上的 data-theme
        g_doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
            auto* root = g_doc->documentElement();
            const bool dark = root->getAttribute("data-theme") != "light";
            root->setAttribute("data-theme", dark ? "light" : "dark");
            setText("themeBtn", dark ? "Dark theme" : "Light theme");
        });
        if (seconds > 0) {
            std::printf("auto quit after %d s\n", seconds);
            kui::Platform::setTimeout([] { kui::Platform::quit(0); }, static_cast<kui::u32>(seconds) * 1000);
        }
        std::fflush(stdout);
        code = kui::Platform::run();   // 阻塞到 quit 或窗口关闭
        std::printf("event loop returned %d\n", code);
    }
    window.reset();              // 先销毁窗口，再关平台
    kui::Platform::shutdown();
    return code;
}
