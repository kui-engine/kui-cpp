# KUI Quick Start — Media & Lottie

开一扇窗口加载页面，给 `<audio>` 打开控件、设音量并读回状态，给 `<lottie-player>` 设动画源（页面旁的 `pulse.json`）并播放，读回的状态写进页面，进事件循环；可选在给定秒数后自己退出。

- **怎么运行**：直接运行打开窗口，关窗口退出；命令行给一个秒数（例如 `kui_quickstart_08_media_lottie 1`）就在这么多秒后自己退出（无人值守、CI 用）。页面在可执行文件旁的 `assets/quickstart/08_media_lottie/page.html`，动画 `pulse.json` 在页面旁（页面旁素材随页面一起部署），找不到页面时退出码 2；音量读回不是 0.50 或动画没载入 / 没在播放时退出码 1。
- **没有声卡也能跑**：这里只读 `<audio>` 的状态、不出声；能否解码取决于程序旁有没有部署 `kui_media_*` 后端，结果写在页面的「Media backend」一行（标准输出 `media backend available: yes|no`，随部署而变）。
- **动画源**：`setSrc("pulse.json")` 用相对路径，按页面所在目录解析，设完即载入（200 × 200）。
- **为什么开窗**：Lottie 由渲染后端解码，窗口的文档才有渲染后端；单独 `Document::create()` 的文档里 Lottie 载入不了（`complete()` 为假、尺寸 0）。
- **怎么操作**：「Pause」/「Play」暂停与继续动画；右上角按钮切明暗主题。
- **看哪里**：两张卡片里的音量、readyState、媒体后端，以及动画是否载入、原始尺寸、是否在播放。标准输出：`window opened: 800x600`、`audio volume: 0.50`、`audio readyState: 0`、`media backend available: …`、`lottie loaded: yes, 200 x 200, playing: yes`、给了秒数时 `auto quit after N s`、退出前 `event loop returned 0`。
- **测试开关**：设了环境变量 `KUI_EXAMPLE_DEVTOOLS_PORT=<端口>` 就在这个端口起 DevTools（`scripts/verify_example_ports.py` 用它点按钮、读回 DOM），平时不设、什么也不做。
- **文件**：`main.cpp` 是 C++ 母版，单文件、只用公开 API（`<kui/kui.h>` 与媒体元素、Lottie 元素的公开头），原生 C++ SDK 与 C++ Wrapper 同源编译；两边有一处写法不同，用 `KUI_CPP_WRAPPER` 分开：原生 C++ 的媒体与 Lottie 成员在各自的元素类（`HTMLMediaElement` / `HTMLLottieElement`）上，Wrapper 都放在 `Element` 上。C / Go / Rust 版在 `examples/{c,go,rust}/quickstart/08_media_lottie/`，进各 SDK 包时分别在 `examples/quickstart/08_media_lottie/main.c`、`examples/08_media_lottie/main.go`、`examples/quickstart_08_media_lottie.rs`（动画都在页面旁）；同一份用例 `tests/example_ports/cases/kui_quickstart_08_media_lottie.json` 核对五路。
- **程序名**：原生 `kui_quickstart_08_media_lottie`、Wrapper `kui_cpp_quickstart_08_media_lottie`、C `kui_c_example_08_media_lottie`、Go `kui_go_08_media_lottie`、Rust `kui_rust_quickstart_08_media_lottie`。
