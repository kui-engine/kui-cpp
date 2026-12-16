// 页面里 Lua 的事件：Pointer 板上的 mousemove / mousedown / mouseup / dblclick / wheel 读出 offsetX / offsetY、button、deltaY；
// 「Click me」按钮的 click 监听器计数（addEventListener 返回监听器 id，「Detach listener」用 removeEventListener 凭 id 摘掉它，再装回去）；输入框的 keydown 读 e.key；
// Bubbling：outer / middle / inner 三层嵌套，outer 上有 capture 监听器，勾上「Stop at middle」时 middle 的监听器调 stopPropagation，顺序读数跟着变；最近五条事件进 Log。
// 页面底部的 <script type="text/lua"> 做全部事情。宿主只做一件事：给窗口建一个脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/script/03_lua_events";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Lua Events",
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
        std::fprintf(stderr, "[03_lua_events] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[03_lua_events] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
