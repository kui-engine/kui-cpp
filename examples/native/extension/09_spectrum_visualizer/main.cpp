// 扩展频谱：<kui-hello id="spectrum" mode="spectrum"> 每个 tick 把自己的帧号前进 speed 步并请求重画（onTick + scheduleRepaint），onPaint 按帧号画 LED 灯格与峰值帽；
// onNeedsTick 在 paused 属性为 true 时回答「不要 tick」，页面就能睡眠。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   播放    #run：运行中 → 设 paused="true"，按钮写 Resume，#state 写 Paused；暂停中 → 设 paused="false"，按钮写 Pause，#state 写 Running。
//           #step：先暂停（同上），再调扩展的 setFrame(当前帧号 + 1)（getElementStats 的第 4 个结果是当前帧号；setFrame 把扩展里这个元素的帧号设成给定的数并请求重画）。
//           #reset：先暂停，再调 setFrame(0)（帧号回到 0）。
//   参数    #speed（input）→ speed 属性并更新 #speedVal；#bands（input）→ bands 属性并更新 #bandsVal；#color（change）→ color 属性；#peak（change）→ peak 属性「true」/「false」。
//   读数    每 250 ms：#frame = getElementStats 的第 4 个结果（帧号）、#ticks = 第 2 个（扩展对这个元素数到的 tick 次数）、#paints = 第 1 个（画了几次）；
//           #levels = getSpectrum(帧号, #bands 的值)（两个整数参数，max_results 24）取回的各频带电平，「v0, v1, …」逗号加空格。
//           暂停之后 Ticks 不再涨（扩展不再要 tick）；每次操作之后也立刻刷新一次。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/09_spectrum_visualizer";

struct State {
    kui::Document* doc = nullptr;
    kui::ExtensionManager* manager = nullptr;
    bool paused = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

long long intAt(const kui::ExtensionInvokeResult& result, size_t index) {
    return result && index < result.values.size() ? static_cast<long long>(result.values[index].intValue) : 0;
}

// 扩展对这个元素数到的：paints、ticks、attrChanges、frame。
kui::ExtensionInvokeResult elementStats() { return g.manager->invoke(byId("spectrum"), "getElementStats"); }

void refresh() {
    const auto stats = elementStats();
    const long long frame = intAt(stats, 3);
    setText("frame", std::to_string(frame));
    setText("ticks", std::to_string(intAt(stats, 1)));
    setText("paints", std::to_string(intAt(stats, 0)));
    const int bands = std::atoi(kui::examples::controlValue(byId("bands")).c_str());
    const auto levels = g.manager->invoke(byId("spectrum"), "getSpectrum", {kui::ExtensionValue::integer(frame), kui::ExtensionValue::integer(bands)}, 24);
    std::string text;
    if (levels) {
        for (const auto& value : levels.values) text += (text.empty() ? "" : ", ") + std::to_string(static_cast<long long>(value.intValue));
    }
    setText("levels", text.empty() ? std::string("—") : text);
}

void setPaused(bool paused) {
    g.paused = paused;
    byId("spectrum")->setAttribute("paused", paused ? "true" : "false");
    setText("run", paused ? "Resume" : "Pause");
    setText("state", paused ? "Paused" : "Running");
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Spectrum Visualizer",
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

    byId("run")->addEventListener("click", [](kui::Event&) {
        setPaused(!g.paused);
        refresh();
    });
    byId("step")->addEventListener("click", [](kui::Event&) {
        setPaused(true);
        const long long frame = intAt(elementStats(), 3);
        g.manager->invoke(byId("spectrum"), "setFrame", {kui::ExtensionValue::integer(frame + 1)});
        refresh();
    });
    byId("reset")->addEventListener("click", [](kui::Event&) {
        setPaused(true);
        g.manager->invoke(byId("spectrum"), "setFrame", {kui::ExtensionValue::integer(0)});
        refresh();
    });
    byId("speed")->addEventListener("input", [](kui::Event&) {
        const std::string value = kui::examples::controlValue(byId("speed"));
        setText("speedVal", value);
        byId("spectrum")->setAttribute("speed", value);
    });
    byId("bands")->addEventListener("input", [](kui::Event&) {
        const std::string value = kui::examples::controlValue(byId("bands"));
        setText("bandsVal", value);
        byId("spectrum")->setAttribute("bands", value);
        refresh();
    });
    byId("color")->addEventListener("change", [](kui::Event&) { byId("spectrum")->setAttribute("color", kui::examples::controlValue(byId("color"))); });
    byId("peak")->addEventListener("change", [](kui::Event&) { byId("spectrum")->setAttribute("peak", kui::examples::controlChecked(byId("peak")) ? "true" : "false"); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    refresh();
    kui::Platform::setInterval([]() { refresh(); }, 250);
    return kui::Platform::run();
}
