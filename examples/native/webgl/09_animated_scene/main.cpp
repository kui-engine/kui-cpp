// <canvas> 的 WebGL 动画场景：一个小太阳系——太阳、三颗行星（轨道半径 0.34 / 0.58 / 0.82，周期 120 / 240 / 480 帧）、绕行星 B 转的月亮、每颗行星一圈轨道环、一片固定种子的星空。
// 每个物体都是一次 draw call，每帧换的只是 uniform（中心、大小、颜色）：同一个圆盘（TRIANGLE_FAN）/ 圆环（LINE_LOOP）顶点缓冲反复用，星空是一次 POINTS；页面上的 Draw calls 读 gl:perfCounters()。
// 画面只由帧号决定（与墙钟无关；行星角度 = 2π 帧号 / 周期，12 点钟起顺时针）：播放时每个 requestAnimationFrame 回调加「速度」帧，Step 一次加 10 帧，Reset 回到第 0 帧；暂停就是不再请求下一帧（窗口真的空闲）。
// 页面底部的 Lua 脚本做全部事情。宿主只做一件事：给窗口建一个脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css。macOS 上没有 WebGL（getContext 返回 nil），页面降级显示「WebGL not available」。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/webgl/09_animated_scene";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — WebGL Animated Scene",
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
        std::fprintf(stderr, "[09_animated_scene] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[09_animated_scene] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
