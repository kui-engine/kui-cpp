// 宿主驱动的自动补全，不需要语言服务器：宿主在编辑器每次 input 事件之后取光标前的那个词、从自己的词表里挑候选、把第一个候选「还没写出来的部分」作为幽灵文字（ghost text，setGhostText）交给编辑器淡淡地画在光标后面。
// Tab 接受整个幽灵文字、Esc 放弃（这两个键编辑器自己处理，随后发出 ghostaccept / ghostdismiss 事件），Accept word 一次只接受幽灵文字里的下一个词（acceptGhostWord）；
// 右边 Candidates 是同一份词表的匹配结果（宿主自己的列表，编辑器没有候选弹层），点一个候选就把幽灵文字换成它；Events 记录编辑器发出的 input / ghostaccept / ghostdismiss 三种事件。
// 页面底部的 <script type="text/lua"> 做全部事情。宿主只做三件事：把 kui_ext_editor 所在目录装成扩展目录（必须在加载页面之前，页面里的 <kui-editor> 才会变成编辑器）、给窗口建一个脚本引擎并绑定文档、
// 执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的，扩展由 Spec 的扩展标志位从可执行文件所在目录装入）。页面是同目录的 page.html（各语言共用）。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/16_kui_editor_autocomplete";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Autocomplete",
        .width  = 1100,
        .height = 720,
    });
    // 脚本引擎由本示例自己建（页面里有 Lua 脚本），两个引擎不能同时绑一个窗口，所以测试开关不再替它建。
    kui::examples::TestHooks hooks(*window, 1, /*bindScript=*/false);

    auto* doc = window->document();
    // 扩展目录必须先于页面装好，页面里的 <kui-editor> 才会变成编辑器。
    doc->initExtensions(kui_examples_internal::findExtensionsDir("kui_ext_editor"));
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
        std::fprintf(stderr, "[16_kui_editor_autocomplete] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[16_kui_editor_autocomplete] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
