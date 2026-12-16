// 编辑器的核心编辑能力：多光标（选下一个同名词、选全部、上下加光标）、查找 / 替换小部件（编辑器自己画在右上角）、折叠、小地图、行操作。工具栏按钮与右边速查表里的快捷键是同一批功能：
// 按钮调编辑器的 Lua 方法（selectNextOccurrence / openFindWidget / toggleLineComment / collapseAllFolds ...），快捷键由编辑器自己处理；底部状态栏读的是编辑器里真实的光标数、匹配数、折叠数。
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

constexpr const char* kEntryId = "native/extension/11_kui_editor_m1_demo";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Multi-Cursor and Find",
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
        std::fprintf(stderr, "[11_kui_editor_m1_demo] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[11_kui_editor_m1_demo] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
