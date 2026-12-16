// <canvas> 的 WebGL 着色器 uniform：一张 40 x 40 格的网格（顶点只有 (x, 0, z)），高度与颜色完全在顶点着色器里按 uniform 算——
//   s = 0.3 sin(3 F x + 2 t) + 0.25 sin(2.5 F z + 1.5 t) + 0.15 sin(2 F (x + z) + t)，y = A s，颜色 = mix(uLow, uHigh, (s + 0.7) / 1.4)
// t = uTime、A = uAmplitude、F = uFrequency 是 float uniform（uniform1f），uLow / uHigh 是 vec3 uniform（uniform3f），uMVP 是 4 x 4 矩阵 uniform（uniformMatrix4fv，
// 视图的俯仰角与透视 / 正交在 Lua 里算好再传）；还可以切实心（TRIANGLES）与线框（LINES）两套索引。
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

constexpr const char* kEntryId = "native/webgl/06_shader_uniform";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — WebGL Shader Uniforms",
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
        std::fprintf(stderr, "[06_shader_uniform] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[06_shader_uniform] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
