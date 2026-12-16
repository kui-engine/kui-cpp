// Media Player：一个真播放器——播放列表里是真的文件，点哪首播哪首，播完接下一首，可以加、删、调顺序、重复播放。
// 页面（同目录 page.html，各语言共用）只负责样子，没有脚本；页面里一个 <audio> 和一个 <video>，按当前曲目的类型轮流上场
// （纯音频不交给 <video> 播），宿主用元素自己的接口（src / play / pause / currentTime / volume / muted / loop）控制，
// 一个常驻的 200 毫秒定时器把当前元素的真实状态（paused / ended / currentTime / duration / volume / muted / 错误码）读回页面。
// 与 native/media/01～03（单个元素的逐项控件、自带控制条与事件记录）、native/showcase/07_music_player（模拟的播放列表，不出声）的分工：
// 这里是「播放列表 + 真文件」。
// 规则（C / Go / Rust 入口写成同一套）：
// - 开局两首是页面旁的素材 sample_audio.mp3（26 秒）与 sample_video.mp4（8.3 秒），src 写相对名字，由引擎按页面所在目录解析；
//   之后加进来的文件 src 是绝对路径。选中第一首但不自动播放。
// - 类型按扩展名（不分大小写）：mp3 / wav / flac / ogg 是音频，mp4 / webm / mkv / mov 是视频；别的扩展名不加进列表（消息里写跳过了几个）。
// - Add files 用系统的多选打开对话框（初始文件夹是环境变量 KUI_EXAMPLE_START_DIR，没设时由系统决定）；把文件拖进窗口任何地方同样追加。
//   列表原来是空的，加完选中新加的第一首（不自动播放）。
// - 点一行 = 选中并从头播放；Prev / Next 换到上一首 / 下一首并播放（Repeat: All 时首尾相接，否则到头就不可用）；
//   播完（ended）：Repeat: All 接下一首（最后一首接第一首），Off 有下一首就接、没有就停在 Ended；Repeat: One 用元素的 loop，不会 ended（播放中途才切到 One 时引擎没把 loop 推给播放器，ended 照样来，宿主在 ended 里从头再播一次）。
//   选中一首时 setSrc 之后再 setCurrentTime(0)（同一首再选一次 src 没变，不会重新装）。
// - Play / Pause 一个按钮（播完之后再点从头播）；Stop = 暂停并回到 0；进度条 0～1000 对应 0～总时长；音量 0～100（开局 80）与静音分开设，
//   两个元素同时设，显示读当前元素。
// - Remove 删掉当前曲目，当前位置落到原来的下一首（删的是最后一首就落到新的最后一首），选中但不播放；Up / Down 把当前曲目上移 / 下移一位。
// - 打不开的文件（元素派发 error）在列表里标「Can't play」，状态写 Can't play，不自动跳过。
#include <kui/kui.h>
#include <kui/media/html_media_element.h>

#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/media_player";
constexpr int kTickMs = 200;

struct Track {
    std::string name;
    std::string src;
    bool video = false;
    double duration = -1;   // 元数据装好之前未知
    int error = 0;          // 元素报的错误码，0 = 没出错
};

enum class Repeat { Off, All, One };

struct State {
    kui::Document* doc = nullptr;
    kui::HTMLMediaElement* audio = nullptr;
    kui::HTMLMediaElement* video = nullptr;
    std::vector<Track> tracks;
    int current = -1;
    bool pendingPlay = false;   // 选中后要播：元数据装好时再 play() 一次
    Repeat repeat = Repeat::Off;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void setAttr(const char* id, const char* name, const std::string& value) {
    if (auto* element = byId(id)) element->setAttribute(name, value);
}

void setDisabled(const char* id, bool disabled) {
    auto* element = byId(id);
    if (!element) return;
    if (disabled)
        element->setAttribute("disabled", "");
    else
        element->removeAttribute("disabled");
}

std::string escapeHtml(const std::string& text) {
    std::string out;
    for (char c : text) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c;
        }
    }
    return out;
}

// 秒数写成 m:ss（取整数秒）；不是有限数或为负按 0。
std::string formatClock(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0) seconds = 0;
    const int total = static_cast<int>(seconds);
    const int s = total % 60;
    return std::to_string(total / 60) + ":" + (s < 10 ? "0" : "") + std::to_string(s);
}

// 路径的最后一段（'/' 与 '\\' 都算分隔符）。
std::string baseName(const std::string& path) {
    const std::size_t cut = path.find_last_of("/\\");
    return cut == std::string::npos ? path : path.substr(cut + 1);
}

// 扩展名（小写，只折叠 A～Z）：0 = 不支持，1 = 音频，2 = 视频。
int kindOf(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    if (dot == std::string::npos) return 0;
    std::string ext = name.substr(dot + 1);
    for (char& c : ext)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    if (ext == "mp3" || ext == "wav" || ext == "flac" || ext == "ogg") return 1;
    if (ext == "mp4" || ext == "webm" || ext == "mkv" || ext == "mov") return 2;
    return 0;
}

std::string plural(std::size_t n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

kui::HTMLMediaElement* active() {
    return g.current >= 0 && g.tracks[static_cast<std::size_t>(g.current)].video ? g.video : g.audio;
}

double safeDuration(kui::HTMLMediaElement* media) {
    const double d = media->duration();
    return std::isfinite(d) && d > 0 ? d : 0.0;
}

void renderPlaylist() {
    std::string html;
    for (std::size_t i = 0; i < g.tracks.size(); ++i) {
        const Track& track = g.tracks[i];
        std::string cls = "track";
        if (static_cast<int>(i) == g.current) cls += " current";
        if (track.error) cls += " broken";
        const std::string duration = track.error ? "Can't play" : track.duration < 0 ? "--:--" : formatClock(track.duration);
        html += "<div class=\"" + cls + "\" data-index=\"" + std::to_string(i) + "\" role=\"listitem\"><span class=\"t-no\">" +
                std::to_string(i + 1) + "</span><span class=\"t-name\">" + escapeHtml(track.name) + "</span><span class=\"t-kind\">" +
                (track.video ? "Video" : "Audio") + "</span><span class=\"t-dur\">" + duration + "</span></div>";
    }
    if (g.tracks.empty()) html = "<div class=\"empty-list\">No tracks. Add files or drop them here.</div>";
    if (auto* list = byId("tracks")) list->setInnerHTML(html);
    setText("count", plural(g.tracks.size(), "track", "tracks"));

    const int n = static_cast<int>(g.tracks.size());
    const bool wrap = g.repeat == Repeat::All;
    setDisabled("prevBtn", n == 0 || (!wrap && g.current <= 0));
    setDisabled("nextBtn", n == 0 || (!wrap && g.current >= n - 1));
    setDisabled("playBtn", g.current < 0);
    setDisabled("stopBtn", g.current < 0);
    setDisabled("removeBtn", g.current < 0);
    setDisabled("upBtn", g.current <= 0);
    setDisabled("downBtn", g.current < 0 || g.current >= n - 1);

    if (g.current < 0) {
        setAttr("screen", "class", "screen empty");
        setText("screenText", "Add files to start");
        setText("nowName", "No track");
        setText("nowKind", "\xE2\x80\x94");
    } else {
        const Track& track = g.tracks[static_cast<std::size_t>(g.current)];
        setAttr("screen", "class", track.video ? "screen video" : "screen audio");
        setText("screenText", track.name);
        setText("nowName", track.name);
        setText("nowKind", track.video ? "Video" : "Audio");
    }
}

// 走带区的读数：全部读当前元素（不是宿主自己记的状态）。
void renderTransport() {
    kui::HTMLMediaElement* media = active();
    std::string state = "No track";
    if (g.current >= 0) {
        if (g.tracks[static_cast<std::size_t>(g.current)].error)
            state = "Can't play";
        else if (media->ended())
            state = "Ended";
        else
            state = media->paused() ? "Paused" : "Playing";
    }
    setText("state", state);
    setAttr("state", "class", state == "Playing" ? "kx-tag kx-tag-success" : state == "Can't play" ? "kx-tag kx-tag-danger" : "kx-tag");
    const bool playing = state == "Playing";
    setText("playBtn", playing ? "Pause" : "Play");
    const double duration = g.current >= 0 ? safeDuration(media) : 0.0;
    const double position = g.current >= 0 ? media->currentTime() : 0.0;
    setText("time", formatClock(position) + " / " + formatClock(duration));
    const long seek = duration > 0 ? std::lround(std::fmin(position / duration, 1.0) * 1000.0) : 0;
    kui::examples::setControlValue(byId("seek"), std::to_string(seek));
    setText("volumeText", std::to_string(std::lround(media->volume() * 100.0)) + "%");
    setText("muteBtn", media->muted() ? "Unmute" : "Mute");
    setText("repeatBtn", g.repeat == Repeat::Off ? "Repeat: Off" : g.repeat == Repeat::All ? "Repeat: All" : "Repeat: One");
}

void render() {
    renderPlaylist();
    renderTransport();
}

// 选中第 index 首：另一个元素暂停，当前元素换 src（同一首再选一次也从头装）；play 为真时播放。
void select(int index, bool play) {
    g.audio->pause();
    g.video->pause();
    g.current = index;
    g.pendingPlay = false;
    if (index >= 0) {
        Track& track = g.tracks[static_cast<std::size_t>(index)];
        track.error = 0;
        kui::HTMLMediaElement* media = active();
        media->setSrc(track.src);
        media->setCurrentTime(0);   // src 没变（同一首再选一次）时 setSrc 不重新装，位置要自己拨回开头
        if (play) {
            g.pendingPlay = true;
            media->play();
        }
    }
    render();
}

void step(int delta) {
    const int n = static_cast<int>(g.tracks.size());
    if (n == 0) return;
    int next = g.current + delta;
    if (g.repeat == Repeat::All)
        next = (next % n + n) % n;
    else if (next < 0 || next >= n)
        return;
    select(next, true);
}

// 追加文件：只收音频 / 视频扩展名；列表原来是空的就选中新加的第一首。
void addFiles(const std::vector<std::string>& paths) {
    if (paths.empty()) return;
    const bool wasEmpty = g.tracks.empty();
    std::size_t added = 0;
    for (const std::string& path : paths) {
        const int kind = kindOf(baseName(path));
        if (kind == 0) continue;
        g.tracks.push_back({baseName(path), path, kind == 2});
        ++added;
    }
    std::string message = added ? "Added " + plural(added, "file", "files") : std::string("No audio or video files");
    if (added && added < paths.size()) message += " \xC2\xB7 skipped " + std::to_string(paths.size() - added);
    setText("message", message);
    if (wasEmpty && added)
        select(0, false);
    else
        render();
}

// 两个元素各自的事件：只认当前上场的那一个。
void listen(kui::HTMLMediaElement* media) {
    media->addEventListener("loadedmetadata", [media](kui::Event&) {
        if (media != active() || g.current < 0) return;
        g.tracks[static_cast<std::size_t>(g.current)].duration = safeDuration(media);
        if (g.pendingPlay) media->play();
        g.pendingPlay = false;
        render();
    });
    media->addEventListener("error", [media](kui::Event&) {
        if (media != active() || g.current < 0) return;
        g.tracks[static_cast<std::size_t>(g.current)].error = static_cast<int>(media->errorCode());
        g.pendingPlay = false;
        render();
    });
    media->addEventListener("ended", [media](kui::Event&) {
        if (media != active() || g.current < 0) return;
        const int n = static_cast<int>(g.tracks.size());
        if (g.repeat == Repeat::One) {
            // 正常由 loop 原地重播、不会走到这里；播放中途才设的 loop 引擎没推给播放器（只在 play() 时推），这里补一次从头播。
            media->setCurrentTime(0);
            media->play();
        } else if (g.repeat == Repeat::All) {
            select((g.current + 1) % n, true);
        } else if (g.current + 1 < n) {
            select(g.current + 1, true);
        } else {
            renderTransport();
        }
    });
    media->addEventListener("play", [](kui::Event&) { renderTransport(); });
    media->addEventListener("pause", [](kui::Event&) { renderTransport(); });
}

template <typename Fn>
void on(const char* id, const char* event, Fn fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event& e) { fn(e); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Media Player",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.audio = dynamic_cast<kui::HTMLMediaElement*>(doc->getElementById("audio"));
    g.video = dynamic_cast<kui::HTMLMediaElement*>(doc->getElementById("video"));
    if (!g.audio || !g.video) return 4;
    listen(g.audio);
    listen(g.video);
    g.audio->setVolume(0.8f);
    g.video->setVolume(0.8f);

    g.tracks.push_back({"sample_audio.mp3", "sample_audio.mp3", false});
    g.tracks.push_back({"sample_video.mp4", "sample_video.mp4", true});
    select(0, false);

    on("tracks", "click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        const std::string index = target ? target->getAttribute("data-index") : std::string();
        if (!index.empty()) select(std::stoi(index), true);
    });
    on("playBtn", "click", [](kui::Event&) {
        if (g.current < 0) return;
        kui::HTMLMediaElement* media = active();
        if (media->ended()) {
            media->setCurrentTime(0);
            media->play();
        } else if (media->paused()) {
            media->play();
        } else {
            media->pause();
        }
        renderTransport();
    });
    on("stopBtn", "click", [](kui::Event&) {
        if (g.current < 0) return;
        active()->pause();
        active()->setCurrentTime(0);
        renderTransport();
    });
    on("prevBtn", "click", [](kui::Event&) { step(-1); });
    on("nextBtn", "click", [](kui::Event&) { step(1); });
    on("seek", "input", [](kui::Event&) {
        kui::HTMLMediaElement* media = active();
        const double duration = safeDuration(media);
        if (g.current < 0 || duration <= 0) return;
        media->setCurrentTime(std::atof(kui::examples::controlValue(byId("seek")).c_str()) / 1000.0 * duration);
        renderTransport();
    });
    on("volume", "input", [](kui::Event&) {
        const float volume = static_cast<float>(std::atof(kui::examples::controlValue(byId("volume")).c_str()) / 100.0);
        g.audio->setVolume(volume);
        g.video->setVolume(volume);
        renderTransport();
    });
    on("muteBtn", "click", [](kui::Event&) {
        const bool muted = !active()->muted();
        g.audio->setMuted(muted);
        g.video->setMuted(muted);
        renderTransport();
    });
    on("repeatBtn", "click", [](kui::Event&) {
        g.repeat = g.repeat == Repeat::Off ? Repeat::All : g.repeat == Repeat::All ? Repeat::One : Repeat::Off;
        g.audio->setLoop(g.repeat == Repeat::One);
        g.video->setLoop(g.repeat == Repeat::One);
        render();
    });
    on("addBtn", "click", [](kui::Event&) {
        addFiles(kui::Platform::openFilesDialog({"Add audio or video files", kui::examples::environmentValue("KUI_EXAMPLE_START_DIR"),
                                                 {"*.mp3;*.wav;*.flac;*.ogg;*.mp4;*.webm;*.mkv;*.mov"}, true}));
    });
    on("removeBtn", "click", [](kui::Event&) {
        if (g.current < 0) return;
        g.tracks.erase(g.tracks.begin() + g.current);
        const int n = static_cast<int>(g.tracks.size());
        select(n == 0 ? -1 : (g.current < n ? g.current : n - 1), false);
    });
    on("upBtn", "click", [](kui::Event&) {
        if (g.current <= 0) return;
        std::swap(g.tracks[static_cast<std::size_t>(g.current)], g.tracks[static_cast<std::size_t>(g.current - 1)]);
        --g.current;
        render();
    });
    on("downBtn", "click", [](kui::Event&) {
        if (g.current < 0 || g.current + 1 >= static_cast<int>(g.tracks.size())) return;
        std::swap(g.tracks[static_cast<std::size_t>(g.current)], g.tracks[static_cast<std::size_t>(g.current + 1)]);
        ++g.current;
        render();
    });

    // 把文件拖进窗口任何地方：dragenter / dragover 里 preventDefault() 才允许投放；真带了文件才收下。
    auto* root = doc->documentElement();
    root->addEventListener("dragenter", [](kui::Event& e) {
        e.preventDefault();
        setAttr("playlist", "class", "kx-card playlist over");
    });
    root->addEventListener("dragover", [](kui::Event& e) {
        e.preventDefault();
        setAttr("playlist", "class", "kx-card playlist over");
    });
    root->addEventListener("dragleave", [](kui::Event&) { setAttr("playlist", "class", "kx-card playlist"); });
    root->addEventListener("drop", [](kui::Event& e) {
        setAttr("playlist", "class", "kx-card playlist");
        const std::vector<std::string> files = kui::examples::dragFiles(e);
        if (files.empty()) return;
        e.preventDefault();
        addFiles(files);
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    on("themeBtn", "click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    kui::Platform::setInterval([]() { renderTransport(); }, kTickMs);
    return kui::Platform::run();
}
