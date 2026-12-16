# KUI API — audio, media elements & Lottie

API 巡览：宿主驱动文档的游戏音频管理、一个 `<audio>`、一个 `<video>` 与一个 `<lottie-player>`，每个调用都与读回的状态核对（按 C ABI 冻结导出分区逐个调用并自检）。

- **演示的 API**（页面上写的是 C ABI 的名字）：
  - Lottie：`lottie_get_state`、`lottie_get_natural_size`、`lottie_pause`、`lottie_seek`、`lottie_stop`、`lottie_set_speed`、`lottie_set_loop`。
  - `<video>` / `<audio>` 元素：`media_load`、`media_get_paused`、`media_get/set_current_time`、`media_get_duration`、`media_set/get_muted`、`media_set/get_volume`、
    `media_set_loop`、`media_set_autoplay`、`media_set_controls`、`media_get_playback_flags`、`media_get_network_state`、`media_get_ready_state`、`media_is_available`、
    `media_get_error_code / _message`（好的装载之后为空；读不存在的文件是 code 4，`load()` 再清掉）。
  - 游戏音频（文档的音频管理）：`audio_is_available`、`audio_play`、`audio_get_info`、`audio_set_paused / _volume / _pan / _pitch`、`audio_seek`、`audio_stop`、
    `audio_set_group`、`audio_get_group`、`audio_stop_all`、`audio_set_all_paused`、`audio_preload`、`audio_unload`、`audio_get_counts`（分组 master / music / sfx / ui）。
- **怎么运行与操作**：启动后宿主把每个调用跑一遍，要等帧跑起来的结果放在定时器里读，最后 `#tour-result` 显示「PASS n/n」。
  面板按钮手动重复这些调用：Lottie 的 Play / Pause / Seek 0 / Seek 0.5 / Stop / Speed 2 / 1 / Toggle loop；`<video>` 的 Play / Pause / Seek 1 s / Toggle controls / Toggle autoplay；
  `<audio>` 的 Play / Pause / Seek 3 s / Toggle mute / Toggle loop / load()；游戏音频的 Play music (loop)、Pause / resume、Volume 0.3 / 1、Pan left / right、Pitch 1.5 / 1、Seek 2 s、
  Stop、Play 2 sfx、Stop all sfx、Pause all / resume all、Mute music group、Preload x3、Unload all。右上角按钮切明暗主题（Lottie 的白底不随主题变）。
  需要媒体插件；没有音频设备也成立（测试设 `KUI_MEDIA_NO_DEVICE=1`，插件以无设备模式运行）：检查只读状态，只是听不到声音。
- **看哪里**：`#tour-result` 是判定，页面底部「Self-check log」表（`#tour-log`）每条检查一行；`#lot-out`、`#vid-out`、`#aud-out` 是元素的读回，
  `#au-avail`、`#au-out`、`#au-counts` 是音频管理的可用性、当前音乐句柄的状态与计数。Lottie 与视频排在第一行（用例的像素步骤不滚动）。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）与页面旁素材 `sample.mp3`（26 秒）、`sample.mp4`（13.3 秒）、`pulse.json`（200×200 的 Lottie），
  随页面部署到 `assets/api_tours/media_lottie/`，宿主用文档的 `basePath()` 拼出路径；`main.cpp` 是 C++ 母版（include `../../native/common/tour_runtime.h`），
  原生 C++（`kui_api_media_lottie`）与 C++ Wrapper（`kui_cpp_api_media_lottie`）同源编译；C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/media_lottie/`；
  用例 `tests/example_ports/cases/kui_api_media_lottie.json`（五路同一份，含 Lottie 与视频的像素步骤）。
- **已知差异**：
  - 原生 C++ 侧 skip 1 条：`audio.seek-args`——原生 API 不报错误码（`seek(-1)` 没有错误可核）；用例不单独断言它，所以原生的 n 比其余四路少 1。
  - 错误码只有 Wrapper 有：分组音量 2.0 / 分组 7、Lottie 速度 -1 应得 `KUI_ERR_INVALID_ARG`；这几次越界调用原生侧不做，`audio.set_group` 与 `lottie.set_speed` 原生只核读回部分。
  - 类型：Wrapper 只有 `Element`（媒体 / Lottie 成员都在它上面，与原生同名），原生是 `HTMLMediaElement` / `HTMLLottieElement` 子类；
    Lottie 的速度与循环原生写元素属性 `speed` / `loop`（与 C ABI `kui_lottie_set_speed` / `_set_loop` 同一做法），Wrapper 调 `lottieSetSpeed` / `lottieSetLoop`。
    「是不是媒体元素」Wrapper 问 C ABI（不是时返回 `KUI_ERR_NOT_SUPPORTED`），原生看类。
  - 平台：Windows 实测。
