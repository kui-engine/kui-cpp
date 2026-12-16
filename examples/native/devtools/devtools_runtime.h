#pragma once

// devtools 组示例共用的小辅助（母版 C++ 与 Wrapper 同源编译，所以只用两边都有的 API）。
//   * devToolsCommand：把一条 CDP 命令（method + 参数 JSON）在进程内派发给文档，返回响应的原始 JSON。
//     原生 C++ 用文档上临时挂的 DevToolsServer::dispatchCommandForTest，Wrapper 用 Document::dispatchDevToolsCommand；
//     都不经过网络，也不要求 DevTools 服务器正在运行（服务器只是让外部工具也能连上同一份数据）。
//   * 一组只读 JSON 的小函数：DevTools 的响应是「键值都是字符串 / 数字 / 布尔的扁平对象」组成的数组，不需要完整的 JSON 解析器。
//   * ensureDevTools：窗口的 DevTools 服务器没起就起（端口 0 = 自动分配）。验证脚本设了环境变量时运行器 / TestHooks 已经按指定端口起好了，
//     startDevTools 对已经在运行的服务器直接返回它，所以示例总是可以放心调用。
// 页面上不展示带访问令牌的完整地址（令牌等于钥匙）；示例只展示端口、客户端数与「不带令牌的」本机地址。

#include <kui/kui.h>

#include <string>
#include <vector>

#include "../common/demo_runtime.h"

namespace kui::examples::devtools {

inline std::string devToolsCommand(Window& window, const std::string& method, const std::string& params = "{}") {
    const std::string command = "{\"id\":1,\"method\":\"" + method + "\",\"params\":" + params + "}";
#ifdef KUI_CPP_WRAPPER
    return window.document()->dispatchDevToolsCommand(command);
#else
    // 每次在文档上临时挂一个服务器派发：与 C ABI 的 kui_devtools_dispatch_command（Wrapper / C / Go / Rust 都走它）同一个做法，
    // 所以五种实现读到的数据相同（临时服务器没有脚本引擎，Performance.snapshot 里就没有 luaMemoryBytes）。
    DevToolsServer server;
    server.attach(window.document());
    std::string response = server.dispatchCommandForTest(command);
    server.detach();
    return response;
#endif
}

// ---- 扁平 JSON 的读法 -----------------------------------------------------------------------------------

// 一个 JSON 字符串字面量（text[pos] 是起始引号）解码成普通文字，end 返回结束引号之后的位置。
inline std::string decodeJsonString(const std::string& text, std::size_t pos, std::size_t* end = nullptr) {
    std::string out;
    std::size_t i = pos + 1;
    while (i < text.size() && text[i] != '"') {
        if (text[i] == '\\' && i + 1 < text.size()) {
            const char next = text[i + 1];
            i += 2;
            switch (next) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'u': {
                    // \uXXXX（含代理对）→ UTF-8。
                    auto hex4 = [&](std::size_t at) {
                        unsigned value = 0;
                        for (int k = 0; k < 4 && at + k < text.size(); ++k) {
                            const char c = text[at + k];
                            value = value * 16 + (c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0');
                        }
                        return value;
                    };
                    unsigned code = hex4(i);
                    i += 4;
                    if (code >= 0xD800 && code < 0xDC00 && i + 6 <= text.size() && text[i] == '\\' && text[i + 1] == 'u') {
                        const unsigned low = hex4(i + 2);
                        code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                        i += 6;
                    }
                    if (code < 0x80) {
                        out += static_cast<char>(code);
                    } else if (code < 0x800) {
                        out += static_cast<char>(0xC0 | (code >> 6));
                        out += static_cast<char>(0x80 | (code & 0x3F));
                    } else if (code < 0x10000) {
                        out += static_cast<char>(0xE0 | (code >> 12));
                        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                        out += static_cast<char>(0x80 | (code & 0x3F));
                    } else {
                        out += static_cast<char>(0xF0 | (code >> 18));
                        out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
                        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                        out += static_cast<char>(0x80 | (code & 0x3F));
                    }
                    break;
                }
                default: out += next; break;   // \" \\ \/
            }
        } else {
            out += text[i++];
        }
    }
    if (end) *end = i < text.size() ? i + 1 : i;
    return out;
}

// 从 from（数组的 '[' 所在位置）起，把数组里每个 {...} 对象的原文切出来，遇到数组结束的 ']' 为止；字符串里的花括号不算。
// 响应里数组前面的部分（{"id":1,"result":{"messages":）由调用方用 find 跳过。
inline std::vector<std::string> splitObjects(const std::string& text, std::size_t from) {
    std::vector<std::string> objects;
    int depth = 0;
    std::size_t start = std::string::npos;
    bool inString = false;
    for (std::size_t i = from; i < text.size(); ++i) {
        const char c = text[i];
        if (inString) {
            if (c == '\\') ++i;
            else if (c == '"') inString = false;
            continue;
        }
        if (c == '"') {
            inString = true;
        } else if (c == '{') {
            if (depth == 0) start = i;
            ++depth;
        } else if (c == '}') {
            --depth;
            if (depth == 0 && start != std::string::npos) {
                objects.push_back(text.substr(start, i - start + 1));
                start = std::string::npos;
            }
        } else if (c == ']' && depth == 0 && i > from) {
            break;
        }
    }
    return objects;
}

// 响应里名叫 key 的数组（"key":[...]）的每个对象；没有这个数组返回空。
inline std::vector<std::string> arrayObjects(const std::string& response, const std::string& key) {
    const std::string needle = "\"" + key + "\":[";
    const std::size_t at = response.find(needle);
    if (at == std::string::npos) return {};
    return splitObjects(response, at + needle.size() - 1);
}

// 一个扁平对象里 "key": 后面的值起点（跳过空白）；找不到返回 npos。只认键本身（前面是引号、后面是引号冒号）。
inline std::size_t jsonValueStart(const std::string& object, const std::string& key) {
    const std::string needle = "\"" + key + "\":";
    std::size_t at = 0;
    while ((at = object.find(needle, at)) != std::string::npos) {
        // 必须是键而不是别的字符串里的内容：前一个非空白字符是 { 或 ,。
        std::size_t before = at;
        while (before > 0 && (object[before - 1] == ' ')) --before;
        if (before == 0 || object[before - 1] == '{' || object[before - 1] == ',') {
            std::size_t value = at + needle.size();
            while (value < object.size() && object[value] == ' ') ++value;
            return value;
        }
        at += needle.size();
    }
    return std::string::npos;
}

// 响应 {"id":1,"result":…} 里 result 之后的部分（让后面按键名找值时不会撞上外层的 "id"）；没有 result 就原样返回。
inline std::string resultOf(const std::string& response) {
    const std::size_t at = response.find("\"result\":");
    return at == std::string::npos ? response : response.substr(at + 9);
}

// 一个 JSON 字符串字面量的内容（转义 " \ 与控制字符），不含两侧引号。
inline std::string jsonEscape(const std::string& text) {
    std::string out;
    for (const char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c; break;
        }
    }
    return out;
}

// "key":[1.5,2,3] 这样的数字数组；找不到返回空。
inline std::vector<double> jsonNumbers(const std::string& object, const std::string& key) {
    std::vector<double> values;
    const std::size_t at = jsonValueStart(object, key);
    if (at == std::string::npos || at >= object.size() || object[at] != '[') return values;
    const char* cursor = object.c_str() + at + 1;
    while (*cursor && *cursor != ']') {
        char* end = nullptr;
        const double value = std::strtod(cursor, &end);
        if (end == cursor) break;
        values.push_back(value);
        cursor = end;
        while (*cursor == ',' || *cursor == ' ') ++cursor;
    }
    return values;
}

inline std::string jsonString(const std::string& object, const std::string& key) {
    const std::size_t at = jsonValueStart(object, key);
    if (at == std::string::npos || at >= object.size() || object[at] != '"') return {};
    return decodeJsonString(object, at);
}

inline double jsonNumber(const std::string& object, const std::string& key, double fallback = 0) {
    const std::size_t at = jsonValueStart(object, key);
    if (at == std::string::npos) return fallback;
    const char* begin = object.c_str() + at;
    char* end = nullptr;
    const double value = std::strtod(begin, &end);
    return end == begin ? fallback : value;
}

// ---- DevTools 服务器 -------------------------------------------------------------------------------------

// 窗口的 DevTools 服务器没起就起（端口 0 = 自动挑一个空闲的）；返回端口，起不来返回 0。
inline unsigned ensureDevTools(Window& window, u16 port = 0) {
    if (auto* server = window.startDevTools(port)) return server->port();
    return 0;
}

// 服务器当前的端口与已连接的客户端数（没起就是 0 / 0）。
struct DevToolsState {
    bool running = false;
    unsigned port = 0;
    unsigned clients = 0;
};
inline DevToolsState devToolsState(Window& window) {
    DevToolsState state;
    if (auto* server = window.devToolsServer()) {
        state.running = server->isRunning();
        if (state.running) {
            state.port = server->port();
            state.clients = server->clientCount();
        }
    }
    return state;
}

// 页面上展示的本机地址：不含访问令牌（带令牌的完整地址等于钥匙，不往页面或日志里写）。
inline std::string localAddress(unsigned port) { return "http://127.0.0.1:" + std::to_string(port) + "/"; }

// 页面角上 id 为 devState 的标签：「DevTools :端口 · N client(s)」，服务器没在运行时写 DevTools is not running。
inline void renderDevToolsTag(Window& window) {
    auto* tag = window.document()->getElementById("devState");
    if (!tag) return;
    const DevToolsState state = devToolsState(window);
    if (!state.running) {
        tag->setClassName("kx-tag kx-tag-danger");
        tag->setTextContent("DevTools is not running");
        return;
    }
    tag->setClassName(state.clients > 0 ? "kx-tag kx-tag-success" : "kx-tag kx-tag-accent");
    tag->setTextContent("DevTools :" + std::to_string(state.port) + " · " + std::to_string(state.clients) +
                        (state.clients == 1 ? " client" : " clients"));
}

}  // namespace kui::examples::devtools
