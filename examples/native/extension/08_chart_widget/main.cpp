// 扩展图表：<kui-hello id="chart" mode="chart"> 的 onPaint 按属性往内容盒里画柱子——series（四种波形 0 triangle / 1 ramp / 2 pulse / 3 noise）、bars（3～16 根）、phase（帧号 0～39）、
// color、labels（true / false，柱下的数值）、name（标题）。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   控件    #title（input 事件）→ name 属性；#series（change）→ series 属性；#bars（input）→ bars 属性并更新 #barsVal；#phase（input）→ phase 属性并更新 #phaseVal；
//           #color（change）→ color 属性；#labels（change）→ labels 属性「true」/「false」。每改一个属性扩展就收到 attributeChanged 并重画。
//   读数    另一条路：宿主调扩展的 getSeries(series, phase, bars)（三个整数参数，max_results 16）取回同一组数，#values 写「v0, v1, …」（逗号加空格），
//           #stats 写「min <最小> · max <最大> · avg <平均，一位小数，四舍五入>」。每次改控件后与动画每一步之后刷新。
//   Animate  勾上后每 200 ms 把 phase 加一（39 之后回到 0）：#phase 滑块静默设值、#phaseVal、phase 属性、读数一起更新。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/08_chart_widget";

struct State {
    kui::Document* doc = nullptr;
    kui::ExtensionManager* manager = nullptr;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

int intControl(const char* id) { return std::atoi(kui::examples::controlValue(byId(id)).c_str()); }

// 宿主读数：调扩展的 getSeries，另一条路得到图表上的同一组数。
void refreshValues() {
    const int series = intControl("series");
    const int bars = intControl("bars");
    const int phase = intControl("phase");
    const auto result = g.manager->invoke(byId("chart"), "getSeries",
                                          {kui::ExtensionValue::integer(series), kui::ExtensionValue::integer(phase), kui::ExtensionValue::integer(bars)}, 16);
    std::string text;
    long long sum = 0, low = 0, high = 0;
    size_t count = 0;
    if (result) {
        for (const auto& value : result.values) {
            const long long v = static_cast<long long>(value.intValue);
            text += (text.empty() ? "" : ", ") + std::to_string(v);
            if (count == 0 || v < low) low = v;
            if (count == 0 || v > high) high = v;
            sum += v;
            ++count;
        }
    }
    setText("values", text.empty() ? std::string("—") : text);
    if (count == 0) {
        setText("stats", "—");
        return;
    }
    char average[32];
    std::snprintf(average, sizeof average, "%.1f", std::round(static_cast<double>(sum) / static_cast<double>(count) * 10.0) / 10.0);
    setText("stats", "min " + std::to_string(low) + " · max " + std::to_string(high) + " · avg " + average);
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Extension Chart",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    doc->initExtensions(kui_examples_internal::findExtensionsDir("kui_ext_hello"));
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.manager = doc->extensionManager();

    byId("title")->addEventListener("input", [](kui::Event&) { byId("chart")->setAttribute("name", kui::examples::controlValue(byId("title"))); });
    byId("series")->addEventListener("change", [](kui::Event&) {
        byId("chart")->setAttribute("series", kui::examples::controlValue(byId("series")));
        refreshValues();
    });
    byId("bars")->addEventListener("input", [](kui::Event&) {
        const std::string value = kui::examples::controlValue(byId("bars"));
        setText("barsVal", value);
        byId("chart")->setAttribute("bars", value);
        refreshValues();
    });
    byId("phase")->addEventListener("input", [](kui::Event&) {
        const std::string value = kui::examples::controlValue(byId("phase"));
        setText("phaseVal", value);
        byId("chart")->setAttribute("phase", value);
        refreshValues();
    });
    byId("color")->addEventListener("change", [](kui::Event&) { byId("chart")->setAttribute("color", kui::examples::controlValue(byId("color"))); });
    byId("labels")->addEventListener("change", [](kui::Event&) { byId("chart")->setAttribute("labels", kui::examples::controlChecked(byId("labels")) ? "true" : "false"); });

    kui::Platform::setInterval([]() {
        if (!kui::examples::controlChecked(byId("animate"))) return;
        const std::string next = std::to_string((intControl("phase") + 1) % 40);
        kui::examples::setControlValue(byId("phase"), next);
        setText("phaseVal", next);
        byId("chart")->setAttribute("phase", next);
        refreshValues();
    }, 200);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    refreshValues();
    return kui::Platform::run();
}
