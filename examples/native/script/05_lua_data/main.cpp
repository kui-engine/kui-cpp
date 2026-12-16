// 页面里 Lua 的数据视图：一张 Lua 表（名字、数值、颜色）渲染成页面上的行（名字 + 进度条 + 百分比，左边框用记录自己的颜色），render() 每次按当前排序重画。
// 「Refresh values」用固定种子 2024 的线性同余发生器给每条记录换一个 40～99 的数（每次结果都一样），「Add record」最多加到 8 条，
// Added / Value / Name 三种排序，「Live (every 1 s)」用 setInterval 每秒刷新一次、勾掉就 clearInterval；合计行读数：记录数、平均值、更新次数。
// 页面底部的 <script type="text/lua"> 做全部事情。宿主只做一件事：给窗口建一个脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/script/05_lua_data";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Lua Data",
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
        std::fprintf(stderr, "[05_lua_data] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[05_lua_data] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
