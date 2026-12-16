#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif

#include <kui/kui.h>

#ifndef KUI_CPP_WRAPPER
#include <kui/devtools/devtools_server.h>
#endif

#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace kui::examples {

inline std::filesystem::path executableDirectory() {
#ifdef _WIN32
    std::vector<wchar_t> buffer(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(),
                                            static_cast<DWORD>(buffer.size()));
    if (length > 0 && length < buffer.size()) {
        return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
    }
#elif defined(__linux__)
    std::error_code ec;
    auto path = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec) return path.parent_path();
#endif
    return std::filesystem::current_path();
}

inline std::filesystem::path findRuntimeAsset(const std::filesystem::path& relative) {
    const auto exeDir = executableDirectory();
    const auto cwd = std::filesystem::current_path();
    const std::filesystem::path candidates[] = {
        exeDir / relative,
        exeDir / "assets" / relative,
        cwd / relative,
        cwd / "examples" / relative,
        cwd / ".." / relative,
    };
    for (const auto& candidate : candidates) {
        std::error_code ec;
        if (std::filesystem::is_regular_file(candidate, ec)) {
            return std::filesystem::weakly_canonical(candidate, ec);
        }
    }
    return {};
}

// ---- 母版页面（示例母版改造 S3）------------------------------------------------------------------
// 页面形态：每个示例一个 page.html（与 main.cpp 同目录），所有语言共用同一张。条目 id 就是示例目录相对
// examples/ 的路径（native/animation/05_animation_delay）。页面用相对路径引用共享样式（native 示例是
// ../../../_shared/kui-example.css），所以运行期这两个文件要保持它们在仓库里的相对位置：
//   可执行文件旁 assets/<条目 id>/page.html + assets/_shared/kui-example.css（构建后由 CMake 部署，
//   各 SDK 包 / 示例包里也是这个布局），或者从仓库根运行时直接用源码树 examples/<条目 id>/page.html。
// 找法就是上面的 findRuntimeAsset()；加载用 Document::loadFile，页面里的相对资源（共享样式）才按页面所在目录解析。

// UTF-8 路径文本（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，这里两种都接）。
inline std::string utf8PathText(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

// 加载 <条目 id>/page.html；找不到时在窗口里显示一页明确的错误并返回 false。
inline bool loadExamplePage(Document& document, const std::string& entryId) {
    const std::filesystem::path relative = std::filesystem::path(entryId) / "page.html";
    const auto page = findRuntimeAsset(relative);
    if (page.empty()) {
        document.loadHTML(
            "<html><body style='padding:32px;background:#111827;color:#fca5a5;"
            "font-family:sans-serif'><h2>Example page is missing</h2><p>" +
            relative.generic_string() + "</p></body></html>");
        return false;
    }
    document.loadFile(utf8PathText(page));
    return true;
}

// 表单控件的当前值（用户键入 / 选择的）。原生 API 里 value() 在各控件类上（HTMLInputElement / HTMLSelectElement /
// HTMLTextAreaElement），Wrapper 把它统一放在 Element 上；示例只想读「现在的值」，由这里抹平差异。
inline std::string controlValue(Element* element) {
    if (!element) return {};
#ifdef KUI_CPP_WRAPPER
    return element->value();
#else
    if (auto* input = dynamic_cast<HTMLInputElement*>(element)) return input->value();
    if (auto* select = dynamic_cast<HTMLSelectElement*>(element)) return select->value();
    if (auto* textarea = dynamic_cast<HTMLTextAreaElement*>(element)) return textarea->value();
    return {};
#endif
}

// 给文本框 / 多行文本框 / 下拉框（按选项的 value 匹配）设值（和脚本里 `el.value = x` 一样；不派发 input / change 事件）。Wrapper 里 setValue() 统一在 Element 上
// （C ABI 的 kui_element_set_value 同样不派发事件）；原生 API 里 HTMLSelectElement::setValue 是「用户选中」入口会派发事件，这里用静默的 setValueSilently。
inline void setControlValue(Element* element, const std::string& value) {
    if (!element) return;
#ifdef KUI_CPP_WRAPPER
    element->setValue(value);
#else
    if (auto* input = dynamic_cast<HTMLInputElement*>(element)) input->setValue(value);
    else if (auto* textarea = dynamic_cast<HTMLTextAreaElement*>(element)) textarea->setValue(value);
    else if (auto* select = dynamic_cast<HTMLSelectElement*>(element)) select->setValueSilently(value);
#endif
}

// 复选框 / 单选框现在是否选中（用户点过之后的状态）。原生 API 里是 HTMLInputElement::isChecked()，Wrapper 里统一在
// Element 上叫 checked()，同样由这里抹平。
inline bool controlChecked(Element* element) {
    if (!element) return false;
#ifdef KUI_CPP_WRAPPER
    return element->checked();
#else
    if (auto* input = dynamic_cast<HTMLInputElement*>(element)) return input->isChecked();
    return false;
#endif
}

// 给复选框 / 单选框设选中状态（不派发 change 事件）。原生 API 里是 HTMLInputElement::setChecked()，Wrapper 里统一在 Element 上，同样由这里抹平。
inline void setControlChecked(Element* element, bool checked) {
    if (!element) return;
#ifdef KUI_CPP_WRAPPER
    element->setChecked(checked);
#else
    if (auto* input = dynamic_cast<HTMLInputElement*>(element)) input->setChecked(checked);
#endif
}

// 事件的目标元素。原生 API 里 Event::target() 是 Node*（文本节点也可能是目标），Wrapper 里已经是 Element*；
// 这里统一成 Element*（目标不是元素时返回 nullptr）。
inline Element* eventTarget(const Event& event) {
#ifdef KUI_CPP_WRAPPER
    return event.target();
#else
    Node* node = event.target();
    return node && node->isElement() ? static_cast<Element*>(node) : nullptr;
#endif
}

// 拖放数据（HTML 拖放的 DataTransfer）：在 dragstart 里写、在 drop 里读。原生 API 里是 DragEvent::dataTransfer()，Wrapper 里 Event::dataTransfer()
// （拖放事件之外是空指针）；这里统一成两个函数，不是拖放事件时什么也不做 / 返回空串。
inline void setDragData(Event& event, const std::string& format, const std::string& data) {
#ifdef KUI_CPP_WRAPPER
    if (auto* transfer = event.dataTransfer()) transfer->setData(format, data);
#else
    if (auto* drag = dynamic_cast<DragEvent*>(&event)) {
        if (auto* transfer = drag->dataTransfer()) transfer->setData(format, data);
    }
#endif
}

inline std::string dragData(Event& event, const std::string& format) {
#ifdef KUI_CPP_WRAPPER
    if (auto* transfer = event.dataTransfer()) return transfer->getData(format);
#else
    if (auto* drag = dynamic_cast<DragEvent*>(&event)) {
        if (auto* transfer = drag->dataTransfer()) return transfer->getData(format);
    }
#endif
    return {};
}

// 外部文件拖放：从操作系统（资源管理器 / Finder / 文件管理器）拖进窗口的文件与文件夹，drop 事件里的完整 UTF-8 路径列表；
// 不是拖放事件、或这次拖放没有带文件（页面内部的文字拖放）时是空列表。原生 API 里是 DragEvent::dataTransfer()->files()，Wrapper 里是 Event::dataTransfer()->files()。
inline std::vector<std::string> dragFiles(Event& event) {
    std::vector<std::string> result;
#ifdef KUI_CPP_WRAPPER
    if (auto* transfer = event.dataTransfer()) result.assign(transfer->files().begin(), transfer->files().end());
#else
    if (auto* drag = dynamic_cast<DragEvent*>(&event)) {
        if (auto* transfer = drag->dataTransfer()) result.assign(transfer->files().begin(), transfer->files().end());
    }
#endif
    return result;
}

inline std::string environmentValue(const char* name) {
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t size = 0;
    if (_dupenv_s(&value, &size, name) != 0 || !value) return {};
    std::string result(value);
    std::free(value);
    return result;
#else
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string();
#endif
}

// 示例的测试开关，与 C / Go / Rust 运行器、API 巡览是同一个：设了环境变量 KUI_EXAMPLE_DEVTOOLS_PORT=<端口> 才生效，
// 给窗口绑一个脚本引擎、页面加载后启动 DevTools，scripts/verify_example_ports.py 才能点击、读回 DOM。没设时什么都不做。
// 用法：建窗口后 `kui::examples::TestHooks hooks(*window);`，页面加载后 `hooks.start();`。
// 多窗口示例给每个窗口各建一个：第 N 个窗口（创建顺序，1 起）的 DevTools 端口是 KUI_EXAMPLE_DEVTOOLS_PORT + N - 1，
// 与 C / Go / Rust 运行器的约定一致（scripts/verify_example_ports.py 的 in_window 步骤按这个端口连第 N 个窗口）。
class TestHooks {
public:
    // bindScript 为假时不给窗口绑脚本引擎：示例自己要用脚本引擎（页面里有 Lua 脚本）时由它自己建，两个引擎不能同时绑一个窗口。
    explicit TestHooks(Window& window, int index = 1, bool bindScript = true)
        : window_(window), index_(index < 1 ? 1 : index) {
        if (!bindScript) return;
        if (environmentValue("KUI_EXAMPLE_DEVTOOLS_PORT").empty()) return;
#ifdef KUI_HAS_SCRIPTING
        script_ = ScriptEngine::create();
        if (script_) {
            script_->bindDocument(window.document());
            window.setScriptEngine(script_.get());
        }
#endif
    }

    void start() {
        const std::string port = environmentValue("KUI_EXAMPLE_DEVTOOLS_PORT");
        if (!port.empty()) window_.startDevTools(static_cast<u16>(std::atoi(port.c_str()) + index_ - 1));
    }

private:
    Window& window_;
    int index_ = 1;
#ifdef KUI_HAS_SCRIPTING
    decltype(ScriptEngine::create()) script_;
#endif
};

// 窗口是否接受鼠标和键盘（模态对话框打开期间把它的父窗口禁用）。只有 Windows 有这个概念：Wrapper 的 Window 有 setEnabled()，
// 原生 C++ 的 Window 没有，直接对原生句柄调 EnableWindow；其它平台没有等价物，什么也不做并返回 false（示例改用页面内的遮罩）。
// 恢复父窗口要在子窗口销毁之前做，系统才会把激活交还给父窗口。
inline bool setWindowEnabled(Window& window, bool enabled) {
#ifdef _WIN32
#ifdef KUI_CPP_WRAPPER
    window.setEnabled(enabled);
#else
    EnableWindow(static_cast<HWND>(window.nativeHandle()), enabled ? TRUE : FALSE);
#endif
    return true;
#else
    (void)window;
    (void)enabled;
    return false;
#endif
}

inline std::string readTextFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return {};
    std::ostringstream stream;
    stream << input.rdbuf();
    return stream.str();
}

// ---- 无障碍树（a11y 示例）-------------------------------------------------------------------------
// 引擎自己建的可访问性树：CDP 的 Accessibility.getFullAXTree，进程内执行（不开 DevTools 服务器）。原生用 DevToolsServer 挂到文档上
// 派发一条命令（dispatchCommandForTest），Wrapper 与 C / Go / Rust 用 kui_devtools_dispatch_command（Document::dispatchDevToolsCommand）。
// 返回的 JSON 里 nodes 是按文档顺序（深度优先）排的扁平数组：nodeId 从 1 起连续，parentId 指向父元素（0 = 没有），每个对象的值都是
// 字符串 / 数字 / 布尔，没有嵌套，所以下面的解析只做「找键、读值」。role 为 none 表示没有可访问性角色（普通 div / span）。
struct AxNode {
    int id = 0;
    int parent = 0;
    std::string role;
    std::string name;
    bool hidden = false;
    bool selected = false;
    bool checked = false;
    bool expanded = false;
    double valueNow = 0;
    double valueMin = 0;
    double valueMax = 0;
    int level = 0;
};

inline std::string accessibilityTreeJson(Document& document) {
    const std::string command = "{\"id\":1,\"method\":\"Accessibility.getFullAXTree\",\"params\":{}}";
#ifdef KUI_CPP_WRAPPER
    return document.dispatchDevToolsCommand(command);
#else
    DevToolsServer server;
    server.attach(&document);
    std::string response = server.dispatchCommandForTest(command);
    server.detach();
    return response;
#endif
}

// 一个 {...} 对象文本里 "key": 后面的原始值起点（找不到返回 npos）。
inline std::size_t axValueStart(const std::string& object, const char* key) {
    const std::string needle = std::string("\"") + key + "\":";
    const auto at = object.find(needle);
    return at == std::string::npos ? at : at + needle.size();
}

inline std::string axString(const std::string& object, const char* key) {
    std::size_t i = axValueStart(object, key);
    if (i == std::string::npos || i >= object.size() || object[i] != '"') return {};
    std::string out;
    for (++i; i < object.size() && object[i] != '"'; ++i) {
        if (object[i] == '\\' && i + 1 < object.size()) {
            ++i;
            out += object[i] == 'n' ? '\n' : object[i] == 't' ? '\t' : object[i];
        } else {
            out += object[i];
        }
    }
    return out;
}

inline double axNumber(const std::string& object, const char* key) {
    const std::size_t i = axValueStart(object, key);
    return i == std::string::npos ? 0.0 : std::atof(object.c_str() + i);
}

inline bool axBool(const std::string& object, const char* key) {
    const std::size_t i = axValueStart(object, key);
    return i != std::string::npos && object.compare(i, 4, "true") == 0;
}

// 读整棵无障碍树（按 nodeId 升序，即文档顺序）。
inline std::vector<AxNode> readAccessibilityTree(Document& document) {
    const std::string json = accessibilityTreeJson(document);
    std::vector<AxNode> nodes;
    const std::string marker = "{\"nodeId\":";
    std::size_t at = json.find(marker);
    while (at != std::string::npos) {
        const std::size_t next = json.find(marker, at + 1);
        const std::string object = json.substr(at, next == std::string::npos ? std::string::npos : next - at);
        AxNode node;
        node.id = static_cast<int>(axNumber(object, "nodeId"));
        node.parent = static_cast<int>(axNumber(object, "parentId"));
        node.role = axString(object, "role");
        node.name = axString(object, "name");
        node.hidden = axBool(object, "hidden");
        node.selected = axBool(object, "selected");
        node.checked = axBool(object, "checked");
        node.expanded = axBool(object, "expanded");
        node.valueNow = axNumber(object, "valueNow");
        node.valueMin = axNumber(object, "valueMin");
        node.valueMax = axNumber(object, "valueMax");
        node.level = static_cast<int>(axNumber(object, "level"));
        nodes.push_back(std::move(node));
        at = next;
    }
    return nodes;
}

} // namespace kui::examples
