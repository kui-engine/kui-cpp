// <lottie-player>：同目录的 pulse.json（页面里 src="pulse.json"，随页面一起分发）用播放器自己的接口控制——Play / Pause、
// Stop（回到第一帧）、Loop、倍速（0.5× / 1× / 2×，写 speed 属性）、拖动条跳到动画的某个位置（先暂停再 seek）。
// 一个 100 ms 的定时器把播放器真实的状态（是否在播、播到百分之几）读回页面；不循环时播到头会停在最后一帧（Finished），
// 再按 Play 从头播。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cmath>
#include <cstdlib>
#include <string>
#include <unordered_map>

#include "../../common/demo_runtime.h"

#ifndef KUI_CPP_WRAPPER
#include <kui/animation/lottie_player.h>
#include <kui/dom/html_lottie_element.h>
#endif

namespace {

constexpr const char* kEntryId = "native/animation/03_lottie_player";
constexpr unsigned kPollMs = 100;

// 原生是 HTMLLottieElement 的方法，Wrapper 里是 Element 上的 lottie* 接口；这里抹平成同一组小函数。
struct Player {
    kui::Element* element = nullptr;
#ifndef KUI_CPP_WRAPPER
    kui::HTMLLottieElement* lottie() const { return static_cast<kui::HTMLLottieElement*>(element); }
    void play() { lottie()->play(); }
    void pause() { lottie()->pause(); }
    void stop() { lottie()->stop(); }
    void seek(double position) { lottie()->seek(position); }
    bool playing() const { return lottie()->isPlaying(); }
    double position() const { return lottie()->currentPosition(); }
    bool complete() const { return lottie()->complete(); }
    unsigned width() const { return lottie()->naturalWidth(); }
    unsigned height() const { return lottie()->naturalHeight(); }
#else
    void play() { element->play(); }
    void pause() { element->pause(); }
    void stop() { element->lottieStop(); }
    void seek(double position) { element->lottieSeek(position); }
    bool playing() const { return element->lottieState().playing != 0; }
    double position() const { return element->lottieState().position; }
    bool complete() const { return element->lottieComplete(); }
    unsigned width() const { return static_cast<unsigned>(element->lottieNaturalSize().width); }
    unsigned height() const { return static_cast<unsigned>(element->lottieNaturalSize().height); }
#endif
};

struct State {
    kui::Document* doc = nullptr;
    Player player;
    bool stopped = false;      // 按过 Stop 且之后没再播 / 拖
    bool loop = true;
    std::string shownState;
    std::unordered_map<std::string, std::string> shown;   // 每个读数上一次写进页面的文字：没变就不写，暂停时定时器不让窗口醒着
};

State g;

void setText(const char* id, const std::string& text) {
    auto found = g.shown.find(id);
    if (found != g.shown.end() && found->second == text) return;
    g.shown[id] = text;
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

int percent() { return static_cast<int>(std::lround(g.player.position() * 100.0)); }

// 把播放器此刻的真实状态写回页面：状态标签、Play / Pause 按钮文字、位置读数与拖动条。
void refresh() {
    const bool playing = g.player.playing();
    const int pct = percent();
    std::string state = "Playing";
    if (!playing) state = g.stopped ? "Stopped" : (!g.loop && pct >= 100 ? "Finished" : "Paused");
    if (state != g.shownState) {
        g.shownState = state;
        setText("state", state);
        if (auto* tag = g.doc->getElementById("state")) {
            tag->removeClass("kx-tag-success");
            tag->removeClass("kx-tag-warning");
            tag->addClass(playing ? "kx-tag-success" : "kx-tag-warning");
        }
    }
    setText("playBtn", playing ? "Pause" : "Play");
    setText("position", "Position " + std::to_string(pct) + " %");
    setText("seekValue", std::to_string(pct) + " %");
    // 拖动条跟着播放走（静默设值，不触发 input）；只在位置变了时写，免得打断正在拖的手。
    auto* seek = g.doc->getElementById("seek");
    const std::string want = std::to_string((pct / 5) * 5);
    if (kui::examples::controlValue(seek) != want) kui::examples::setControlValue(seek, want);
}

void onPlayPause() {
    if (g.player.playing()) {
        g.player.pause();
    } else {
        g.stopped = false;
        // 不循环播到头之后再按 Play：从头播。
        if (g.player.position() >= 0.999) g.player.seek(0.0);
        g.player.play();
    }
    refresh();
}

void onStop() {
    g.player.stop();
    g.stopped = true;
    refresh();
}

void onSeek() {
    const int value = std::atoi(kui::examples::controlValue(g.doc->getElementById("seek")).c_str());
    g.player.pause();
    g.stopped = false;
    g.player.seek(value / 100.0);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Lottie Player",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.player.element = doc->getElementById("lottie");
    if (g.player.element && g.player.complete()) {
        setText("status", "pulse.json \xC2\xB7 " + std::to_string(g.player.width()) + " \xC3\x97 " +
                              std::to_string(g.player.height()) + " px");
        g.player.play();
    } else {
        setText("status", "Lottie decoder rejected pulse.json");
    }
    refresh();

    doc->getElementById("playBtn")->addEventListener("click", [](kui::Event&) { onPlayPause(); });
    doc->getElementById("stopBtn")->addEventListener("click", [](kui::Event&) { onStop(); });
    doc->getElementById("seek")->addEventListener("input", [](kui::Event&) { onSeek(); });
    doc->getElementById("loop")->addEventListener("change", [](kui::Event&) {
        g.loop = kui::examples::controlChecked(g.doc->getElementById("loop"));
        if (g.loop) g.player.element->setAttribute("loop", ""); else g.player.element->removeAttribute("loop");
        refresh();
    });
    doc->getElementById("speed")->addEventListener("change", [](kui::Event&) {
        g.player.element->setAttribute("speed", kui::examples::controlValue(g.doc->getElementById("speed")));
    });

    kui::Platform::setInterval([]() { refresh(); }, kPollMs);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
