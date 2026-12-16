// 窗口缩放响应：窗口每次改尺寸（拖边框、最大化、程序里 resize，来源不论）平台层都会调 onResize 回调，参数是新的客户区尺寸（CSS 像素）。
// 宿主在回调里把宽、高、宽高比、横竖向、断点名与「收到过几次通知」写进页面；页面里的栅格列数则由样式里的媒体查询按同一个视口宽度决定
// （宿主与样式用同一组断点：宽度小于 640 为 Compact、640～959 为 Regular、960 起为 Wide）。三个预设按钮调 Window::resize 真的改原生窗口尺寸，
// 所以不用手拖边框也能看到整条链路。宽高比用整数运算取两位小数（四舍五入），不依赖浮点格式化。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/platform/01_window_resize";

kui::Document* g_doc = nullptr;
int g_events = 0;

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// 断点名：与 page.html 里的媒体查询（max-width: 639px / min-width: 960px）是同一组边界。
std::string breakpointName(kui::u32 width) {
    if (width < 640) return "Compact";
    if (width >= 960) return "Wide";
    return "Regular";
}

std::string orientationName(kui::u32 width, kui::u32 height) {
    if (width > height) return "Landscape";
    if (width < height) return "Portrait";
    return "Square";
}

// 宽 / 高，四舍五入到两位小数（高为 0 时写 0.00，最小化时窗口会报 0 × 0）。
std::string aspectText(kui::u32 width, kui::u32 height) {
    if (height == 0) return "0.00";
    const unsigned long long hundredths = (static_cast<unsigned long long>(width) * 100ULL + height / 2) / height;
    const unsigned long long fraction = hundredths % 100ULL;
    return std::to_string(hundredths / 100ULL) + "." + (fraction < 10 ? "0" : "") + std::to_string(fraction);
}

void render(kui::u32 width, kui::u32 height) {
    setText("w", std::to_string(width));
    setText("h", std::to_string(height));
    setText("aspect", aspectText(width, height));
    setText("orient", orientationName(width, height));
    setText("bp", breakpointName(width));
    setText("events", std::to_string(g_events));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Window Resize",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    render(window->width(), window->height());

    window->onResize([](kui::u32 width, kui::u32 height) {
        ++g_events;
        render(width, height);
    });

    // 预设按钮：真的改原生窗口的客户区尺寸，随后收到的 onResize 通知刷新数字。
    doc->getElementById("presetCompact")->addEventListener("click", [&window](kui::Event&) { window->resize(520, 420); });
    doc->getElementById("presetRegular")->addEventListener("click", [&window](kui::Event&) { window->resize(800, 600); });
    doc->getElementById("presetWide")->addEventListener("click", [&window](kui::Event&) { window->resize(1100, 700); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
