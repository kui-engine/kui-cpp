// 音乐播放器（模拟）：宿主持有播放列表（5 首曲目，各有固定的时长）、当前曲目、已播毫秒数与播放 / 音量 / 静音 / 循环状态，不放真的声音。
// 一个常驻的 250 毫秒定时器在播放时推进进度；进度条是一个 0..曲长（秒）的滑块，拖动 / 点击 / 方向键 / Home / End 都会跳转（跳转是静默设值，不会再触发自己的 input）。
// 曲目播完：不是最后一首就接下一首并继续播；最后一首播完，开了循环就回到第一首继续播，否则停下并回到 0:00。上一首：已播满 3 秒（或本来就是第一首）先回到曲首，否则回上一首；
// 下一首：到头回第一首；点列表里的曲目从头播放。静音按钮与音量滑块互不覆盖：拖音量会取消静音，静音时音量数字写 Muted。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/showcase/07_music_player";
constexpr int kTrackCount = 5;
constexpr int kTickMs = 250;

struct Track {
    const char* title;
    const char* artist;
    int seconds;
};

const Track kTracks[kTrackCount] = {
    {"Midnight Dreams", "Synthwave Collective", 225},
    {"Neon Lights", "Synthwave Collective", 252},
    {"Digital Sunrise", "Pixel Harbor", 208},
    {"Retrowave", "Synthwave Collective", 301},
    {"Afterglow", "Pixel Harbor", 178},
};

struct State {
    kui::Document* doc = nullptr;
    int index = 0;
    int elapsedMs = 0;
    bool playing = false;
    int volume = 70;
    bool muted = false;
    bool repeat = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 秒数写成 m:ss。
std::string formatClock(int seconds) {
    const int s = seconds % 60;
    return std::to_string(seconds / 60) + ":" + (s < 10 ? "0" : "") + std::to_string(s);
}

int durationMs() { return kTracks[g.index].seconds * 1000; }

// 播放列表：当前曲目带 active 与 aria-current，序号位置换成音符。只在曲目变化时重画（不随定时器重画，悬停与焦点不会丢）。
void renderPlaylist() {
    std::string html;
    for (int i = 0; i < kTrackCount; ++i) {
        const bool active = i == g.index;
        html += std::string("<button class=\"track") + (active ? " active" : "") + "\" type=\"button\" role=\"listitem\" data-i=\"" + std::to_string(i) +
                "\" aria-current=\"" + (active ? "true" : "false") + "\"><span class=\"num\">" + (active ? std::string("♪") : std::to_string(i + 1)) +
                "</span><span class=\"tname\">" + kTracks[i].title + "</span><span class=\"tartist\">" + kTracks[i].artist + "</span><span class=\"tdur\">" +
                formatClock(kTracks[i].seconds) + "</span></button>";
    }
    byId("playlist")->setInnerHTML(html);
}

// 把整份状态推回页面（定时器每个节拍也走这里）。
void render() {
    const Track& track = kTracks[g.index];
    setText("title", track.title);
    setText("artist", track.artist);
    setText("trackNo", "Track " + std::to_string(g.index + 1) + " of " + std::to_string(kTrackCount));
    byId("art")->setClassName("art art" + std::to_string(g.index));

    auto* seek = byId("seek");
    const std::string maxText = std::to_string(track.seconds);
    if (seek->getAttribute("max") != maxText) seek->setAttribute("max", maxText);
    kui::examples::setControlValue(seek, std::to_string(g.elapsedMs / 1000));
    setText("curTime", formatClock(g.elapsedMs / 1000));
    setText("durTime", formatClock(track.seconds));

    setText("playBtn", g.playing ? "⏸" : "▶");
    byId("playBtn")->setAttribute("aria-label", g.playing ? "Pause" : "Play");
    byId("repeatBtn")->setAttribute("aria-pressed", g.repeat ? "true" : "false");
    byId("repeatBtn")->setClassName(g.repeat ? "kx-btn kx-btn-sm on" : "kx-btn kx-btn-sm");
    setText("muteBtn", g.muted ? "Unmute" : "Mute");
    byId("muteBtn")->setAttribute("aria-pressed", g.muted ? "true" : "false");
    byId("muteBtn")->setClassName(g.muted ? "kx-btn kx-btn-sm on" : "kx-btn kx-btn-sm");
    kui::examples::setControlValue(byId("volume"), std::to_string(g.volume));
    setText("volumeVal", g.muted ? std::string("Muted") : std::to_string(g.volume) + "%");
}

// 曲目播完（定时器推过曲尾，或播放中把滑块拖到曲尾）。
void trackEnded() {
    if (g.index + 1 < kTrackCount) {
        ++g.index;
        g.elapsedMs = 0;
        renderPlaylist();
    } else if (g.repeat) {
        g.index = 0;
        g.elapsedMs = 0;
        renderPlaylist();
    } else {
        g.playing = false;
        g.elapsedMs = 0;
    }
    render();
}

void tick() {
    if (!g.playing) return;
    g.elapsedMs += kTickMs;
    if (g.elapsedMs >= durationMs()) trackEnded();
    else render();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Music Player",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    renderPlaylist();
    render();

    byId("playBtn")->addEventListener("click", [](kui::Event&) {
        g.playing = !g.playing;
        render();
    });
    byId("prevBtn")->addEventListener("click", [](kui::Event&) {
        if (g.elapsedMs >= 3000 || g.index == 0) {
            g.elapsedMs = 0;
        } else {
            --g.index;
            g.elapsedMs = 0;
            renderPlaylist();
        }
        render();
    });
    byId("nextBtn")->addEventListener("click", [](kui::Event&) {
        g.index = (g.index + 1) % kTrackCount;
        g.elapsedMs = 0;
        renderPlaylist();
        render();
    });
    byId("playlist")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* row = target ? target->closest("button.track") : nullptr;
        if (!row || !row->hasAttribute("data-i")) return;
        g.index = std::atoi(std::string(row->getAttribute("data-i")).c_str());
        g.elapsedMs = 0;
        g.playing = true;
        renderPlaylist();
        render();
    });
    byId("seek")->addEventListener("input", [](kui::Event&) {
        g.elapsedMs = std::atoi(kui::examples::controlValue(byId("seek")).c_str()) * 1000;
        if (g.playing && g.elapsedMs >= durationMs()) trackEnded();
        else render();
    });
    byId("volume")->addEventListener("input", [](kui::Event&) {
        g.volume = std::atoi(kui::examples::controlValue(byId("volume")).c_str());
        g.muted = false;
        render();
    });
    byId("muteBtn")->addEventListener("click", [](kui::Event&) {
        g.muted = !g.muted;
        render();
    });
    byId("repeatBtn")->addEventListener("click", [](kui::Event&) {
        g.repeat = !g.repeat;
        render();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    kui::Platform::setInterval([]() { tick(); }, kTickMs);
    return kui::Platform::run();
}
