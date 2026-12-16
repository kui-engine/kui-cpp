// API 巡览：动态扩展与宿主驱动的 3D 场景（examples/api_tours/extension_3d）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/extension_3d/。
// 启动时宿主先把扩展管理（状态、目录监视、性能计数、卸载 / 重新加载 / 加载、全部卸载）跑一遍，再在 <kui-3d-view> 里经
// ExtensionManager::invoke 建场景（地面、三个网格、两盏灯、PBR 材质、页面旁的 glTF 坦克 stylized_tank.glb）、读每次调用的结果，
// 用注入的真实鼠标拖拽与滚轮驱动环绕相机；每条检查在 #tour-log 写一行，几帧之后核对扩展的性能计数，#tour-result 变成「PASS n/n」。
// 面板按钮手动重复这些调用。
//
// 这份源码同时编成原生 C++（kui_api_extension_3d）与 C++ Wrapper（kui_cpp_api_extension_3d），注入由 ../../native/common/tour_runtime.h
// 抹平（injectMouse / injectWheel）。两边扩展 API 的差异在本文件里写明：
//   * 值的类型：原生 ExtensionValue::type 是扩展协议的 KuiValueType（KUI_VAL_INT / KUI_VAL_BOOL），Wrapper 是 ExtensionValueType 枚举
//     （isInteger / isBoolean 两个小函数各写一份）。
//   * 出错：Wrapper 的 invoke / getPerfStats 拿不到结果时抛 kui::Error（C ABI 的错误码），原生不抛、结果里只有 status；两边都按
//     std::exception 接，检查落在结果上。unloadExtension 两边都在「没有这个扩展」时返回 false（Wrapper 把 KUI_ERR_NOT_FOUND 换成 false）。
//   * 鼠标监听器：Wrapper 的模板直接收 MouseEvent&，原生只收 Event&、再 dynamic_cast 成 MouseEvent。
// 扩展 DLL 的位置照 3D 示例的做法找（../../native/extension/_find_extensions_dir.h：可执行文件旁，或仓内构建的扩展目录）；
// 坦克模型是页面旁素材，路径由文档的 basePath() 拼出。
#include <kui/kui.h>
#ifndef KUI_CPP_WRAPPER
#include <kui/extension/extension_manager.h>
#endif

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "../../native/common/tour_runtime.h"
#include "../../native/extension/_find_extensions_dir.h"

namespace {

using kui::tour::cat;
using kui::tour::check;

constexpr const char* kEntryId = "api_tours/extension_3d";
constexpr const char* kTag = "kui-3d-view";
constexpr const char* kExtStem = "kui_ext_3d";

#ifdef _WIN32
constexpr const char* kExtFile = "kui_ext_3d.dll";
#elif defined(__APPLE__)
constexpr const char* kExtFile = "libkui_ext_3d.dylib";
#else
constexpr const char* kExtFile = "libkui_ext_3d.so";
#endif

// 鼠标按键的取值（MouseEvent::button，与 C ABI 的 KUI_C_MOUSE_BUTTON_* 相同）。
constexpr int kButtonLeft = 1;
constexpr int kButtonRight = 3;

kui::Document* g_doc = nullptr;

std::string fixed(double value, int digits) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "%.*f", digits, value);
    return buf;
}

void setText(const char* id, const std::string& text) {
    if (kui::Element* element = g_doc->getElementById(id)) element->setTextContent(text);
}

kui::ExtensionManager* ext() { return g_doc->extensionManager(); }

// ---- 两边扩展值的差异 ------------------------------------------------------------------------------

bool isInteger(const kui::ExtensionValue& value) {
#ifdef KUI_CPP_WRAPPER
    return value.type == kui::ExtensionValueType::Integer;
#else
    return value.type == KUI_VAL_INT;
#endif
}

bool isBoolean(const kui::ExtensionValue& value) {
#ifdef KUI_CPP_WRAPPER
    return value.type == kui::ExtensionValueType::Boolean;
#else
    return value.type == KUI_VAL_BOOL;
#endif
}

// ---- 路径：扩展 DLL 所在目录（也是目录监视的目录）与页面旁的 glTF 模型 ----------------------------------------

std::string g_extDir;
std::string g_extPath;
std::string g_tankPath;

void findPaths() {
    g_extDir = kui_examples_internal::findExtensionsDir(kExtStem);
    g_extPath = g_extDir + "/" + kExtFile;
    std::string dir = g_doc->basePath();
    if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') dir += '/';
    g_tankPath = dir + "stylized_tank.glb";
}

// ---- 扩展调用：带类型的参数进去，结果出来 ---------------------------------------------------------------
// 调用本身成不成看结果的 status（0 成功、3 没有这个方法、4 参数个数不对）；Wrapper 拿不到结果时抛 kui::Error。

using kui::ExtensionValue;
using Args = std::vector<ExtensionValue>;

ExtensionValue vInt(long long value) { return ExtensionValue::integer(value); }
ExtensionValue vNum(double value) { return ExtensionValue::number(value); }
ExtensionValue vStr(const std::string& value) { return ExtensionValue::string(value); }

// 在当前的 #view 上调 method；没有 view 或拿不到结果时 ok 为 false。
struct Call {
    bool ok = false;
    kui::ExtensionInvokeResult result;
};

Call call3d(const char* method, const Args& args, std::size_t maxResults) {
    Call call;
    kui::Element* view = g_doc->getElementById("view");
    if (!view) return call;
    try {
        call.result = ext()->invoke(view, method, args, maxResults);
        call.ok = true;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "kui_api_extension_3d: invoke %s: %s\n", method, error.what());
    }
    return call;
}

int statusOf(const Call& call) { return call.ok ? static_cast<int>(call.result.status) : -1; }

// 第一个结果当整数（实体 / 资源句柄）；调用失败给 0。
long long callInt(const char* method, const Args& args) {
    const Call call = call3d(method, args, 1);
    if (statusOf(call) == 0 && !call.result.values.empty() && isInteger(call.result.values[0]))
        return call.result.values[0].intValue;
    return 0;
}

// 调用成功且第一个结果（如果有）为 true。
bool callOk(const char* method, const Args& args) {
    const Call call = call3d(method, args, 1);
    bool ok = statusOf(call) == 0;
    if (ok && !call.result.values.empty() && isBoolean(call.result.values[0])) ok = call.result.values[0].boolValue;
    return ok;
}

// 结果面板的文字：「status=3 count=0 error=...」或整数结果。
std::string describeResult(const Call& call) {
    const auto& values = call.result.values;
    std::string out = cat("status=", statusOf(call), " count=", values.size());
    for (std::size_t index = 0; index < values.size(); ++index) {
        out += cat(index ? "," : " values=", isInteger(values[index]) ? static_cast<long long>(values[index].intValue) : 0LL);
    }
    if (!call.result.error.empty()) out += " error=" + std::string(call.result.error);
    return out;
}

// ---- 环绕相机：绕原点的方位角 / 仰角 / 距离 → setCameraLookAt -------------------------------------------

constexpr double kPi = 3.14159265358979323846;
double deg(double d) { return d * kPi / 180.0; }

double g_az = 35.0;
double g_el = 22.0;
double g_dist = 8.0;

void clampCamera() {
    if (g_el > 80.0) g_el = 80.0;
    if (g_el < -10.0) g_el = -10.0;
    if (g_dist < 3.0) g_dist = 3.0;
    if (g_dist > 30.0) g_dist = 30.0;
    while (g_az >= 360.0) g_az -= 360.0;
    while (g_az < 0.0) g_az += 360.0;
}

// 把相机发给扩展并显示出来；返回调用的 status（0 成功）。
int applyCamera() {
    clampCamera();
    const Call call = call3d("setCameraLookAt",
                             {vNum(g_dist * std::cos(deg(g_el)) * std::sin(deg(g_az))), vNum(0.3 + g_dist * std::sin(deg(g_el))),
                              vNum(g_dist * std::cos(deg(g_el)) * std::cos(deg(g_az))), vNum(0.0), vNum(0.3), vNum(0.0)},
                             0);
    setText("cam-out", "az=" + fixed(g_az, 0) + " el=" + fixed(g_el, 0) + " dist=" + fixed(g_dist, 1));
    return statusOf(call);
}

void cameraStep(double dAz, double dEl, double zoom) {
    g_az += dAz;
    g_el += dEl;
    g_dist *= zoom;
    applyCamera();
}

void cameraReset() {
    g_az = 35.0;
    g_el = 22.0;
    g_dist = 8.0;
    applyCamera();
}

// ---- 场景：地面、三个网格、两盏灯、PBR 材质与 glTF 坦克 ------------------------------------------------

struct Scene {
    long long ground = 0, box = 0, sphere = 0, cylinder = 0, sun = 0, lamp = 0, tank = 0;
    bool transformsOk = false, materialsOk = false, tankTransformOk = false;
};

Scene g_scene;
int g_color = 0;
bool g_spinning = false;
double g_spinAngle = 0.0;
kui::u32 g_spinTimer = 0;
bool g_tankOn = true;

const double kBoxColors[4][3] = {{0.20, 0.55, 0.95}, {0.95, 0.65, 0.15}, {0.65, 0.30, 0.90}, {0.95, 0.95, 0.95}};

// setEntityTransform(实体, 位置, 绕 Y 的旋转四元数, 等比缩放) -> bool。
bool place(long long entity, double x, double y, double z, double angle, double scale) {
    return callOk("setEntityTransform", {vInt(entity), vNum(x), vNum(y), vNum(z), vNum(0.0), vNum(std::sin(angle * 0.5)),
                                         vNum(0.0), vNum(std::cos(angle * 0.5)), vNum(scale), vNum(scale), vNum(scale)});
}

// createBox / createSphere / ...(r, g, b) -> 实体，再 addToScene 并摆好位置。
long long addMesh(const char* method, double r, double g, double b, double x, double y, double z, double scale) {
    const long long entity = callInt(method, {vNum(r), vNum(g), vNum(b)});
    if (!entity) return 0;
    if (!callOk("addToScene", {vInt(entity)})) return 0;
    if (!place(entity, x, y, z, 0.0, scale)) g_scene.transformsOk = false;
    return entity;
}

// setMaterialProperties(实体, r, g, b, metallic, roughness) -> bool。
bool setMaterial(long long entity, double r, double g, double b, double metallic, double roughness) {
    return callOk("setMaterialProperties", {vInt(entity), vNum(r), vNum(g), vNum(b), vNum(metallic), vNum(roughness)});
}

// loadGltf(路径) -> 资源句柄（同时加进场景）；setAssetTransform 摆位置。
void loadTank() {
    g_scene.tank = callInt("loadGltf", {vStr(g_tankPath)});
    g_scene.tankTransformOk = false;
    if (!g_scene.tank) return;
    g_scene.tankTransformOk = callOk("setAssetTransform", {vInt(g_scene.tank), vNum(0.0), vNum(-0.75), vNum(-2.6), vNum(0.0),
                                                           vNum(0.0), vNum(0.0), vNum(1.0), vNum(0.9), vNum(0.9), vNum(0.9)});
}

void recolorBox() {
    const double* c = kBoxColors[g_color];
    setMaterial(g_scene.box, c[0], c[1], c[2], 0.1, 0.45);
}

void buildScene() {
    g_scene = Scene{};
    g_scene.transformsOk = true;
    g_spinAngle = 0.0;

    callOk("setCameraProjection", {vNum(55.0), vNum(0.1), vNum(300.0)});
    callOk("setSkyboxColor", {vNum(0.04), vNum(0.07), vNum(0.14)});
    // createDirectionalLight(r, g, b, 强度, dirX, dirY, dirZ)
    g_scene.sun = callInt("createDirectionalLight",
                          {vNum(1.0), vNum(0.95), vNum(0.88), vNum(110000.0), vNum(-0.8), vNum(-1.0), vNum(-0.5)});
    // createPointLight(r, g, b, 强度, x, y, z, 范围)
    g_scene.lamp = callInt("createPointLight",
                           {vNum(0.35), vNum(0.6), vNum(1.0), vNum(60000.0), vNum(-2.5), vNum(3.5), vNum(2.0), vNum(12.0)});

    g_scene.ground = addMesh("createPlane", 0.20, 0.24, 0.30, 0.0, -0.75, 0.0, 9.0);
    g_scene.box = addMesh("createBox", 0.2, 0.55, 0.95, 0.0, 0.0, 0.0, 1.4);
    g_scene.sphere = addMesh("createSphere", 0.9, 0.25, 0.2, -2.4, 0.0, 0.0, 1.3);
    g_scene.cylinder = addMesh("createCylinder", 0.25, 0.85, 0.45, 2.4, 0.0, 0.0, 1.1);

    g_scene.materialsOk = setMaterial(g_scene.sphere, 0.9, 0.25, 0.2, 0.9, 0.2) &&
                          setMaterial(g_scene.cylinder, 0.25, 0.85, 0.45, 0.0, 0.8);
    recolorBox();
    if (g_tankOn) loadTank();
    applyCamera();
}

// 在 #view-host 里放一个新的 <kui-3d-view id="view">（重新加载扩展之后旧的已经没了）。
void createView() {
    kui::Element* host = g_doc->getElementById("view-host");
    if (!host) return;
    auto view = g_doc->createElement(kTag);
    view->setAttribute("id", "view");
    host->appendChild(view);
}

// 扩展卸载之前先移走 3D 元素：元素不能活得比画它的代码长。
void removeView() {
    if (kui::Element* view = g_doc->getElementById("view")) view->remove();
}

// ---- 鼠标环绕：监听器在 #view-host 上（事件从 3D 元素冒泡上来） ---------------------------------------------
// 左键拖拽环绕，右键竖直拖拽缩放，每个滚轮事件放大一步（同 C 版：C ABI 没有读 DOM 滚轮事件 delta 的访问器）。

int g_dragButton = 0;
float g_lastX = 0, g_lastY = 0;

void onViewDown(kui::MouseEvent& event) {
    g_lastX = event.clientX();
    g_lastY = event.clientY();
    g_dragButton = static_cast<int>(event.button());
}

void onViewMove(kui::MouseEvent& event) {
    if (!g_dragButton) return;
    const float x = event.clientX();
    const float y = event.clientY();
    if (g_dragButton == kButtonLeft) {
        cameraStep(-(x - g_lastX) * 0.5, (y - g_lastY) * 0.3, 1.0);
    } else if (g_dragButton == kButtonRight) {
        cameraStep(0.0, 0.0, 1.0 + (y - g_lastY) * 0.01);
    }
    g_lastX = x;
    g_lastY = y;
}

// 鼠标事件监听器：Wrapper 的模板直接收 MouseEvent&；原生只收 Event&，是鼠标事件才转过去。
void listenMouse(kui::Element& element, const char* type, void (*handler)(kui::MouseEvent&)) {
#ifdef KUI_CPP_WRAPPER
    element.addEventListener(type, [handler](kui::MouseEvent& event) { handler(event); });
#else
    element.addEventListener(type, [handler](kui::Event& event) {
        if (auto* mouse = dynamic_cast<kui::MouseEvent*>(&event)) handler(*mouse);
    });
#endif
}

// ---- 相机与场景按钮 -------------------------------------------------------------------------------------

void spinTick() {
    g_spinAngle += 0.06;
    place(g_scene.box, 0.0, 0.0, 0.0, g_spinAngle, 1.4);
    place(g_scene.cylinder, 2.4, 0.0, 0.0, -g_spinAngle, 1.1);
}

void showSceneState() {
    setText("scene-out", cat("color=", g_color, " spin=", g_spinning ? "on" : "off", " tank=", g_scene.tank ? "on" : "off",
                             " entities=", g_scene.ground, ",", g_scene.box, ",", g_scene.sphere, ",", g_scene.cylinder));
}

void onSceneColor() {
    g_color = (g_color + 1) % 4;
    recolorBox();
    showSceneState();
}

void stopSpin() {
    if (!g_spinning) return;
    kui::Platform::clearTimer(g_spinTimer);
    g_spinning = false;
}

void onSceneSpin() {
    if (g_spinning) {
        stopSpin();
    } else {
        g_spinTimer = kui::Platform::setInterval([] { spinTick(); }, 33);
        g_spinning = true;
    }
    showSceneState();
}

void onSceneTank() {
    if (g_scene.tank) {
        callOk("destroyAsset", {vInt(g_scene.tank)});
        g_scene.tank = 0;
        g_tankOn = false;
    } else {
        g_tankOn = true;
        loadTank();
    }
    showSceneState();
}

// ---- 扩展管理按钮 -------------------------------------------------------------------------------------

int extLoaded() { return ext()->isExtensionLoaded(kTag) ? 1 : 0; }

void showExtState(const std::string& prefix) {
    setText("ext-out", cat(prefix, "loaded=", extLoaded(), " extensions=", ext()->count(), " watching=",
                           ext()->isWatching() ? 1 : 0));
}

void showPerf(const std::string& prefix) {
    const kui::ExtensionManager::PerfStats stats = ext()->getPerfStats(kTag);
    setText("ext-out", cat(prefix, "ticks=", stats.tickCount, " paints=", stats.paintCount, " max_tick=",
                           fixed(stats.maxTickMs, 2), "ms max_paint=", fixed(stats.maxPaintMs, 2), "ms"));
}

void onExtReset() {
    ext()->resetPerfStats();
    showPerf("reset: ");
}

// 卸载 → 从 DLL 路径重新加载 → 新元素 → 重建场景。
bool reload3d() {
    stopSpin();
    removeView();
    ext()->unloadExtension(kTag);
    const bool reloaded = ext()->reloadExtension(g_extPath);
    createView();
    buildScene();
    return reloaded;
}

void onExtReload() {
    const bool reloaded = reload3d();
    showExtState(cat("reloaded=", reloaded ? 1 : 0, " box=", g_scene.box ? "rebuilt" : "missing", " | "));
}

void onExtWatch() {
    if (ext()->isWatching())
        ext()->stopWatching();
    else
        ext()->startWatching(g_extDir);
    showExtState("");
}

// ---- 调用结果按钮 ---------------------------------------------------------------------------------------

void showInvoke(const char* method, std::size_t argCount, std::size_t maxResults) {
    const Args args = argCount ? Args{vInt(0)} : Args{};
    const Call call = call3d(method, args, maxResults);
    setText("res-out", call.ok ? describeResult(call) : std::string("no result (no 3D view)"));
}

// ---- 自检：经扩展调用搭起来的场景 -------------------------------------------------------------------------

void checkScene(const std::string& prefix) {
    check(prefix + ".lights", g_scene.sun != 0 && g_scene.lamp != 0, cat("sun ", g_scene.sun, ", point light ", g_scene.lamp));
    check(prefix + ".meshes",
          g_scene.ground && g_scene.box && g_scene.sphere && g_scene.cylinder && g_scene.box != g_scene.sphere &&
              g_scene.sphere != g_scene.cylinder && g_scene.ground != g_scene.box,
          cat("entities ", g_scene.ground, " ", g_scene.box, " ", g_scene.sphere, " ", g_scene.cylinder));
    check(prefix + ".transforms", g_scene.transformsOk, "setEntityTransform returned false");
    check(prefix + ".materials", g_scene.materialsOk, "setMaterialProperties returned false");
    check(prefix + ".gltf", g_scene.tank != 0 && g_scene.tankTransformOk,
          cat("loadGltf(", g_tankPath, ") -> ", g_scene.tank, ", setAssetTransform ", g_scene.tankTransformOk));
}

// ---- 自检：调用结果（status、个数、值、错误文字） -------------------------------------------------------------

void checkResults() {
    {
        const Call call = call3d("getRenderStats", {}, 4);
        bool allInt = true;
        for (const auto& value : call.result.values) allInt = allInt && isInteger(value);
        check("res.get_count", statusOf(call) == 0 && call.result.values.size() == 4 && allInt,
              cat("getRenderStats: status ", statusOf(call), " count ", call.result.values.size()));
        check("res.get_error-empty", call.ok && call.result.error.empty(), cat("error on success '", call.result.error, "'"));
    }
    {
        const Call call = call3d("noSuchMethod", {}, 1);
        check("res.status-unknown-method",
              statusOf(call) == static_cast<int>(kui::ExtensionInvokeStatus::MethodNotFound) && call.result.values.empty() &&
                  std::string(call.result.error).find("noSuchMethod") != std::string::npos,
              cat("status ", statusOf(call), " count ", call.result.values.size(), " error '", call.result.error, "'"));
    }
    {
        const Call call = call3d("addToScene", {}, 1);
        check("res.status-arg-count",
              statusOf(call) == static_cast<int>(kui::ExtensionInvokeStatus::InvalidArgumentCount) && !call.result.error.empty(),
              cat("status ", statusOf(call), " error '", call.result.error, "'"));
    }
}

// ---- 自检：环绕相机，经按钮的函数与注入的真实鼠标事件 ---------------------------------------------------------

bool approx(double a, double b) { return a - b < 0.01 && b - a < 0.01; }

void checkCamera() {
    using kui::tour::MouseAction;
    using kui::tour::MouseKey;
    check("cam.set_camera_look_at", applyCamera() == 0, "setCameraLookAt failed");
    cameraStep(15.0, 0.0, 1.0);
    check("cam.step", approx(g_az, 50.0), cat("azimuth ", g_az, " after +15"));

    kui::Element* host = g_doc->getElementById("view-host");
    const kui::Rect rect = host ? host->boundingClientRect() : kui::Rect{};
    const float cx = rect.x + rect.width * 0.5f;
    const float cy = rect.y + rect.height * 0.5f;

    // 左键向右拖 40 px：mousedown / mousemove / mouseup 监听器把它换成方位角 -20 度。
    double before = g_az;
    kui::tour::injectMouse(*g_doc, MouseAction::Down, cx, cy, MouseKey::Left, 1);
    kui::tour::injectMouse(*g_doc, MouseAction::Move, cx + 40.0f, cy, MouseKey::Left);
    kui::tour::injectMouse(*g_doc, MouseAction::Up, cx + 40.0f, cy, MouseKey::Left, 1);
    check("cam.mouse-drag-orbit", approx(g_az, before - 20.0) && g_dragButton == 0,
          cat("azimuth ", before, " -> ", g_az, ", drag button ", g_dragButton));

    // 右键向下拖 20 px：拉远 20 %。
    before = g_dist;
    kui::tour::injectMouse(*g_doc, MouseAction::Down, cx, cy, MouseKey::Right, 1);
    kui::tour::injectMouse(*g_doc, MouseAction::Move, cx, cy + 20.0f, MouseKey::Right);
    kui::tour::injectMouse(*g_doc, MouseAction::Up, cx, cy + 20.0f, MouseKey::Right, 1);
    check("cam.mouse-drag-zoom", approx(g_dist, before * 1.2), cat("distance ", before, " -> ", g_dist));

    before = g_dist;
    kui::tour::injectWheel(*g_doc, cx, cy, 0.0f, -120.0f);
    check("cam.mouse-wheel", approx(g_dist, before * 0.9), cat("distance ", before, " -> ", g_dist));
    cameraReset();
}

// ---- 自检：扩展管理的状态、性能计数与目录监视 ------------------------------------------------------------------

std::size_t g_initialCount = 0;

void checkManager() {
    check("ext.is_loaded", extLoaded() == 1, cat("kui-3d-view loaded=", extLoaded()));
    g_initialCount = ext()->count();
    bool watching = ext()->isWatching();
    check("ext.get_extension_state", g_initialCount >= 1 && !watching, cat("count ", g_initialCount, " watching ", watching));

    ext()->startWatching(g_extDir);
    watching = ext()->isWatching();
    check("ext.watch_extensions-on", watching, cat("watching ", watching));
    ext()->stopWatching();
    watching = ext()->isWatching();
    check("ext.watch_extensions-off", !watching, cat("watching ", watching));

    std::string error;
    kui::ExtensionManager::PerfStats stats;
    stats.tickCount = static_cast<std::uint64_t>(-1);
    try {
        stats = ext()->getPerfStats(kTag);
    } catch (const std::exception& thrown) {
        error = thrown.what();
    }
    check("perf.get_perf_stats", error.empty() && stats.tickCount != static_cast<std::uint64_t>(-1), cat("error '", error, "'"));
}

// 卸载 → 确认 → 重新加载 → 加载，此时页面上还没有 3D 元素：元素在这之后、在最后加载的扩展上创建。
// （「Unload + reload 3D」按钮对活着的 view 做同样的事；用例的像素步骤守第二个 view。）
void checkLifecycle() {
    bool unloaded = ext()->unloadExtension(kTag);
    check("ext.unload_extension", unloaded && extLoaded() == 0 && ext()->count() == g_initialCount - 1,
          cat("unloaded ", unloaded, " loaded ", extLoaded(), " count ", ext()->count()));
    unloaded = ext()->unloadExtension(kTag);  // 没有这个扩展了：false（C ABI 是 KUI_ERR_NOT_FOUND）
    check("ext.unload_extension-again", !unloaded, cat("unloaded ", unloaded));

    const bool reloaded = ext()->reloadExtension(g_extPath);
    check("ext.reload_extension", reloaded && extLoaded() == 1 && ext()->count() == g_initialCount,
          cat("reloaded ", reloaded, " loaded ", extLoaded(), " count ", ext()->count()));

    const std::string missing = g_extDir + "/no_such_extension_" + kExtFile;
    bool loaded = ext()->loadExtension(missing);
    check("ext.load_extension-missing", !loaded && ext()->count() == g_initialCount,
          cat("loaded ", loaded, " count ", ext()->count()));

    // unloadAll 与 unloadExtension 一样会注销它卸掉的每个扩展的自定义元素，下面才能再加载这些 DLL。
    ext()->unloadAll();
    check("ext.unload_all_extensions", ext()->count() == 0 && extLoaded() == 0,
          cat("count ", ext()->count(), " loaded ", extLoaded()));
    const bool defined = g_doc->customElements()->isDefined("kui-editor");
    check("ext.unload_all-undefines-elements", !defined, cat("<kui-editor> still defined=", defined ? 1 : 0));

    loaded = ext()->loadExtension(g_extPath);
    check("ext.load_extension", loaded && ext()->count() == 1 && extLoaded() == 1,
          cat("loaded ", loaded, " count ", ext()->count()));
}

// 几帧之后：性能计数看到了什么，再清零；写出判定。
void checkPerfAndFinish() {
    kui::ExtensionManager::PerfStats stats = ext()->getPerfStats(kTag);
    // 扩展管理给已加载扩展的每次 onTick / onPaint 计时，记在它的标签下。
    check("perf.paints-recorded", stats.paintCount > 0 && stats.tickCount > 0,
          cat("ticks ", stats.tickCount, " paints ", stats.paintCount, " after rendering"));
    ext()->resetPerfStats();
    stats = ext()->getPerfStats(kTag);
    check("perf.reset_perf_stats", stats.tickCount == 0 && stats.paintCount == 0 && stats.totalPaintMs == 0.0,
          cat("ticks ", stats.tickCount, " paints ", stats.paintCount));
    showExtState("self-check done | ");
    kui::tour::finish();
}

// 点 #id 时调 handler（按钮不在算一条失败的检查）。
void onClick(const char* id, void (*handler)()) {
    kui::Element* button = g_doc->getElementById(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler, id](kui::Event&) {
        try {
            handler();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "kui_api_extension_3d: #%s: %s\n", id, error.what());
        }
    });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — extensions & host-driven 3D",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    g_doc = window->document();
    // 扩展在页面加载之前装好（页面里的 <kui-3d-view> 由宿主之后再建）。
    g_doc->initExtensions(kui_examples_internal::findExtensionsDir(kExtStem));
    if (!host.load(kEntryId)) return 2;
    host.start();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);
    findPaths();

    if (kui::Element* viewHost = g_doc->getElementById("view-host")) {
        listenMouse(*viewHost, "mousedown", onViewDown);
        listenMouse(*viewHost, "mousemove", onViewMove);
        viewHost->addEventListener("mouseup", [](kui::Event&) { g_dragButton = 0; });
        viewHost->addEventListener("mouseleave", [](kui::Event&) { g_dragButton = 0; });
        viewHost->addEventListener("wheel", [](kui::Event&) { cameraStep(0.0, 0.0, 0.9); });
    }

    kui::tour::runGroup("ext", checkManager);
    kui::tour::runGroup("lifecycle", checkLifecycle);
    kui::tour::runGroup("scene", [] {
        createView();
        buildScene();
        checkScene("scene");
    });
    kui::tour::runGroup("res", checkResults);
    kui::tour::runGroup("cam", checkCamera);
    showSceneState();
    kui::Platform::setTimeout([] { kui::tour::runGroup("perf", checkPerfAndFinish); }, 400);

    onClick("btn-cam-left", [] { cameraStep(-15.0, 0.0, 1.0); });
    onClick("btn-cam-right", [] { cameraStep(15.0, 0.0, 1.0); });
    onClick("btn-cam-up", [] { cameraStep(0.0, 10.0, 1.0); });
    onClick("btn-cam-down", [] { cameraStep(0.0, -10.0, 1.0); });
    onClick("btn-cam-in", [] { cameraStep(0.0, 0.0, 0.8); });
    onClick("btn-cam-out", [] { cameraStep(0.0, 0.0, 1.25); });
    onClick("btn-cam-reset", cameraReset);
    onClick("btn-scene-color", onSceneColor);
    onClick("btn-scene-spin", onSceneSpin);
    onClick("btn-scene-tank", onSceneTank);
    onClick("btn-ext-state", [] { showExtState(""); });
    onClick("btn-ext-perf", [] { showPerf(""); });
    onClick("btn-ext-reset", onExtReset);
    onClick("btn-ext-reload", onExtReload);
    onClick("btn-ext-watch", onExtWatch);
    onClick("btn-res-ok", [] { showInvoke("getRenderStats", 0, 4); });
    onClick("btn-res-unknown", [] { showInvoke("noSuchMethod", 0, 1); });
    onClick("btn-res-args", [] { showInvoke("addToScene", 0, 1); });
    return kui::Platform::run();
}
