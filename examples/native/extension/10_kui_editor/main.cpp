// 编辑器扩展总览：<kui-editor> 是 kui_ext_editor 提供的自定义元素，页面里写一个标签就有一个完整的代码编辑器。语言（七种 tree-sitter 语法）、主题（Mocha / Latte / 高对比）、字号都是
// 它的 Lua 方法（setLanguage / setTheme / setFontSize），右边的语法树是它真的解析出来的（getAstSummary），状态栏读行数、版本、光标、选区。页面底部的 <script type="text/lua"> 做全部事情。
// 宿主只做三件事：把 kui_ext_editor 所在目录装成扩展目录（必须在加载页面之前，页面里的 <kui-editor> 才会变成编辑器）、给窗口建一个脚本引擎并绑定文档、执行页面里的脚本
// （C / Go / Rust 的运行器对每个示例都是这样做的，扩展由 Spec 的扩展标志位从可执行文件所在目录装入）。页面是同目录的 page.html（各语言共用）。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/10_kui_editor";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — KUI Editor",
        .width  = 1100,
        .height = 720,
    });
    // 脚本引擎由本示例自己建（页面里有 Lua 脚本），两个引擎不能同时绑一个窗口，所以测试开关不再替它建。
    kui::examples::TestHooks hooks(*window, 1, /*bindScript=*/false);

    auto* doc = window->document();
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
        std::fprintf(stderr, "[10_kui_editor] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[10_kui_editor] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
