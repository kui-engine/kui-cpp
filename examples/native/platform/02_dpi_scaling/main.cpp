// DPI 缩放：窗口的设备像素比（DPR）决定一个 CSS 像素占几个设备像素。页面显示 DPR、百分比、主显示器缩放、窗口的 CSS 尺寸与设备像素尺寸、
// 最接近的标准缩放档，以及三条固定 CSS 宽度的标尺在此刻覆盖多少设备像素——这些数字不是启动时读一次。
// KUI 没有单独的「DPI 变了」事件：Windows 在窗口移到另一块显示器 / 系统缩放变化时发 WM_DPICHANGED，引擎把窗口改成系统建议的新尺寸（于是窗口的 resize 通知来了），
// 并在同一个处理里把新的 DPR 交给渲染后端——而且是在改尺寸之后。所以宿主在收到 resize、移动结束（moveend）、获得焦点（focus）之后，
// 不在回调里立刻读，而是用 setTimeout(0) 等当前这条消息处理完再读 devicePixelRatio，并把一串连发的通知合并成一次刷新；页面上写着「刷新了几次、最近一次由谁触发」。
// 取整一律先转成 double 再算、四舍五入，三种语言结果一致。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/platform/02_dpi_scaling";
constexpr int kPresets[] = {100, 125, 150, 175, 200, 250, 300};

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;
int g_updates = 0;
bool g_pending = false;
std::string g_source = "startup";

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// 四舍五入：value * factor + 0.5 取整（float 的 1.25 转 double 仍是 1.25，不会差一个舍入）。
int roundScaled(double value, double factor) {
    return static_cast<int>(value * factor + 0.5);
}

// 两位小数（DPR 1.25 -> "1.25"，2 -> "2.00"）。
std::string twoDecimals(float value) {
    const int hundredths = roundScaled(static_cast<double>(value), 100.0);
    const int fraction = hundredths % 100;
    return std::to_string(hundredths / 100) + "." + (fraction < 10 ? "0" : "") + std::to_string(fraction);
}

// 最接近 percent 的标准档；一样近取小的。
int nearestPreset(int percent) {
    int best = kPresets[0];
    for (int preset : kPresets) {
        const int diff = preset > percent ? preset - percent : percent - preset;
        const int bestDiff = best > percent ? best - percent : percent - best;
        if (diff < bestDiff) best = preset;
    }
    return best;
}

std::string deviceText(int css, float dpr) {
    return std::to_string(roundScaled(static_cast<double>(css), static_cast<double>(dpr)));
}

void refresh(const std::string& source) {
    const float dpr = g_window->devicePixelRatio();
    const int width = static_cast<int>(g_window->width());
    const int height = static_cast<int>(g_window->height());
    ++g_updates;
    g_source = source;
    setText("dpr", twoDecimals(dpr));
    const int percent = roundScaled(static_cast<double>(dpr), 100.0);
    setText("scale", std::to_string(percent) + "%");
    setText("monScale", twoDecimals(kui::Platform::primaryMonitor().scale) + "×");
    setText("cssSize", std::to_string(width) + " × " + std::to_string(height));
    setText("devSize", deviceText(width, dpr) + " × " + deviceText(height, dpr));
    setText("updates", std::to_string(g_updates));
    setText("source", g_source);
    const int nearest = nearestPreset(percent);
    for (int preset : kPresets) {
        if (auto* chip = g_doc->getElementById(("chip" + std::to_string(preset)).c_str())) {
            chip->setClassName(preset == nearest ? "chip on" : "chip");
        }
    }
    for (int i = 1; i <= 3; ++i) {
        const int css = i * 100;
        setText(("rule" + std::to_string(i)).c_str(), std::to_string(css) + " CSS px = " + deviceText(css, dpr) + " device px");
    }
}

// 把一串连发的通知合并成一次：这条消息处理完之后（setTimeout 0）再读，最后一个来源为准。
void request(const std::string& source) {
    g_source = source;
    if (g_pending) return;
    g_pending = true;
    kui::Platform::setTimeout([]() {
        g_pending = false;
        refresh(g_source);
    }, 0);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — DPI Scaling",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    g_window = window.get();
    refresh("startup");

    window->onResize([](kui::u32, kui::u32) { request("resize"); });
    window->addEventListener("moveend", [](kui::Event&) { request("moved"); });
    window->addEventListener("focus", [](kui::Event&) { request("focus"); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
