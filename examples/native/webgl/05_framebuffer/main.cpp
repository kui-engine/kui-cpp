// <canvas> 的 WebGL 离屏帧缓冲（渲染到纹理）：第 1 遍绑上附着了一张 N x N RGBA 纹理的帧缓冲，视口设成 N x N，画一个随时间变化的彩色场；
// 第 2 遍绑回画布自己的帧缓冲，把这张纹理采样到一个剪切（shear）过的四边形上（可选暗角）；左上角的小窗是同一张纹理 1:1 画出来的。
// 目标尺寸（4 / 16 / 64 / 256）、过滤（NEAREST / LINEAR）、剪切量、暗角与小窗都可以调；页面上的 FBO 状态读 checkFramebufferStatus 的真实结果。
// 时间 = 帧号 / 60 秒（与墙钟无关）：播放时每个 requestAnimationFrame 回调加一帧，Step 一次加 10 帧，Reset 回到第 0 帧；暂停就是不再请求下一帧（窗口真的空闲）。
// 页面底部的 Lua 脚本做全部事情。宿主只做一件事：给窗口建一个脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css。macOS 上没有 WebGL（getContext 返回 nil），页面降级显示「WebGL not available」。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/webgl/05_framebuffer";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — WebGL Framebuffer",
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
        std::fprintf(stderr, "[05_framebuffer] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[05_framebuffer] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
