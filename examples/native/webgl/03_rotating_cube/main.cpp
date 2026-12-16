// <canvas> 的 WebGL 3D：一个平涂的立方体（6 个面各一种颜色），一个索引缓冲（36 个索引）、一个 uMVP（透视 x 视图 x 模型，4 x 4 列主序矩阵）uniform，一次 drawElements 画完；
// 深度测试（DEPTH_TEST）与背面剔除（CULL_FACE）可以关掉：两个都关时同一个像素上后画的面盖掉先画的面，立方体里面的背面就露出来了。
// 画面只由偏航角 / 俯仰角决定（度数，与墙钟无关）：播放时每个 requestAnimationFrame 回调把偏航角加 1 度，暂停后可以单步、拨到任意角度并定格取值；暂停就是不再请求下一帧（窗口真的空闲）。
// 页面底部的 Lua 脚本做全部事情。宿主只做一件事：给窗口建一个脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css。macOS 上没有 WebGL（getContext 返回 nil），页面降级显示「WebGL not available」。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/webgl/03_rotating_cube";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — WebGL Rotating Cube",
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
        std::fprintf(stderr, "[03_rotating_cube] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[03_rotating_cube] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
