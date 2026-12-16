// 编辑器的语言服务器（LSP）客户端：服务器用 textDocument/publishDiagnostics 把诊断推给编辑器，编辑器按严重程度在代码下画波浪线、在行号旁画标记，并提供查询接口（lspDiagnosticsJson / lspDiagnosticCountsJson）。
// 本页不需要任何外部语言服务器进程：页面自己的小检查器充当「服务器」，把发现的问题组成与真服务器同一格式的通知交给编辑器（lspInjectPublishDiagnosticsJson），右边的 Problems 列表读的是编辑器里存着的诊断，
// 点一行光标跳过去；改了文字（勾着 Re-check on edit）检查器重新发布，波浪线随之变化。要接真服务器（clangd 之类）在 Server process 里填可执行文件路径，Start 之后编辑器自己负责 didOpen / didChange 与悬停请求；路径不对就如实报错。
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

constexpr const char* kEntryId = "native/extension/12_kui_editor_lsp_demo";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Language Server",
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
        std::fprintf(stderr, "[12_kui_editor_lsp_demo] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[12_kui_editor_lsp_demo] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
