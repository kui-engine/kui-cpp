// 编辑器里和「项目」有关的几样东西：Git 行标（新增 / 修改 / 删除，画在行号旁）、行尾 blame（谁在什么时候改的）、粘性滚动（滚走了的外层类 / 函数钉在顶上）、括号配对着色与缩进参考线、面包屑（光标所在的作用域路径）、
// 代码片段（带占位符的模板，Tab 在占位符之间跳）。编辑器只负责画：Git 差异与 blame 记录由宿主提供（本页是手写的样例数据，真实应用里来自 git），其余（粘性滚动、括号着色、面包屑、片段）是编辑器自己算的；
// 状态栏与按钮的高亮读的都是编辑器里的真实状态。页面底部的 <script type="text/lua"> 做全部事情。宿主只做三件事：把 kui_ext_editor 所在目录装成扩展目录（必须在加载页面之前，页面里的 <kui-editor> 才会变成编辑器）、
// 给窗口建一个脚本引擎并绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的，扩展由 Spec 的扩展标志位从可执行文件所在目录装入）。页面是同目录的 page.html（各语言共用）。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/13_kui_editor_m3_demo";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Git, Blame and Snippets",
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
        std::fprintf(stderr, "[13_kui_editor_m3_demo] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[13_kui_editor_m3_demo] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
