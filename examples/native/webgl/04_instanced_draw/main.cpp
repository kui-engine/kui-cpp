// <canvas> 的 WebGL 实例化绘制：一个三角形的顶点缓冲 + 每个实例一份的「偏移」「颜色」缓冲（vertexAttribDivisor(attr, 1)：这两个属性每个实例才前进一次），
// drawArraysInstanced 一次提交整个网格；「One call per instance」改成每个实例一次 drawArrays（这两个属性关掉数组、用 vertexAttrib2f / 3f 给常量），画面完全一样，
// 但页面上的 Draw calls（读 gl:perfCounters()）从 1 涨到实例个数。列数 / 行数 / 大小可调，Wave 开关控制竖直方向的波动。
// 动画只由帧号决定（时间 = 帧号 / 60 秒，与墙钟无关）：播放时每个 requestAnimationFrame 回调加一帧，Step 一次加 10 帧，Reset 回到第 0 帧；暂停就是不再请求下一帧（窗口真的空闲）。
// 页面底部的 Lua 脚本做全部事情。宿主只做一件事：给窗口建一个脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css。macOS 上没有 WebGL（getContext 返回 nil），页面降级显示「WebGL not available」。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/webgl/04_instanced_draw";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — WebGL Instanced Drawing",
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
        std::fprintf(stderr, "[04_instanced_draw] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[04_instanced_draw] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
