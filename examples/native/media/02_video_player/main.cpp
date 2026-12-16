// 视频播放器：页面里一个真的 <video src="clip.mp4">（13 秒的 H.264，和 page.html 放在同一个目录，由引擎按页面所在目录解析），控件都是宿主用这个元素自己的接口做的。
// 和音频播放器不同的是它有画面与键盘：点画面（或居中的大按钮）播放 / 暂停并把焦点交给播放器；焦点在播放器上（不在按钮 / 滑块里）时，空格 播放 / 暂停、← → 后退 / 前进 10 秒、
// ↑ ↓ 音量 ±10%、M 静音、Home 回到开头。-10s / +10s 不小于 0、不超过总时长；静音与音量滑块互不覆盖（拖音量会取消静音）；进度条以 0.1 秒为一格。播完之后再播放从头开始。
// 一个常驻的 200 毫秒定时器把元素的真实状态（paused / ended / currentTime / duration / volume / muted / readyState / networkState）读回页面。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/media/html_media_element.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/media/02_video_player";
constexpr int kTickMs = 200;

struct State {
    kui::Document* doc = nullptr;
    kui::HTMLMediaElement* media = nullptr;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 秒数写成 m:ss（取整数秒）；不是有限数或为负按 0。
std::string formatClock(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0) seconds = 0;
    const int total = static_cast<int>(seconds);
    const int s = total % 60;
    return std::to_string(total / 60) + ":" + (s < 10 ? "0" : "") + std::to_string(s);
}

long percentOf(double volume) { return std::lround(volume * 100.0); }

// 把元素的真实状态整份推回页面（定时器每个节拍与每次操作之后都走这里）。
void render() {
    auto* media = g.media;
    const double duration = std::isfinite(media->duration()) && media->duration() > 0 ? media->duration() : 0.0;
    const double current = media->currentTime();
    const bool ended = media->ended();
    const bool playing = !media->paused() && !ended;
    const bool muted = media->muted();
    const long percent = percentOf(media->volume());

    setText("playBtn", playing ? "Pause" : "Play");
    byId("playBtn")->setAttribute("aria-label", playing ? "Pause" : "Play");
    byId("bigPlay")->setClassName(playing ? "big-play hidden" : "big-play");
    setText("muteBtn", muted ? "Unmute" : "Mute");
    byId("muteBtn")->setAttribute("aria-pressed", muted ? "true" : "false");
    byId("muteBtn")->setClassName(muted ? "kx-btn kx-btn-sm on" : "kx-btn kx-btn-sm");

    auto* seek = byId("seek");
    const std::string maxText = std::to_string(std::lround(duration * 10.0));
    if (seek->getAttribute("max") != maxText) seek->setAttribute("max", maxText);
    kui::examples::setControlValue(seek, std::to_string(std::lround(current * 10.0)));
    setText("curTime", formatClock(current));
    setText("durTime", formatClock(duration));
    kui::examples::setControlValue(byId("volume"), std::to_string(percent));
    setText("volumeVal", std::to_string(percent) + "%");

    setText("status", std::string(ended ? "Ended" : (media->paused() ? "Paused" : "Playing")) + " · " + formatClock(current) + " / " + formatClock(duration) +
                          " · volume " + std::to_string(percent) + "%" + (muted ? " · muted" : "") + " · readyState " +
                          std::to_string(static_cast<int>(media->readyState())) + " · networkState " +
                          std::to_string(static_cast<int>(media->networkState())));
}

void togglePlay() {
    auto* media = g.media;
    if (!media->paused() && !media->ended()) {
        media->pause();
    } else {
        if (media->ended()) media->setCurrentTime(0.0);
        media->play();
    }
    render();
}

void skip(double seconds) {
    const double target = g.media->currentTime() + seconds;
    const double duration = g.media->duration();
    if (seconds < 0) g.media->setCurrentTime(std::fmax(0.0, target));
    else g.media->setCurrentTime(duration > 0 && duration < target ? duration : target);
    render();
}

void setVolumePercent(long percent) {
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    g.media->setVolume(static_cast<float>(percent / 100.0));
    g.media->setMuted(false);
    render();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Video Player",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.media = dynamic_cast<kui::HTMLMediaElement*>(doc->getElementById("media"));
    if (!g.media) return 4;
    g.media->setVolume(0.75f);
    render();
    if (!g.media->isMediaAvailable()) setText("status", "Media plugin is unavailable. Deploy kui_media_video next to the executable.");

    byId("screen")->addEventListener("click", [](kui::Event&) {
        byId("player")->focus();
        togglePlay();
    });
    byId("playBtn")->addEventListener("click", [](kui::Event&) { togglePlay(); });
    byId("backBtn")->addEventListener("click", [](kui::Event&) { skip(-10.0); });
    byId("fwdBtn")->addEventListener("click", [](kui::Event&) { skip(10.0); });
    byId("muteBtn")->addEventListener("click", [](kui::Event&) {
        g.media->setMuted(!g.media->muted());
        render();
    });
    byId("volume")->addEventListener("input", [](kui::Event&) {
        setVolumePercent(std::lround(std::atof(kui::examples::controlValue(byId("volume")).c_str())));
    });
    byId("seek")->addEventListener("input", [](kui::Event&) {
        g.media->setCurrentTime(std::atof(kui::examples::controlValue(byId("seek")).c_str()) / 10.0);
        render();
    });

    // 键盘快捷键挂在播放器容器上；焦点在按钮 / 滑块里时让它们自己处理（否则空格会既点按钮又触发这里，播放状态翻两次）。
    byId("player")->addEventListener("keydown", [](kui::Event& e) {
        auto& key = static_cast<kui::KeyboardEvent&>(e);
        if (key.ctrlKey() || key.altKey() || key.metaKey()) return;
        auto* target = kui::examples::eventTarget(e);
        if (target && target->closest("button, input")) return;
        const std::string name = key.key();
        if (name == " ") togglePlay();
        else if (name == "ArrowLeft") skip(-10.0);
        else if (name == "ArrowRight") skip(10.0);
        else if (name == "ArrowUp") setVolumePercent(percentOf(g.media->volume()) + 10);
        else if (name == "ArrowDown") setVolumePercent(percentOf(g.media->volume()) - 10);
        else if (name == "m" || name == "M") {
            g.media->setMuted(!g.media->muted());
            render();
        } else if (name == "Home") {
            g.media->setCurrentTime(0.0);
            render();
        } else return;
        e.preventDefault();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    kui::Platform::setInterval([]() { render(); }, kTickMs);
    return kui::Platform::run();
}
