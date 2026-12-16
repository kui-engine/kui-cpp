# Media Player

一个真播放器：播放列表里是真的音频 / 视频文件，点哪首播哪首，播完接下一首，可以加、删、调顺序、重复播放。

- **怎么操作**：点列表里的一首从头播放；Play / Pause、Stop、Prev / Next；拖进度条跳转，拖音量条调音量，Mute 静音；Repeat 在 Off / All / One 之间切换。
  Add files 弹系统的多选打开对话框，也可以把文件从资源管理器拖进窗口任何地方；Remove 删掉当前曲目，Up / Down 调整它的位置。右上角按钮切明暗主题。
- **看哪里**：左边是画面（视频）或音频卡片，下面是当前曲目、状态（Playing / Paused / Ended / Can't play）、时间与音量；右边列表里每首写类型与时长（元数据装好之前是 `--:--`），
  打不开的文件标「Can't play」。这些读数由一个 200 毫秒的定时器从元素读回，是播放器此刻的真实状态。
- **规则**：开局两首是页面旁的素材 `sample_audio.mp3`（26 秒）与 `sample_video.mp4`（8.3 秒），选中第一首但不自动播放。按扩展名分类：mp3 / wav / flac / ogg 是音频，mp4 / webm / mkv / mov 是视频，
  别的文件不加进列表（消息里写跳过了几个）。页面里一个 `<audio>` 一个 `<video>`，按当前曲目的类型轮流上场，纯音频不交给 `<video>` 播。
  播完：Repeat All 接下一首（最后一首接第一首），Off 有下一首就接、没有就停在 Ended，One 用元素的 `loop` 原地重播。Remove 之后落到原来的下一首，选中但不播放。
- **运行条件**：需要媒体插件 `kui_media_audio` / `kui_media_video`（与 FFmpeg 运行库）放在可执行文件旁，各 SDK 包与示例包里已经带了；仓库内构建时由本目录的 CMake 拷到输出目录。
  Windows 10 1703 之前的系统不支持视频；Linux / macOS 的媒体插件未实机核对。
- **与其它媒体示例的分工**：`native/media/01～03` 讲单个元素的接口、自带控制条与事件；`native/showcase/07_music_player` 是模拟的播放列表（不出声）；这里是「播放列表 + 真文件」。
- **文件**：`page.html` 是各语言共用的页面（共享样式 `../../_shared/kui-example.css`，页面没有脚本），两个素材随页面部署，`main.cpp` 是 C++ 母版；
  C / Go / Rust 的入口在 `examples/{c,go,rust}/apps/media_player/`，C++ Wrapper 与母版同源编译。
