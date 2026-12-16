// 媒体控件：页面里一个 <video controls src="clip.mp4">（8 秒的 H.264，和 page.html 放在同一个目录），本例不自己做播放控件，而是看元素自带的控制条（播放 / 暂停、进度条、时间、音量图标与音量条）
// 怎么工作、元素派发什么事件。右边三个勾选框对应元素的 controls / loop / muted，宿主每 200 毫秒把元素的真实状态读回来（在控制条上点静音图标，Muted 也跟着变）；
// 「Break source」把 src 换成一个不存在的文件，元素派发 error（错误码 4，networkState 3），「Restore source」换回 clip.mp4（重新装载，依次派发 durationchange / loadedmetadata / loadeddata），
// 「Reload」调 load()。下面的事件记录把元素派发的事件一条条列出来（最新在上、留 12 条；序号 #N 是自上次 Clear 起的第几个）：loadedmetadata / durationchange 带时长，loadeddata 带 readyState，
// play / pause / ended 带当前时间，volumechange 带音量与静音，error 带错误码；timeupdate 太密，只在右上角计数。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/media/html_media_element.h>

#include <cmath>
#include <cstdio>
#include <deque>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/media/03_media_controls";
constexpr int kTickMs = 200;
constexpr size_t kMaxLines = 12;

struct State {
    kui::Document* doc = nullptr;
    kui::HTMLMediaElement* media = nullptr;
    std::deque<std::string> lines;   // 最新在前，已经是 HTML
    int seq = 0;
    int timeupdates = 0;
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

double safeDuration() {
    const double d = g.media->duration();
    return std::isfinite(d) && d > 0 ? d : 0.0;
}

void renderLog() {
    std::string html;
    for (const auto& line : g.lines) html += line;
    byId("log")->setInnerHTML(html);
}

void renderCounts() { setText("counts", "timeupdate × " + std::to_string(g.timeupdates)); }

// 记一条事件：#序号 名字 · 详情。名字与详情都是宿主自己拼的 ASCII，不含需要转义的字符。
void logEvent(const std::string& name, const std::string& detail) {
    ++g.seq;
    std::string line = "<div class=\"kx-log-line\"><span class=\"kx-log-time\">#" + std::to_string(g.seq) + "</span>" + name;
    if (!detail.empty()) line += " · " + detail;
    line += "</div>";
    g.lines.push_front(line);
    while (g.lines.size() > kMaxLines) g.lines.pop_back();
    renderLog();
}

// 把元素的真实状态推回页面：状态摘要与三个勾选框（只在不一致时才写，免得和用户的点击打架）。
void render() {
    auto* media = g.media;
    const bool ended = media->ended();
    const int code = static_cast<int>(media->errorCode());
    setText("summary", std::string(ended ? "Ended" : (media->paused() ? "Paused" : "Playing")) + " · " + formatClock(media->currentTime()) + " / " +
                           formatClock(safeDuration()) + " · volume " + std::to_string(std::lround(media->volume() * 100.0)) + "%" +
                           (media->muted() ? " · muted" : "") + " · readyState " + std::to_string(static_cast<int>(media->readyState())) +
                           " · networkState " + std::to_string(static_cast<int>(media->networkState())) +
                           (code != 0 ? " · error " + std::to_string(code) : ""));
    const bool controls = byId("media")->hasAttribute("controls");
    if (kui::examples::controlChecked(byId("optControls")) != controls) kui::examples::setControlChecked(byId("optControls"), controls);
    if (kui::examples::controlChecked(byId("optLoop")) != media->loop()) kui::examples::setControlChecked(byId("optLoop"), media->loop());
    if (kui::examples::controlChecked(byId("optMuted")) != media->muted()) kui::examples::setControlChecked(byId("optMuted"), media->muted());
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Media Controls",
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

    // 元素派发的事件：全部挂在 <video> 上；监听器里读到的就是事件发生时元素的状态。
    auto* video = byId("media");
    video->addEventListener("durationchange", [](kui::Event&) { logEvent("durationchange", "duration " + fixed(safeDuration(), 1) + " s"); });
    video->addEventListener("loadedmetadata", [](kui::Event&) { logEvent("loadedmetadata", "duration " + fixed(safeDuration(), 1) + " s"); });
    video->addEventListener("loadeddata", [](kui::Event&) { logEvent("loadeddata", "readyState " + std::to_string(static_cast<int>(g.media->readyState()))); });
    video->addEventListener("play", [](kui::Event&) { logEvent("play", "at " + fixed(g.media->currentTime(), 1) + " s"); });
    video->addEventListener("pause", [](kui::Event&) { logEvent("pause", "at " + fixed(g.media->currentTime(), 1) + " s"); });
    video->addEventListener("ended", [](kui::Event&) { logEvent("ended", "at " + fixed(g.media->currentTime(), 1) + " s"); });
    video->addEventListener("volumechange", [](kui::Event&) {
        logEvent("volumechange", "volume " + fixed(g.media->volume(), 2) + " · muted " + (g.media->muted() ? "yes" : "no"));
    });
    video->addEventListener("error", [](kui::Event&) { logEvent("error", "code " + std::to_string(static_cast<int>(g.media->errorCode()))); });
    video->addEventListener("timeupdate", [](kui::Event&) {
        ++g.timeupdates;
        renderCounts();
    });

    if (!g.media->isMediaAvailable()) setText("summary", "Media plugin is unavailable. Deploy kui_media_video next to the executable.");
    else render();

    byId("optControls")->addEventListener("change", [](kui::Event&) {
        g.media->setControls(kui::examples::controlChecked(byId("optControls")));
        render();
    });
    byId("optLoop")->addEventListener("change", [](kui::Event&) {
        g.media->setLoop(kui::examples::controlChecked(byId("optLoop")));
        render();
    });
    byId("optMuted")->addEventListener("change", [](kui::Event&) {
        g.media->setMuted(kui::examples::controlChecked(byId("optMuted")));
        render();
    });
    byId("breakBtn")->addEventListener("click", [](kui::Event&) {
        g.media->setSrc("missing.mp4");
        render();
    });
    byId("restoreBtn")->addEventListener("click", [](kui::Event&) {
        g.media->setSrc("clip.mp4");
        render();
    });
    byId("reloadBtn")->addEventListener("click", [](kui::Event&) {
        g.media->load();
        render();
    });
    byId("clearBtn")->addEventListener("click", [](kui::Event&) {
        g.lines.clear();
        g.seq = 0;
        g.timeupdates = 0;
        renderLog();
        renderCounts();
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
