// API 巡览：游戏音频、媒体元素与 Lottie（examples/api_tours/media_lottie）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/media_lottie/。
// 启动时宿主驱动文档的 AudioManager（按路径播放到分组、逐句柄的音量 / 声像 / 音高 / 暂停 / 跳转、分组音量与静音、全部暂停 / 全部停止、
// 预载 / 卸载、计数）、一个 <audio> 与一个 <video> 元素（src、load、loop / autoplay / muted / volume、跳转、播放 / 暂停、网络与就绪状态、
// MediaError）与一个 <lottie-player>（状态、原始尺寸、速度、循环、暂停、跳转、停止），每个调用都与读回的状态核对。要等帧跑起来的结果在
// 定时器里读，最后 #tour-result 是「PASS n/n」。没有音频设备也成立（KUI_MEDIA_NO_DEVICE=1）：检查只读状态，不听声音。
//
// 素材是页面旁的 sample.mp3（26 秒）、sample.mp4（13.3 秒）、pulse.json（200×200），随页面部署到 assets/api_tours/media_lottie/；
// 宿主用文档的 basePath()（页面所在目录，引擎解析页面里相对路径用的同一个目录）拼出完整路径，各语言相同。
//
// 这份源码同时编成原生 C++（kui_api_media_lottie）与 C++ Wrapper（kui_cpp_api_media_lottie）。Wrapper 的 Element 带原生同名的媒体 / Lottie
// 成员（play / pause / load / currentTime / duration / volume / muted / paused / loop / readyState / errorCode …），所以媒体元素的调用两边写法相同；
// 不同的在本文件的 Media / Lottie 小节写明（Lottie 的速度与循环原生是元素属性 speed / loop，与 C ABI kui_lottie_set_speed / _set_loop 同一做法）。
// 只有 Wrapper 有的：错误码。分组音量 2.0 / 分组 7、Lottie 速度 -1 应得 KUI_ERR_INVALID_ARG（原生 API 不报错误码，这几次越界调用原生侧不做，
// 检查只核两边都有的读回部分）；audio.seek-args（seek(-1) 应得 KUI_ERR_INVALID_ARG）原生侧整条 skip，用例不单独断言它。
#include <kui/kui.h>

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string>

#ifndef KUI_CPP_WRAPPER
#include <kui/dom/html_lottie_element.h>
#include <kui/media/audio_manager.h>
#include <kui/media/html_media_element.h>
#endif

#include "../../native/common/tour_runtime.h"

namespace {

using kui::tour::check;
using kui::tour::kHasStatusCodes;
using kui::tour::kStatusInvalidArg;
using kui::tour::kStatusNotSupported;
using kui::tour::kStatusOk;
using kui::tour::runGroup;
using kui::tour::statusOf;

constexpr const char* kEntryId = "api_tours/media_lottie";

kui::Document* g_doc = nullptr;

std::string fmt(const char* format, ...) {
    char buffer[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(buffer, sizeof buffer, format, args);
    va_end(args);
    return buffer;
}

// ---- 媒体元素与 Lottie：两边的类型 -----------------------------------------------------------------------
// Wrapper 只有 Element（媒体 / Lottie 成员都在它上面）；原生是 HTMLMediaElement / HTMLLottieElement 子类。

#ifdef KUI_CPP_WRAPPER
using Media = kui::Element;
using Lottie = kui::Element;
#else
using Media = kui::HTMLMediaElement;
using Lottie = kui::HTMLLottieElement;
#endif

Media* asMedia(kui::Element* element) {
#ifdef KUI_CPP_WRAPPER
    return element;
#else
    return dynamic_cast<kui::HTMLMediaElement*>(element);
#endif
}

Lottie* asLottie(kui::Element* element) {
#ifdef KUI_CPP_WRAPPER
    return element;
#else
    return dynamic_cast<kui::HTMLLottieElement*>(element);
#endif
}

// 这个元素是不是媒体元素 / Lottie：Wrapper 问 C ABI（不是时访问器返回 KUI_ERR_NOT_SUPPORTED）；原生看类（等价语义）。
int mediaAccessStatus(kui::Element* element) {
#ifdef KUI_CPP_WRAPPER
    return statusOf([element] { (void)element->mediaPaused(); });
#else
    return dynamic_cast<kui::HTMLMediaElement*>(element) ? kStatusOk : kStatusNotSupported;
#endif
}

int lottieAccessStatus(kui::Element* element) {
#ifdef KUI_CPP_WRAPPER
    return statusOf([element] { (void)element->lottieState(); });
#else
    return dynamic_cast<kui::HTMLLottieElement*>(element) ? kStatusOk : kStatusNotSupported;
#endif
}

// Lottie 的状态读数（C ABI 的 KuiCLottieState）：loadState 0 Idle、1 Loading、2 Complete、3 Error。
constexpr int kLottieComplete = 2;

struct LottieState {
    int playing = 0;
    int looping = 0;
    float speed = 0;
    double position = 0;
    int loadState = 0;
};

LottieState lottieState(Lottie* lottie) {
    LottieState out;
#ifdef KUI_CPP_WRAPPER
    try {
        const KuiCLottieState state = lottie->lottieState();
        out = {state.playing, state.looping, state.speed, state.position, static_cast<int>(state.load_state)};
    } catch (const kui::Error&) {
    }
#else
    out.playing = lottie->isPlaying() ? 1 : 0;
    out.looping = lottie->loop() ? 1 : 0;
    out.speed = lottie->speed();
    out.position = lottie->currentPosition();
    out.loadState = static_cast<int>(lottie->loadState());
#endif
    return out;
}

// 速度与循环：Wrapper lottieSetSpeed / lottieSetLoop；原生写元素属性 speed / loop（与 C ABI 同一做法）。
void setLottieSpeed(Lottie* lottie, float speed) {
#ifdef KUI_CPP_WRAPPER
    lottie->lottieSetSpeed(speed);
#else
    lottie->setAttribute("speed", fmt("%g", static_cast<double>(speed)));
#endif
}

void setLottieLoop(Lottie* lottie, bool loop) {
#ifdef KUI_CPP_WRAPPER
    lottie->lottieSetLoop(loop);
#else
    if (loop) lottie->setAttribute("loop", "");
    else lottie->removeAttribute("loop");
#endif
}

void setLottieSrc(Lottie* lottie, const std::string& src) {
#ifdef KUI_CPP_WRAPPER
    lottie->lottieSetSrc(src);
#else
    lottie->setSrc(src);
#endif
}

kui::Size lottieNaturalSize(Lottie* lottie) {
    return kui::Size{static_cast<float>(lottie->naturalWidth()), static_cast<float>(lottie->naturalHeight())};
}

// 媒体读数：Wrapper 的调用失败会抛（原生不会），失败按 -1 记（与 C 版的初值相同）。
double mediaTime(Media* media) {
    try {
        return media->currentTime();
    } catch (const std::exception&) {
        return -1;
    }
}

int mediaPaused(Media* media) {
    try {
        return media->paused() ? 1 : 0;
    } catch (const std::exception&) {
        return -1;
    }
}

int readyState(Media* media) { return static_cast<int>(media->readyState()); }
int networkState(Media* media) { return static_cast<int>(media->networkState()); }
int errorCode(Media* media) { return static_cast<int>(media->errorCode()); }

// ---- 路径：页面旁的素材 ------------------------------------------------------------------------------------

std::string g_mp3;
std::string g_mp4;
std::string g_lottie;
std::string g_missing;

void findPaths() {
    std::string dir = g_doc->basePath();
    if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') dir += '/';
    g_mp3 = dir + "sample.mp3";
    g_mp4 = dir + "sample.mp4";
    g_lottie = dir + "pulse.json";
    g_missing = dir + "no_such_sound.mp3";
}

// ---- 小工具 ------------------------------------------------------------------------------------------

kui::AudioManager& audio() { return g_doc->audioManager(); }

bool nearF(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

void setText(const char* id, const std::string& text) {
    if (kui::Element* element = g_doc->getElementById(id)) element->setTextContent(text);
}

const char* groupName(kui::AudioGroup group) {
    switch (group) {
        case kui::AudioGroup::Master: return "master";
        case kui::AudioGroup::Music: return "music";
        case kui::AudioGroup::SFX: return "sfx";
        default: return "ui";
    }
}

kui::PlayOptions playOptions(kui::AudioGroup group, float volume, float pan, float pitch, bool loop) {
    kui::PlayOptions options;
    options.group = group;
    options.volume = volume;
    options.pan = pan;
    options.pitch = pitch;
    options.loop = loop;
    return options;
}

// ---- 游戏音频：可用性、一个循环的音乐、音效、分组、实例池 ----------------------------------------------------

bool g_audioAvailable = false;
kui::SoundHandle g_music = 0;  // 按钮驱动的那个循环音乐句柄
const double kMusicSeekTo = 1.5;

void checkAudioGroups() {
    // 分组音量 / 静音存在管理器里，有没有设备都成立。
    audio().setGroupVolume(kui::AudioGroup::Music, 0.4f);
    audio().setGroupMuted(kui::AudioGroup::Music, true);
    const float volume = audio().groupVolume(kui::AudioGroup::Music);
    const bool muted = audio().isGroupMuted(kui::AudioGroup::Music);
    // kui_c.h：音量 2.0 与分组 7 越界，应得 KUI_ERR_INVALID_ARG。原生 API 不报错误码（越界值会被夹住或越界访问），这两次调用原生侧不做。
    int badVolume = kStatusInvalidArg, badGroup = kStatusInvalidArg;
    if (kHasStatusCodes) {
        badVolume = statusOf([] { audio().setGroupVolume(kui::AudioGroup::Music, 2.0f); });
        badGroup = statusOf([] { (void)audio().groupVolume(static_cast<kui::AudioGroup>(7)); });
    }
    audio().setGroupMuted(kui::AudioGroup::Music, false);
    audio().setGroupVolume(kui::AudioGroup::Music, 1.0f);
    const float restored = audio().groupVolume(kui::AudioGroup::Music);
    const bool restoredMuted = audio().isGroupMuted(kui::AudioGroup::Music);
    check("audio.set_group", nearF(volume, 0.4, 0.001) && muted && badVolume == kStatusInvalidArg &&
              badGroup == kStatusInvalidArg && nearF(restored, 1.0, 0.001) && !restoredMuted,
          fmt("music 0.4/muted -> %.2f/%d, volume 2 status %d, group 7 status %d%s, restored %.2f/%d", volume, muted,
              badVolume, badGroup, kHasStatusCodes ? "" : " (native: not tried)", restored, restoredMuted));
}

void checkAudioUnavailable() {
    const kui::SoundHandle handle = audio().play(g_mp3, playOptions(kui::AudioGroup::SFX, 1.0f, 0.0f, 1.0f, false));
    const kui::u32 loaded = audio().preload(g_mp3, 2);
    check("audio.play-unavailable", handle == 0 && loaded == 0, fmt("play handle %u, preload loaded %u", handle, loaded));
}

void checkAudioHandles() {
    const kui::u32 loaded = audio().preload(g_mp3, 2);
    const kui::u32 pooled = audio().pooledCount();
    check("audio.preload", loaded == 2 && pooled >= 2, fmt("loaded %u pooled %u", loaded, pooled));

    g_music = audio().play(g_mp3, playOptions(kui::AudioGroup::Music, 0.5f, -0.5f, 1.25f, true));
    kui::SoundInfo info = audio().info(g_music);
    check("audio.play", g_music != 0 && info.handle == g_music && info.group == kui::AudioGroup::Music &&
              nearF(info.volume, 0.5, 0.001) && nearF(info.pan, -0.5, 0.001) && nearF(info.pitch, 1.25, 0.001) &&
              info.looping && info.playing && info.path == g_mp3,
          fmt("handle %u group %s vol %.2f pan %.2f pitch %.2f loop %d playing %d", g_music, groupName(info.group),
              info.volume, info.pan, info.pitch, info.looping, info.playing));

    audio().setVolume(g_music, 0.3f);
    audio().setPan(g_music, 0.7f);
    audio().setPitch(g_music, 0.8f);
    info = audio().info(g_music);
    check("audio.set_volume_pan_pitch",
          nearF(info.volume, 0.3, 0.001) && nearF(info.pan, 0.7, 0.001) && nearF(info.pitch, 0.8, 0.001),
          fmt("vol %.2f pan %.2f pitch %.2f", info.volume, info.pan, info.pitch));

    audio().pause(g_music);
    const bool pausedPlaying = audio().isPlaying(g_music);
    audio().resume(g_music);
    const bool resumedPlaying = audio().isPlaying(g_music);
    check("audio.set_paused", !pausedPlaying && resumedPlaying,
          fmt("playing while paused %d, after resume %d", pausedPlaying, resumedPlaying));

    // kui_c.h：seek(-1) 应得 KUI_ERR_INVALID_ARG。只有 Wrapper 报错误码；原生没有对应（不报错），整条 skip。
    if (kHasStatusCodes) {
        const int status = statusOf([] { audio().seek(g_music, kMusicSeekTo); });
        const int bad = statusOf([] { audio().seek(g_music, -1.0); });
        check("audio.seek-args", status == kStatusOk && bad == kStatusInvalidArg,
              fmt("seek status %d, seek(-1) status %d", status, bad));
    } else {
        audio().seek(g_music, kMusicSeekTo);
        kui::tour::skip("audio.seek-args", "the native API reports no status codes (seek(-1) has no error to check)");
    }

    const kui::SoundHandle missing = audio().play(g_missing);
    check("audio.play-missing-file", missing == 0, fmt("handle %u", missing));
}

kui::SoundHandle g_sfx[2];

void checkAudioBulk() {
    const kui::PlayOptions sfx = playOptions(kui::AudioGroup::SFX, 0.2f, 0.0f, 1.0f, false);
    g_sfx[0] = audio().play(g_mp3, sfx);
    g_sfx[1] = audio().play(g_mp3, sfx);
    kui::u32 musicActive = audio().activeCount(kui::AudioGroup::Music);
    kui::u32 sfxActive = audio().activeCount(kui::AudioGroup::SFX);
    const kui::u32 allActive = audio().activeCount();
    check("audio.get_counts", musicActive == 1 && sfxActive == 2 && allActive == 3,
          fmt("music %u sfx %u all %u", musicActive, sfxActive, allActive));

    audio().pauseAll(kui::AudioGroup::Music);
    const bool pausedPlaying = audio().isPlaying(g_music);
    const bool sfxPlaying = audio().isPlaying(g_sfx[0]);
    audio().resumeAll();
    const bool resumedPlaying = audio().isPlaying(g_music);
    check("audio.set_all_paused", !pausedPlaying && sfxPlaying && resumedPlaying,
          fmt("music while group paused %d, sfx %d, music after resume all %d", pausedPlaying, sfxPlaying,
              resumedPlaying));

    audio().stopAll(kui::AudioGroup::SFX);
    sfxActive = audio().activeCount(kui::AudioGroup::SFX);
    musicActive = audio().activeCount(kui::AudioGroup::Music);
    check("audio.stop_all", sfxActive == 0 && musicActive == 1, fmt("sfx %u music %u", sfxActive, musicActive));
}

// 帧跑过之后：跳转生效、位置在走；然后停止并卸载。
void checkAudioLate() {
    kui::SoundInfo info = audio().info(g_music);
    check("audio.get_info-time", info.duration > 1.0 && info.currentTime > kMusicSeekTo - 0.05,
          fmt("duration %.2f current %.2f (seeked to %.2f)", info.duration, info.currentTime, kMusicSeekTo));

    const kui::SoundHandle stopped = g_music;
    audio().stop(g_music);
    info = audio().info(stopped);
    const kui::u32 musicActive = audio().activeCount(kui::AudioGroup::Music);
    check("audio.stop", (info.handle == 0 || !info.playing) && musicActive == 0,
          fmt("info handle %u playing %d, music active %u", info.handle, info.playing, musicActive));
    const int status = statusOf([] { audio().stop(987654u); });
    check("audio.stop-unknown", status == kStatusOk, fmt("status %d", status));

    const kui::u32 pooledBefore = audio().pooledCount();
    audio().unload(g_mp3);
    const kui::u32 pooledAfter = audio().pooledCount();
    audio().unloadAll();
    check("audio.unload", pooledBefore > 0 && pooledAfter == 0 && audio().pooledCount() == 0,
          fmt("pooled %u -> %u after unload(path), %u after unloadAll()", pooledBefore, pooledAfter, audio().pooledCount()));
    g_music = 0;
}

void checkAudio() {
    bool available = false;
    const int status = statusOf([&] { available = audio().isAvailable(); });
    g_audioAvailable = status == kStatusOk && available;
    // 如实记录：KUI_MEDIA_NO_DEVICE=1 时插件以无设备模式运行。
    check("audio.is_available", status == kStatusOk, fmt("status %d available %d", status, available));
    setText("au-avail", fmt("available=%d", status == kStatusOk ? (available ? 1 : 0) : -1));
    checkAudioGroups();
    if (!g_audioAvailable) {
        checkAudioUnavailable();
        return;
    }
    checkAudioHandles();
    checkAudioBulk();
}

// ---- 媒体元素：标志、音量、静音、src / load、跳转、播放 / 暂停 -------------------------------------------------

Media* g_aud = nullptr;
Media* g_vid = nullptr;

void checkMediaSetup(const std::string& name, Media* media, const std::string& src) {
    int state = networkState(media);
    check(name + ".network_state-empty", state == 0, fmt("networkState %d before src (expected 0 NETWORK_EMPTY)", state));

    media->setLoop(true);
    media->setAutoplay(false);
    const bool loop = media->loop(), autoplay = media->autoplay(), ended = media->ended();
    check(name + ".playback_flags", loop && !autoplay && !ended, fmt("loop %d autoplay %d ended %d", loop, autoplay, ended));

    media->setMuted(true);
    const bool mutedOn = media->muted();
    media->setMuted(false);
    const bool mutedOff = media->muted();
    media->setVolume(0.4f);
    const float volume = media->volume();
    check(name + ".muted_volume", mutedOn && !mutedOff && nearF(volume, 0.4, 0.001),
          fmt("muted on %d off %d, volume %.2f", mutedOn, mutedOff, volume));

    const bool available = media->isMediaAvailable();
    media->setSrc(src);
    const int status = statusOf([media] { media->load(); });
    state = networkState(media);
    check(name + ".load", status == kStatusOk && state == 2 && mediaPaused(media) == 1 && mediaTime(media) == 0.0,
          fmt("status %d networkState %d (expected 2 LOADING) paused %d available %d", status, state, mediaPaused(media),
              available));
}

void checkMediaNotMedia() {
    kui::Element* plain = g_doc->getElementById("plain");
    const int mediaStatus = plain ? mediaAccessStatus(plain) : kui::tour::kStatusNotFound;
    const int lottieStatus = plain ? lottieAccessStatus(plain) : kui::tour::kStatusNotFound;
    check("media.not_media_element", mediaStatus == kStatusNotSupported && lottieStatus == kStatusNotSupported,
          fmt("media accessor status %d, lottie accessor status %d", mediaStatus, lottieStatus));
}

// load() 一秒之后：不用播放就有元数据（HTML load()）。
void checkMediaMetadata(const std::string& name, Media* media) {
    const double duration = media->duration();
    const int ready = readyState(media);
    check(name + ".metadata-before-play", duration > 0 && ready >= 1,
          fmt("duration %.2f readyState %d a second after load()", duration, ready));
}

// HTMLMediaElement.error（MediaError）：好的装载之后为 null；经 play() 读一个不存在的文件是 code 4（MEDIA_ERR_SRC_NOT_SUPPORTED，浏览器对
// 初次装载失败报的就是它），带诊断文字、networkState 3；load() 再把它清掉。失败的是一个游离的 <audio>，面板里的元素不受影响。
void checkMediaError() {
    Media* aud = g_aud;
    int code = errorCode(aud);
    std::string message = aud->errorMessage();
    check("media.error-null-after-load", code == 0 && message.empty(),
          fmt("error code %d message '%s' after a good load (expected 0 / empty)", code, message.c_str()));

    const bool available = aud->isMediaAvailable();
    auto probeElement = g_doc->createElement("audio");
    Media* probe = probeElement ? asMedia(&*probeElement) : nullptr;
    if (!available || !probe) {
        check("media.error-after-failed-load", !available, fmt("no media plugin or no probe element (available %d)", available));
        check("media.error-cleared-by-load", !available, fmt("no media plugin or no probe element (available %d)", available));
        return;
    }
    probe->setSrc(g_missing);
    probe->play();  // 还没有元数据：play() 自己去取资源，文件不存在
    code = errorCode(probe);
    const int network = networkState(probe);
    message = probe->errorMessage();
    check("media.error-after-failed-load", code == 4 && network == 3 && message.rfind("MEDIA_ELEMENT_ERROR: Format error", 0) == 0,
          fmt("code %d (expected 4 SRC_NOT_SUPPORTED) networkState %d (expected 3) message '%s'", code, network,
              message.c_str()));
    probe->load();
    code = errorCode(probe);
    message = probe->errorMessage();
    check("media.error-cleared-by-load", code == 0 && message.empty(),
          fmt("after load(): code %d message '%s' (expected 0 / empty)", code, message.c_str()));
}

// 播放会装载文件：时长、网络 / 就绪状态；然后边播边跳转。
void checkMediaPlay(const std::string& name, Media* media, double seekTo) {
    media->play();
    const double duration = media->duration();
    const int network = networkState(media);
    const int ready = readyState(media);
    check(name + ".play", mediaPaused(media) == 0 && duration > seekTo + 1.0 && network == 1 && ready >= 1,
          fmt("paused %d duration %.2f networkState %d readyState %d", mediaPaused(media), duration, network, ready));

    media->setCurrentTime(seekTo);
    const double afterSeek = mediaTime(media);
    check(name + ".set_current_time", nearF(afterSeek, seekTo, 0.3),
          fmt("currentTime %.2f right after seek to %.2f", afterSeek, seekTo));
}

// 跳转一阵之后：从那里接着播；暂停后停住。slack 是超过目标多少仍算对：时钟跟着真实时间走（无设备插件按单调时钟推进虚拟设备），
// 位置是目标加上约一秒的播放；跳转之前的位置（从 0 播了一秒）远低于目标。
void checkMediaPlaying(const std::string& name, Media* media, double seekTo, double slack) {
    const double now = mediaTime(media);
    check(name + ".current_time-after-seek", now >= seekTo && now < seekTo + slack,
          fmt("currentTime %.2f, seeked to %.2f", now, seekTo));
    media->pause();
    const int paused = mediaPaused(media);
    check(name + ".pause", paused == 1 && mediaTime(media) > 0, fmt("paused %d currentTime %.2f", paused, mediaTime(media)));
}

// ---- Lottie：装载、状态、速度 / 循环、暂停 / 跳转 / 停止 ---------------------------------------------------

Lottie* g_lot = nullptr;
double g_lottieMark = 0;

void checkLottieLoaded() {
    const LottieState state = lottieState(g_lot);
    const kui::Size size = lottieNaturalSize(g_lot);
    check("lottie.get_state-loaded", state.loadState == kLottieComplete && state.playing && nearF(state.speed, 1.0, 0.001),
          fmt("load %d playing %d speed %.2f", state.loadState, state.playing, state.speed));
    check("lottie.get_natural_size", nearF(size.width, 200, 0.5) && nearF(size.height, 200, 0.5),
          fmt("%.0fx%.0f (pulse.json is 200x200)", size.width, size.height));
    g_lottieMark = state.position;
}

void checkLottieControls() {
    const LottieState state = lottieState(g_lot);
    check("lottie.position-advances", state.position != g_lottieMark,
          fmt("position %.3f then %.3f", g_lottieMark, state.position));

    setLottieSpeed(g_lot, 2.0f);
    LottieState after = lottieState(g_lot);
    // kui_c.h：速度 -1 应得 KUI_ERR_INVALID_ARG；原生不报错误码，这次越界调用原生侧不做（只核读回的速度）。
    int bad = kStatusInvalidArg;
    if (kHasStatusCodes) bad = statusOf([] { setLottieSpeed(g_lot, -1.0f); });
    check("lottie.set_speed", nearF(after.speed, 2.0, 0.001) && bad == kStatusInvalidArg,
          fmt("speed %.2f, speed -1 status %d%s", after.speed, bad, kHasStatusCodes ? "" : " (native: not tried)"));
    setLottieSpeed(g_lot, 1.0f);

    setLottieLoop(g_lot, false);
    const int off = lottieState(g_lot).looping;
    setLottieLoop(g_lot, true);
    after = lottieState(g_lot);
    check("lottie.set_loop", off == 0 && after.looping == 1, fmt("loop off %d, on %d", off, after.looping));

    g_lot->pause();
    g_lot->seek(0.5);
    after = lottieState(g_lot);
    check("lottie.pause_seek", !after.playing && nearF(after.position, 0.5, 0.02),
          fmt("playing %d position %.3f", after.playing, after.position));
}

void checkLottieHeld() {
    const LottieState state = lottieState(g_lot);
    check("lottie.paused-holds", !state.playing && nearF(state.position, 0.5, 0.02),
          fmt("playing %d position %.3f after a while", state.playing, state.position));
    g_lot->stop();
    const LottieState stopped = lottieState(g_lot);
    check("lottie.stop", !stopped.playing && nearF(stopped.position, 0.0, 0.001),
          fmt("playing %d position %.3f", stopped.playing, stopped.position));
    g_lot->play();  // 给面板留着播放
}

// ---- 分阶段：立刻能核的先核，要等帧的进定时器 ------------------------------------------------------------

const double kAudioSeek = 15.0;  // 离一秒后的播放位置很远（sample.mp3 长 26 秒）
const double kVideoSeek = 5.0;   // sample.mp4 长 13.3 秒

void phaseThree() {
    runGroup("audio", [] { checkMediaPlaying("audio", g_aud, kAudioSeek, 5.0); });
    runGroup("video", [] { checkMediaPlaying("video", g_vid, kVideoSeek, 5.0); });
    runGroup("lottie", checkLottieHeld);
    if (g_audioAvailable) runGroup("audio", checkAudioLate);
    kui::tour::finish();
}

void phaseTwo() {
    runGroup("audio", [] { checkMediaMetadata("audio", g_aud); });
    runGroup("video", [] { checkMediaMetadata("video", g_vid); });
    runGroup("media", checkMediaError);
    runGroup("audio", [] { checkMediaPlay("audio", g_aud, kAudioSeek); });
    runGroup("video", [] { checkMediaPlay("video", g_vid, kVideoSeek); });
    runGroup("lottie", checkLottieControls);
    kui::Platform::setTimeout([] { phaseThree(); }, 700);
}

void phaseOne() {
    runGroup("lottie", checkLottieLoaded);
    kui::Platform::setTimeout([] { phaseTwo(); }, 900);
}

// ---- 面板按钮 ------------------------------------------------------------------------------------------

bool g_auPaused = false, g_auQuiet = false, g_auRight = false, g_auFast = false;
bool g_auAllPaused = false, g_auMuted = false;

void reportAudio() {
    const kui::SoundInfo info = audio().info(g_music);
    if (g_music != 0 && info.handle == g_music) {
        setText("au-out", fmt("music #%u playing=%d vol=%.2f pan=%.2f pitch=%.2f loop=%d t=%.1f/%.1f", g_music, info.playing,
                              info.volume, info.pan, info.pitch, info.looping, info.currentTime, info.duration));
    } else {
        setText("au-out", fmt("music: none (handle %u)", g_music));
    }
    setText("au-counts", fmt("active=%u sfx=%u pooled=%u music-group=%.1f%s", audio().activeCount(),
                             audio().activeCount(kui::AudioGroup::SFX), audio().pooledCount(),
                             audio().groupVolume(kui::AudioGroup::Music),
                             audio().isGroupMuted(kui::AudioGroup::Music) ? " muted" : ""));
}

void onAuPlay() {
    audio().stop(g_music);
    g_music = audio().play(g_mp3, playOptions(kui::AudioGroup::Music, 1.0f, 0.0f, 1.0f, true));
    g_auPaused = g_auQuiet = g_auRight = g_auFast = false;
    reportAudio();
}

void onAuPause() {
    g_auPaused = !g_auPaused;
    if (g_auPaused) audio().pause(g_music);
    else audio().resume(g_music);
    reportAudio();
}

void onAuVolume() {
    g_auQuiet = !g_auQuiet;
    audio().setVolume(g_music, g_auQuiet ? 0.3f : 1.0f);
    reportAudio();
}

void onAuPan() {
    g_auRight = !g_auRight;
    audio().setPan(g_music, g_auRight ? 1.0f : -1.0f);
    reportAudio();
}

void onAuPitch() {
    g_auFast = !g_auFast;
    audio().setPitch(g_music, g_auFast ? 1.5f : 1.0f);
    reportAudio();
}

void onAuSeek() {
    audio().seek(g_music, 2.0);
    reportAudio();
}

void onAuStop() {
    audio().stop(g_music);
    reportAudio();
}

void onAuSfx() {
    const kui::PlayOptions sfx = playOptions(kui::AudioGroup::SFX, 0.3f, 0.0f, 1.0f, false);
    audio().play(g_mp3, sfx);
    audio().play(g_mp3, sfx);
    reportAudio();
}

void onAuStopSfx() {
    audio().stopAll(kui::AudioGroup::SFX);
    reportAudio();
}

void onAuPauseAll() {
    g_auAllPaused = !g_auAllPaused;
    if (g_auAllPaused) audio().pauseAll();
    else audio().resumeAll();
    reportAudio();
}

void onAuMute() {
    g_auMuted = !g_auMuted;
    audio().setGroupVolume(kui::AudioGroup::Music, g_auMuted ? 0.5f : 1.0f);
    audio().setGroupMuted(kui::AudioGroup::Music, g_auMuted);
    reportAudio();
}

void onAuPreload() {
    audio().preload(g_mp3, 3);
    reportAudio();
}

void onAuUnload() {
    audio().unloadAll();
    reportAudio();
}

void reportLottie() {
    const LottieState state = lottieState(g_lot);
    setText("lot-out", fmt("playing=%d loop=%d speed=%.1f position=%.2f load=%d", state.playing, state.looping, state.speed,
                           state.position, state.loadState));
}

bool g_lotFast = false;

void onLotPlay() { g_lot->play(); reportLottie(); }
void onLotPause() { g_lot->pause(); reportLottie(); }
void onLotSeek0() { g_lot->seek(0.0); reportLottie(); }
void onLotSeek50() { g_lot->seek(0.5); reportLottie(); }
void onLotStop() { g_lot->stop(); reportLottie(); }

void onLotSpeed() {
    g_lotFast = !g_lotFast;
    setLottieSpeed(g_lot, g_lotFast ? 2.0f : 1.0f);
    reportLottie();
}

void onLotLoop() {
    setLottieLoop(g_lot, !lottieState(g_lot).looping);
    reportLottie();
}

void reportMedia(const char* id, Media* media) {
    setText(id, fmt("paused=%d t=%.1f/%.1f muted=%d vol=%.1f loop=%d autoplay=%d ended=%d net=%d ready=%d", mediaPaused(media),
                    mediaTime(media), media->duration(), media->muted(), media->volume(), media->loop(), media->autoplay(),
                    media->ended(), networkState(media), readyState(media)));
}

void onAudPlay() { g_aud->play(); reportMedia("aud-out", g_aud); }
void onAudPause() { g_aud->pause(); reportMedia("aud-out", g_aud); }
void onAudSeek() { g_aud->setCurrentTime(3.0); reportMedia("aud-out", g_aud); }
void onAudMute() { g_aud->setMuted(!g_aud->muted()); reportMedia("aud-out", g_aud); }
void onAudLoop() { g_aud->setLoop(!g_aud->loop()); reportMedia("aud-out", g_aud); }
void onAudLoad() { g_aud->load(); reportMedia("aud-out", g_aud); }
void onVidPlay() { g_vid->play(); reportMedia("vid-out", g_vid); }
void onVidPause() { g_vid->pause(); reportMedia("vid-out", g_vid); }
void onVidSeek() { g_vid->setCurrentTime(1.0); reportMedia("vid-out", g_vid); }

bool g_vidControls = false;

void onVidControls() {
    g_vidControls = !g_vidControls;
    g_vid->setControls(g_vidControls);
    reportMedia("vid-out", g_vid);
}

void onVidAutoplay() {
    g_vid->setAutoplay(!g_vid->autoplay());
    reportMedia("vid-out", g_vid);
}

// 点 #id 运行 handler（按钮不存在记一条失败的检查；Wrapper 的调用抛错只打到 stderr）。
void onClick(const char* id, void (*handler)()) {
    kui::Element* button = g_doc->getElementById(id);
    if (!button) {
        check(std::string("ui.") + id, false, "button missing");
        return;
    }
    button->addEventListener("click", [handler, id](kui::Event&) {
        try {
            handler();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "%s: %s\n", id, error.what());
        }
    });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — audio, media elements & Lottie",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);
    findPaths();
    // 元素指针在文档生命期内一直有效。
    g_aud = asMedia(g_doc->getElementById("aud"));
    g_vid = asMedia(g_doc->getElementById("vid"));
    g_lot = asLottie(g_doc->getElementById("lot"));
    if (!g_aud || !g_vid || !g_lot) {
        check("page.elements", false, "missing #aud / #vid / #lot (or not media / Lottie elements)");
        kui::tour::finish();
        return kui::Platform::run();
    }

    setLottieSrc(g_lot, g_lottie);
    setLottieLoop(g_lot, true);
    g_lot->play();

    runGroup("audio", checkAudio);
    runGroup("audio", [] { checkMediaSetup("audio", g_aud, g_mp3); });
    runGroup("video", [] { checkMediaSetup("video", g_vid, g_mp4); });
    runGroup("media", checkMediaNotMedia);
    kui::Platform::setTimeout([] { phaseOne(); }, 300);

    onClick("btn-au-play", onAuPlay);
    onClick("btn-au-pause", onAuPause);
    onClick("btn-au-volume", onAuVolume);
    onClick("btn-au-pan", onAuPan);
    onClick("btn-au-pitch", onAuPitch);
    onClick("btn-au-seek", onAuSeek);
    onClick("btn-au-stop", onAuStop);
    onClick("btn-au-sfx", onAuSfx);
    onClick("btn-au-stopsfx", onAuStopSfx);
    onClick("btn-au-pauseall", onAuPauseAll);
    onClick("btn-au-mute", onAuMute);
    onClick("btn-au-preload", onAuPreload);
    onClick("btn-au-unload", onAuUnload);
    onClick("btn-lot-play", onLotPlay);
    onClick("btn-lot-pause", onLotPause);
    onClick("btn-lot-seek0", onLotSeek0);
    onClick("btn-lot-seek50", onLotSeek50);
    onClick("btn-lot-stop", onLotStop);
    onClick("btn-lot-speed", onLotSpeed);
    onClick("btn-lot-loop", onLotLoop);
    onClick("btn-aud-play", onAudPlay);
    onClick("btn-aud-pause", onAudPause);
    onClick("btn-aud-seek", onAudSeek);
    onClick("btn-aud-mute", onAudMute);
    onClick("btn-aud-loop", onAudLoop);
    onClick("btn-aud-load", onAudLoad);
    onClick("btn-vid-play", onVidPlay);
    onClick("btn-vid-pause", onVidPause);
    onClick("btn-vid-seek", onVidSeek);
    onClick("btn-vid-controls", onVidControls);
    onClick("btn-vid-autoplay", onVidAutoplay);
    return kui::Platform::run();
}
