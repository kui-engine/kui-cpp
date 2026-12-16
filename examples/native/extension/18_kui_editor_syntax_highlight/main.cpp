// 编辑器的语法高亮来自 tree-sitter：每种语言一套语法，解析出来的每一段文字归到一种类别（关键字 kw、函数 fn、类型 type、字符串 str、数字 num、注释 cmt……），再按主题上色。右边 Caret line 是编辑器对光标所在行
// 的真实分类（getLineTokens），点编辑器里别的行它就跟着变；括号配色（rainbow brackets，setBracketColorsEnabled）按嵌套深度给括号上色，但注释和字符串里的括号不是代码、保持注释 / 字符串的颜色——
// Brackets 列出这一行每个括号编辑器算出的深度（getBracketDepthAt），「not code」就是被跳过的。选 Plain text 看没有高亮是什么样子。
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

constexpr const char* kEntryId = "native/extension/18_kui_editor_syntax_highlight";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Syntax Highlighting",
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
        std::fprintf(stderr, "[18_kui_editor_syntax_highlight] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[18_kui_editor_syntax_highlight] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
