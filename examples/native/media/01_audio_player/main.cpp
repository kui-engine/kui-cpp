// 音频播放器：页面里一个真的 <audio src="clip.mp3">（26 秒的 MP3，和 page.html 放在同一个目录，由引擎按页面所在目录解析），所有控件都是宿主用这个元素自己的接口做的。
// 播放 / 暂停是一个按钮（播完之后再点一次从头播）；-10s / +10s 跳转当前时间（不小于 0、不超过总时长）；静音与音量滑块互不覆盖（拖音量会取消静音）；循环按钮切换 loop；
// 进度条以 0.1 秒为一格，拖动 / 点击 / 方向键都会 setCurrentTime。一个常驻的 200 毫秒定时器把元素的真实状态（paused / ended / currentTime / duration / volume / muted / loop /
// readyState / networkState / 错误码）读回页面——页面上显示的就是播放器此刻的状态，不是宿主自己记的。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/media/html_media_element.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/media/01_audio_player";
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

std::string fixed(double value, int digits) {
    char buffer[48];
    std::snprintf(buffer, sizeof buffer, "%.*f", digits, value);
    return buffer;
}

// 秒数写成 m:ss（取整数秒）；不是有限数或为负按 0。
std::string formatClock(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0) seconds = 0;
    const int total = static_cast<int>(seconds);
    const int s = total % 60;
    return std::to_string(total / 60) + ":" + (s < 10 ? "0" : "") + std::to_string(s);
}

void setPressed(const char* id, bool on) {
    byId(id)->setAttribute("aria-pressed", on ? "true" : "false");
    byId(id)->setClassName(on ? "kx-btn kx-btn-sm on" : "kx-btn kx-btn-sm");
}

// 把元素的真实状态整份推回页面（定时器每个节拍与每次操作之后都走这里）。
void render() {
    auto* media = g.media;
    const double duration = std::isfinite(media->duration()) && media->duration() > 0 ? media->duration() : 0.0;
    const double current = media->currentTime();
    const bool ended = media->ended();
    const bool playing = !media->paused() && !ended;
    const double volume = media->volume();
    const bool muted = media->muted();
    const bool loop = media->loop();
    const int code = static_cast<int>(media->errorCode());

    setText("stState", ended ? "Ended" : (media->paused() ? "Paused" : "Playing"));
    setText("stPos", fixed(current, 1) + " s");
    setText("stDur", fixed(duration, 1) + " s");
    setText("stVol", fixed(volume, 2));
    setText("stMuted", muted ? "yes" : "no");
    setText("stLoop", loop ? "on" : "off");
    setText("stReady", std::to_string(static_cast<int>(media->readyState())));
    setText("stNet", std::to_string(static_cast<int>(media->networkState())));
    setText("stError", code == 0 ? std::string("none") : "code " + std::to_string(code));

    setText("playBtn", playing ? "Pause" : "Play");
    byId("playBtn")->setAttribute("aria-label", playing ? "Pause" : "Play");
    setText("muteBtn", muted ? "Unmute" : "Mute");
    setPressed("muteBtn", muted);
    setPressed("loopBtn", loop);

    // 进度条：0..总时长的 0.1 秒数；元数据到了之后才有范围。
    auto* seek = byId("seek");
    const std::string maxText = std::to_string(std::lround(duration * 10.0));
    if (seek->getAttribute("max") != maxText) seek->setAttribute("max", maxText);
    kui::examples::setControlValue(seek, std::to_string(std::lround(current * 10.0)));
    setText("curTime", formatClock(current));
    setText("durTime", formatClock(duration));

    kui::examples::setControlValue(byId("volume"), std::to_string(std::lround(volume * 100.0)));
    setText("volumeVal", std::to_string(std::lround(volume * 100.0)) + "%");
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Audio Player",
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
    setText("backend", g.media->isMediaAvailable()
                           ? "Media backend ready: the audio plugin decodes clip.mp3 beside this page."
                           : "Media plugin is unavailable. Deploy kui_media_audio next to the executable.");
    render();

    byId("playBtn")->addEventListener("click", [](kui::Event&) {
        auto* media = g.media;
        if (!media->paused() && !media->ended()) {
            media->pause();
        } else {
            if (media->ended()) media->setCurrentTime(0.0);
            media->play();
        }
        render();
    });
    byId("backBtn")->addEventListener("click", [](kui::Event&) {
        g.media->setCurrentTime(std::fmax(0.0, g.media->currentTime() - 10.0));
        render();
    });
    byId("fwdBtn")->addEventListener("click", [](kui::Event&) {
        const double target = g.media->currentTime() + 10.0;
        const double duration = g.media->duration();
        g.media->setCurrentTime(duration > 0 && duration < target ? duration : target);
        render();
    });
    byId("muteBtn")->addEventListener("click", [](kui::Event&) {
        g.media->setMuted(!g.media->muted());
        render();
    });
    byId("loopBtn")->addEventListener("click", [](kui::Event&) {
        g.media->setLoop(!g.media->loop());
        render();
    });
    byId("volume")->addEventListener("input", [](kui::Event&) {
        const double percent = std::atof(kui::examples::controlValue(byId("volume")).c_str());
        g.media->setVolume(static_cast<float>(percent / 100.0));
        g.media->setMuted(false);
        render();
    });
    byId("seek")->addEventListener("input", [](kui::Event&) {
        const double tenths = std::atof(kui::examples::controlValue(byId("seek")).c_str());
        g.media->setCurrentTime(tenths / 10.0);
        render();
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
