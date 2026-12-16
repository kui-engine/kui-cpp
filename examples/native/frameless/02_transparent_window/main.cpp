// 透明窗口：无边框窗口，用 WindowConfig::transparent = true 创建（逐像素 alpha：页面没画东西的地方桌面直接透出来，窗口的形状由页面决定）。
// 页面背景是透明的，页面自己画一张「玻璃卡片」（半透明底色加投影），卡片顶部整条是拖拽区——卡片四周与圆角外面没有任何东西，桌面与后面的程序从那里透出来；
// 滑块与三个预设按钮（Solid 100% / Glass 75% / Ghost 40%）还可以再调 Window::setOpacity 把整个窗口（含内容）淡出一层；
// 复选框切换卡片是「玻璃」还是不透明的「实心」。右下角的三行读回当前设置。窗口一开始就是 85% 不透明（创建配置的 opacity，创建时生效）。
// 透明处真的是 alpha 0 由用例读 GPU 帧缓冲（DevTools 截图）的 alpha 通道确认。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/frameless/02_transparent_window";
constexpr int kMinPercent = 30;
constexpr int kMaxPercent = 100;
constexpr int kStartPercent = 85;   // 起始不透明度：走创建配置的 opacity（WindowConfig::opacity），启动时不再补调 setOpacity

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 页面上的数字与滑块显示成 percent%（30～100），不碰窗口本身。
void showOpacity(int percent) {
    if (percent < kMinPercent) percent = kMinPercent;
    if (percent > kMaxPercent) percent = kMaxPercent;
    const std::string text = std::to_string(percent) + "%";
    setText("opacityText", text);
    setText("opacityFact", text);
    kui::examples::setControlValue(byId("opacity"), std::to_string(percent));
}

// 把整个窗口的不透明度设成 percent%（30～100），页面跟着变。
void applyOpacity(int percent) {
    if (percent < kMinPercent) percent = kMinPercent;
    if (percent > kMaxPercent) percent = kMaxPercent;
    g_window->setOpacity(static_cast<float>(percent) / 100.0f);
    showOpacity(percent);
}

// 玻璃卡片（半透明 + 模糊）还是实心卡片。
void applyCard(bool glass) {
    byId("card")->setClassName(glass ? "glass" : "glass solid");
    setText("cardFact", glass ? "Glass" : "Solid");
}

} // namespace

int main() {
    kui::Platform::init();

    kui::WindowConfig config;
    config.title     = "KUI — Transparent Window";
    config.width     = 640;
    config.height    = 560;
    config.frameless = true;
    config.transparent = true;   // 逐像素 alpha：页面没画的地方桌面透出来
    config.opacity   = static_cast<float>(kStartPercent) / 100.0f;   // 创建时就带着起始不透明度
    auto window = kui::Window::create(config);
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    g_window = window.get();
    showOpacity(kStartPercent);   // 窗口已经是创建配置里的不透明度，这里只把页面上的读数补齐
    applyCard(true);

    byId("opacity")->addEventListener("input", [](kui::Event&) {
        applyOpacity(std::atoi(kui::examples::controlValue(byId("opacity")).c_str()));
    });
    byId("presetSolid")->addEventListener("click", [](kui::Event&) { applyOpacity(100); });
    byId("presetGlass")->addEventListener("click", [](kui::Event&) { applyOpacity(75); });
    byId("presetGhost")->addEventListener("click", [](kui::Event&) { applyOpacity(40); });
    byId("frosted")->addEventListener("change", [](kui::Event&) {
        applyCard(kui::examples::controlChecked(byId("frosted")));
    });

    byId("btn-close")->addEventListener("click", [](kui::Event&) { g_window->requestClose(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
