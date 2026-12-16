// KUI Quick Start — HTTP Client：不开窗口，建一个 HTTP 客户端、设 User-Agent；命令行给了 URL 才同步 GET 一次，把状态码、类型与
// 正文第一行写进页面（程序旁 assets/quickstart/07_http_client/page.html，加载进一个文档）并逐行打印。**默认不联网**：不带参数只建客户端。
// 退出码：没给 URL 或拿到了回应（任何状态码）0，传输失败（连不上、超时）1，找不到页面 2。
//
// 单文件、只用公开 API（<kui/kui.h> 与 HTTP 客户端的公开头）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份，两边写法相同。
// 传输失败不抛异常，写在回应的 error 里（状态码 0）；Wrapper 的其他错误会抛异常，所以整段放在 try 里。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/07_http_client/，打印的每一行与这里一字不差（同一份用例核对五种语言的输出）。
#include <kui/kui.h>
#include <kui/net/http_client.h>

#include <algorithm>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>

namespace {

kui::Document* g_doc = nullptr;

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

int run(const std::filesystem::path& page, int argc, char** argv) {
    auto doc = kui::Document::create();
    g_doc = doc.get();
    doc->loadFile(utf8(page));
    std::printf("page loaded: assets/quickstart/07_http_client/page.html\n");

    kui::HttpClient client;
    client.setUserAgent("kui-quickstart/1.0");   // 之后这个客户端的每个请求都带这个 User-Agent

    if (argc < 2) {
        setText("status", "not requested");
        std::printf("HTTP client ready. Pass a URL to fetch it.\n");
        std::printf("PASS\n");
        return 0;
    }

    const std::string url = argv[1];
    setText("url", url);
    const kui::HttpClient::Response response = client.fetchSync(url, 10.0);   // 阻塞到回应或超时（10 秒）
    if (!response.error.empty()) {
        setText("status", "failed: " + response.error);
        std::printf("HTTP request failed: %s\n", response.error.c_str());
        return 1;
    }
    const std::string body(response.body.begin(), response.body.end());
    const std::string head = body.substr(0, std::min<std::size_t>(body.find('\n'), 60));   // 第一行，最多 60 个字节
    setText("status", std::to_string(response.statusCode));
    setText("type", response.contentType);
    setText("body", head);

    std::printf("HTTP status: %d\n", response.statusCode);
    std::printf("Content-Type: %s\n", response.contentType.c_str());
    std::printf("Body bytes: %zu\n", body.size());
    std::printf("Body starts with: %s\n", head.c_str());
    std::printf("PASS\n");
    return 0;
}

// 页面随程序分发：可执行文件旁 assets/quickstart/07_http_client/page.html（共享样式在 assets/_shared/）。
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/07_http_client/page.html";
    for (const auto& base : {std::filesystem::absolute(argv0).parent_path(), std::filesystem::current_path()}) {
        if (std::filesystem::is_regular_file(base / relative)) return base / relative;
    }
    return {};
}

} // namespace

int main(int argc, char** argv) {
    const std::filesystem::path page = findPage(argv[0]);
    if (page.empty()) {
        std::fprintf(stderr, "page not found: assets/quickstart/07_http_client/page.html\n");
        return 2;
    }
    try {
        return run(page, argc, argv);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAILED: %s\n", error.what());
        return 1;
    }
}
