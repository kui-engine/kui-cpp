// 圆角窗口：无边框窗口的外轮廓由 Window::setFrameRadius 决定——这是窗口自己的形状（Windows 上用窗口区域裁出来），不是页面里画的圆角。
// 滑块（0～40，步长 2）与四个预设（Square 0 / Soft 8 / Round 16 / Large 32）随时改半径；复选框用 Window::setFramelessShadow / setFramelessSizeable
// 切换窗口阴影与「拖边缘改大小」；标题栏是页面自己画的（整条是拖拽区），左边三个圆点是 macOS 风格的窗口按钮：红 = 关闭请求（requestClose），黄 = 最小化，绿 = 最大化 / 还原。
// 页面右边的「预览」是同样半径的 CSS 圆角矩形，「Window」读回阴影 / 边缘 / 状态（半径是宿主刚设的值）。最大化的窗口总是方的，半径保留、还原后重新生效。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/frameless/04_round_corners";
constexpr int kMaxRadius = 40;
constexpr int kPresetRadius[4] = {0, 8, 16, 32};
const char* const kPresetIds[4] = {"presetSquare", "presetSoft", "presetRound", "presetPill"};

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 把窗口的圆角半径设成 radius（CSS px，0～40）：窗口形状、数字、滑块、预设高亮、页面里的 CSS 预览一起变。
void applyRadius(int radius) {
    if (radius < 0) radius = 0;
    if (radius > kMaxRadius) radius = kMaxRadius;
    g_window->setFrameRadius(static_cast<float>(radius));
    const std::string text = std::to_string(radius) + " px";
    setText("radiusText", text);
    setText("radiusFact", text);
    kui::examples::setControlValue(byId("radius"), std::to_string(radius));
    byId("preview")->setAttribute("style", "border-radius: " + std::to_string(radius) + "px");
    for (int i = 0; i < 4; ++i) {
        byId(kPresetIds[i])->setClassName(kPresetRadius[i] == radius ? "kx-btn on" : "kx-btn");
    }
}

// 阴影 / 边缘 / 状态从窗口读回（resize 与最大化 / 还原时重读）。
void readWindow() {
    setText("shadowFact", g_window->hasFramelessShadow() ? "On" : "Off");
    setText("edgeFact", g_window->isFramelessSizeable() ? "Resizable" : "Fixed");
    const bool maximized = g_window->isMaximized();
    setText("stateFact", g_window->isMinimized() ? "Minimized" : (maximized ? "Maximized" : "Normal"));
    const char* maxTitle = maximized ? "Restore" : "Maximize";
    byId("dot-max")->setAttribute("title", maxTitle);
    byId("dot-max")->setAttribute("aria-label", maxTitle);
}

} // namespace

int main() {
    kui::Platform::init();

    kui::WindowConfig config;
    config.title       = "KUI — Round Corners";
    config.width       = 640;
    config.height      = 440;
    config.frameless   = true;
    config.shadow      = true;
    config.sizeable    = true;
    config.frameRadius = 16.0f;
    auto window = kui::Window::create(config);
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    g_window = window.get();
    applyRadius(16);
    readWindow();
    window->addEventListener("resize", [](kui::Event&) { readWindow(); });

    byId("radius")->addEventListener("input", [](kui::Event&) {
        applyRadius(std::atoi(kui::examples::controlValue(byId("radius")).c_str()));
    });
    for (int i = 0; i < 4; ++i) {
        byId(kPresetIds[i])->addEventListener("click", [i](kui::Event&) { applyRadius(kPresetRadius[i]); });
    }
    byId("shadow")->addEventListener("change", [](kui::Event&) {
        g_window->setFramelessShadow(kui::examples::controlChecked(byId("shadow")));
        readWindow();
    });
    byId("sizeable")->addEventListener("change", [](kui::Event&) {
        g_window->setFramelessSizeable(kui::examples::controlChecked(byId("sizeable")));
        readWindow();
    });

    byId("dot-close")->addEventListener("click", [](kui::Event&) { g_window->requestClose(); });
    byId("dot-min")->addEventListener("click", [](kui::Event&) { g_window->minimize(); });
    byId("dot-max")->addEventListener("click", [](kui::Event&) {
        if (g_window->isMaximized()) g_window->restore();
        else g_window->maximize();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
