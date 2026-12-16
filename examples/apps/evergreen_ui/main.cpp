// Evergreen UI Showcase：用 HTML + CSS + Lua 在 KUI 上复刻 Evergreen 设计系统的组件画廊。
// 页面是同目录的 page.html（各语言共用），样式是页面旁素材 framework/css/ 里的设计令牌与组件样式（eg- 前缀，随页面部署），
// 组件行为全在页面底部的 Lua 里：开关、标签页、对话框、标签输入、分段控件、侧边抽屉、120 行数据的真分页、悬停 / 聚焦显示的四向提示等。
// Evergreen 只有亮色：页面固定 data-theme="light"，外壳不跟明暗主题切换（本类示例里的例外，README 写明）。
// 宿主只做一件事：给窗口建脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/evergreen_ui";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Evergreen UI Showcase",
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
        std::fprintf(stderr, "[evergreen_ui] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[evergreen_ui] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
