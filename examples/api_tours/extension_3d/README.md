# KUI API — extensions & host-driven 3D

API 巡览：装载、查看、卸载、重新加载 `kui_ext_3d` 扩展，并用扩展调用驱动它的 `<kui-3d-view>` 建场景（按 C ABI 冻结导出分区逐个调用并自检）。

- **演示的 API**（页面上写的是 C ABI 的名字）：
  - 宿主驱动的 3D 场景：`document_extension_invoke` 调扩展方法 `createBox`、`createSphere`、`createCylinder`、`createPlane`、`createDirectionalLight`、`createPointLight`、
    `setMaterialProperties`、`setEntityTransform`、`loadGltf`、`setCameraLookAt`——地面、三个网格、两盏灯、PBR 材质、页面旁的 glTF 坦克与环绕相机。
  - 扩展管理：`extension_is_loaded`、`get_extension_state`、`extension_get_perf_stats`、`extension_reset_perf_stats`、`load / unload / reload_extension`、
    `unload_all_extensions`（同时注销它卸掉的扩展的自定义元素）、`watch_extensions`。
  - 调用结果：`extension_result_get_status`、`get_count`、`get_value`、`get_error`、`release`（status 0 成功、3 没有这个方法、4 参数个数不对）。
- **怎么运行与操作**：宿主在页面加载之前装好扩展，启动后先把扩展管理（状态、目录监视、性能计数、卸载 / 重新加载 / 加载、全部卸载）跑一遍——此时页面上还没有 3D 元素，
  再建 `<kui-3d-view>` 与场景，用注入的真实鼠标拖拽与滚轮驱动相机；几帧之后核对扩展的性能计数，`#tour-result` 显示「PASS n/n」。
  在视口里左键拖动环绕、右键拖动缩放、滚轮放大。按钮：Left / Right / Up / Down / Zoom in / Zoom out / Reset camera；Recolor box、Spin on / off、Tank on / off；
  State、Perf stats、Reset stats、Unload + reload 3D（先移除 3D 元素，重新加载 DLL 后在新的 `<kui-3d-view>` 里重建场景）、Watch on / off；
  getRenderStats、Unknown method、Wrong arg count。右上角按钮切明暗主题（3D 视口不随主题变）。
  运行前提：扩展 DLL（`kui_ext_3d`）经 `../../native/extension/_find_extensions_dir.h` 查找（可执行文件旁，或仓内构建的扩展目录），重新加载与目录监视用同一目录；
  `tour.json` 带 `extensions` 标志；示例清单把示例插件 `kui_ext_hello` 也列为本巡览的依赖。
- **看哪里**：`#tour-result` 是判定，页面底部「Self-check log」表（`#tour-log`）每条检查一行；`#cam-out` 是相机的方位角 / 仰角 / 距离，`#scene-out` 是场景开关，
  `#ext-out` 是扩展状态与性能计数，`#res-out` 是一次调用的 status / count / values / error。3D 视口固定 572×320，场景面板占两列排在第一个。
- **文件**：`page.html`（各语言共用，共享样式 `../../_shared/kui-example.css`）与页面旁素材 `stylized_tank.glb`（路径由文档的 `basePath()` 拼出）；
  `main.cpp` 是 C++ 母版（include `../../native/common/tour_runtime.h`，注入走它的 `injectMouse` / `injectWheel`），原生 C++（`kui_api_extension_3d`）与 C++ Wrapper（`kui_cpp_api_extension_3d`）同源编译；
  C / Go / Rust 入口在 `examples/{c,go,rust}/api_tours/extension_3d/`；用例 `tests/example_ports/cases/kui_api_extension_3d.json`（五路同一份，含视口的像素步骤，「Unload + reload 3D」之后视口仍须出图）。
- **已知差异**：
  - 原生 C++ 侧没有 skip 的检查。
  - 值的类型：原生 `ExtensionValue::type` 是扩展协议的 `KuiValueType`（`KUI_VAL_INT` / `KUI_VAL_BOOL`），Wrapper 是 `ExtensionValueType` 枚举。
  - 出错：Wrapper 的 `invoke` / `getPerfStats` 拿不到结果时抛 `kui::Error`（C ABI 的错误码），原生不抛、结果里只有 status；两边都按 `std::exception` 接，检查落在结果上。
    `unloadExtension` 两边都在「没有这个扩展」时返回 false（Wrapper 把 `KUI_ERR_NOT_FOUND` 换成 false）。
  - 鼠标监听器：Wrapper 直接收 `MouseEvent&`，原生只收 `Event&`、再 `dynamic_cast` 成 `MouseEvent`。
  - 平台：Windows 实测。
