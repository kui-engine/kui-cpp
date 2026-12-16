// Tank Game (Lua)：整个游戏写在页面的 Lua 脚本里（同目录的 page.html，各语言共用），画在 <canvas> 的 2D 上下文。
// 玩家坦克 W / S 前后、A / D 转向、Q / E 转炮塔、空格开火，P 暂停；AI 坦克在巡逻 / 追击 / 攻击三种模式间切换，击中五次击毁、三秒后重生。
// 世界按固定步长（每拍 1/60 秒）推进，只由「种子 + 拍数 + 每拍的按键」决定：障碍物与 AI 的随机数取自带种子的发生器，
// 所以「New round」用同一个种子重开、暂停后「+1 tick」/「+1 s」单步推进，画面和右侧状态都是确定的。
// 画布位图固定 800 x 600，显示尺寸由脚本按战场区域等比缩放，窗口大小变了跟着重算。
// 宿主只做一件事：给窗口建脚本引擎、绑定文档、执行页面里的脚本（C / Go / Rust 的运行器对每个示例都是这样做的）。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/tank_game_lua";

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Tank Game (Lua)",
        .width  = 900,
        .height = 700,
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
        std::fprintf(stderr, "[tank_game_lua] ScriptEngine::create() failed; the page's Lua will not run.\n");
    }
#else
    std::fprintf(stderr, "[tank_game_lua] KUI_HAS_SCRIPTING is off; the page's Lua will not run.\n");
#endif
    hooks.start();

    return kui::Platform::run();
}
