// <canvas> 的 WebGL 纹理：一张 8 x 8 的 RGBA 图（一张 Lua 表，每个像素 4 个数）经 texImage2DPixels 上传，片段着色器用 sampler2D 采样，画在每帧旋转的四边形上。
// 图案（棋盘 / 渐变 / 条纹，换一种就是重新上传）、过滤（NEAREST / LINEAR）、环绕（CLAMP_TO_EDGE / REPEAT / MIRRORED_REPEAT）与 Tiling（UV 乘 1 / 2 / 3）都可以调，改了立刻重画一帧。
// 旋转角只由页面状态决定（度数，与墙钟无关），所以暂停后可以单步、拨到任意角度并定格取值；暂停就是不再请求下一帧（窗口真的空闲）。
// 页面底部的 Lua 脚本做全部事情。宿主只做一件事：给窗口建一个脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css。macOS 上没有 WebGL（getContext 返回 nil），页面降级显示「WebGL not available」。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/webgl/02_textured_quad";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — WebGL Textured Quad",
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
        std::fprintf(stderr, "[02_textured_quad] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[02_textured_quad] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
