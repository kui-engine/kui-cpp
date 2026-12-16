// CSS 字体子系统：@font-face 的 src: local(...)（复用系统已装的字体）与 CSS Font Loading API 的实用子集（document.fonts.check / load / ready，以及 document 上的 loadingdone 事件）。
// 页面（page.html）底部的 Lua 脚本做全部事情：最前面先挂好 loadingdone 监听（字体第一次注册发生在页面加载之后的第一帧里，监听要先于它），再读 document.fonts 的各项结果；
// 「Add LiveFace」运行中往文档里加一个 <style>（新的 @font-face），「Remove LiveFace」拿掉它，字体集变了引擎重新注册字体，loadingdone 再派发一次，读数与例句宽度跟着变。
// 宿主只做一件事：给窗口建一个脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/24_web_fonts";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Web Fonts",
        .width  = 800,
        .height = 600,
    });
    // 脚本引擎由本示例自己建（页面里有 Lua 脚本），两个引擎不能同时绑一个窗口，所以测试开关不再替它建。
    kui::examples::TestHooks hooks(*window, 1, /*bindScript=*/false);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;

#ifdef KUI_HAS_SCRIPTING
    auto scriptEngine = kui::ScriptEngine::create();
    if (scriptEngine) {
        scriptEngine->setErrorHandler([](const kui::String& error, const kui::String& source, int line) {
            std::fprintf(stderr, "[Lua Error] %s:%d  %s\n", source.c_str(), line, error.c_str());
        });
        scriptEngine->bindDocument(doc);
        scriptEngine->executeScripts();
        window->setScriptEngine(scriptEngine.get());
    } else {
        std::fprintf(stderr, "[web-fonts] ScriptEngine::create() failed; the document.fonts panel will not run.\n");
    }
#else
    std::fprintf(stderr, "[web-fonts] KUI_HAS_SCRIPTING is off; the document.fonts panel will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
