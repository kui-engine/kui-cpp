// File Explorer：浏览真实的文件系统——地址栏、上一级、刷新、快捷位置、显示隐藏文件、所选项的详情（大小、修改时间、属性），
// 读不了的文件夹按原因显示（找不到 / 无权限 / 不是文件夹），不会显示成空文件夹。页面（同目录 page.html，各语言共用）只负责样子，没有脚本。
// 与 native/showcase/03_file_browser（虚拟文件树：历史、收藏、网格 / 列表、过滤）的分工：这里只做真实文件系统才有的东西。
//
// C ABI 没有文件系统接口，C / Go / Rust 各用自己的标准库；为了同一份用例在四种语言里都成立，下面这些规则四种语言写成同一套：
// - 路径是 UTF-8 字符串，由本文件的几个小函数处理（不交给各语言的路径库）：分隔符 Windows 是 '\\'（'/' 一律换成 '\\'）、其它平台是 '/'；
//   去掉末尾的分隔符（根除外，"C:" 补成 "C:\\"）；根的长度：Windows "X:\\" 为 3、以两个分隔符开头为 2、以一个开头为 1，其它平台以 '/' 开头为 1；
//   上一级 = 截到最后一个分隔符（截到根以内就是根），根没有上一级；地址栏里的相对路径接在当前文件夹后面。
// - 起始文件夹：环境变量 KUI_EXAMPLE_START_DIR，没设时是 Home（Windows USERPROFILE，其它 HOME），再没有就是根（"C:\\" / "/"）。
// - 快捷位置依次是 Start folder（只在设了 KUI_EXAMPLE_START_DIR 时）、Home、Desktop（Home 下的 Desktop）、Documents（Home 下的 Documents）、
//   Temp（Windows TEMP 再 TMP，其它 TMPDIR，再没有是 /tmp）、Root（起始文件夹的根；Windows 只认带盘符的）；不是现存文件夹的不列出来。
//   Desktop / Documents 按 Home 下的同名文件夹取，Windows 上被 OneDrive 等重定向时不准（README 写明）。
// - 条目类型跟随链接（stat）：文件夹 / 文件；stat 失败的条目照样列出，类型 Unknown，不中断整个列表。
//   排序：文件夹在前，名字按 ASCII 不分大小写（只折叠 A～Z），相同再按原字节。
// - 隐藏：名字以 '.' 开头，Windows 上另加条目本身（不跟随链接）的 FILE_ATTRIBUTE_HIDDEN；默认不显示，勾 Hidden files 才显示。只读只对文件判断：
//   Windows FILE_ATTRIBUTE_READONLY，其它平台三组写权限都没有。
// - 一次最多列 500 项（大文件夹全建 DOM 太慢），状态栏写明「只显示前 500 项」。
// - 大小：小于 1024 是「N B」，再往上按 1024 进位一位小数的 KB / MB / GB；修改时间：本地时间「YYYY-MM-DD HH:MM」。
// - 读不了的文件夹按操作系统的错误码分三类写死英文（不用各语言的系统错误文字）：找不到（Windows 2 / 3 / 15 / 53 / 67 / 123 / 161，
//   其它 ENOENT / ENOTDIR）→ Folder not found；Windows 5、其它 EACCES / EPERM → Access denied；其余 → Cannot read this folder；
//   路径存在但不是文件夹 → Not a folder。错误时列表清空、显示错误与路径，Up / Refresh 照常可用。
// - 单击一行选中它、底栏显示详情；双击文件夹（或选中文件夹后按 Open）进入；文件只看详情，不调用别的程序打开。
//   换选中项只改新旧两行的 class，不重画列表（重画会把点击目标摘出文档，紧跟着的 dblclick 就丢了）；
//   刷新与切换隐藏文件之后，同名的条目仍保持选中。
#include <kui/kui.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "../../native/common/demo_runtime.h"

namespace fs = std::filesystem;

namespace {

constexpr const char* kEntryId = "apps/file_explorer";
constexpr std::size_t kMaxRows = 500;

#ifdef _WIN32
constexpr char kSep = '\\';
#else
constexpr char kSep = '/';
#endif

enum class Kind { Folder, File, Unknown };

struct Entry {
    std::string name;
    Kind kind = Kind::Unknown;
    std::uintmax_t size = 0;
    std::time_t modified = 0;
    bool hidden = false;
    bool readOnly = false;
};

struct Place {
    std::string name;
    std::string path;
};

kui::Document* g_doc = nullptr;
std::string g_current;
std::vector<Entry> g_entries;   // 整个文件夹（排好序）
std::vector<std::size_t> g_rows; // 页面上的行 → g_entries 的下标（过滤隐藏、截到 500 之后）
std::string g_selected;          // 选中项的名字（空 = 没有选中）
std::string g_error;             // 读不了时的错误标题（空 = 正常）
std::vector<Place> g_places;

// ---- 路径（四种语言同一套规则，见文件头）----------------------------------------------------------------------------

bool isSep(char c) {
#ifdef _WIN32
    return c == '\\' || c == '/';
#else
    return c == '/';
#endif
}

std::size_t rootLength(const std::string& p) {
#ifdef _WIN32
    if (p.size() >= 3 && p[1] == ':' && isSep(p[2])) return 3;
    if (p.size() >= 2 && isSep(p[0]) && isSep(p[1])) return 2;
#endif
    return !p.empty() && isSep(p[0]) ? 1 : 0;
}

bool isAbsolute(const std::string& p) {
#ifdef _WIN32
    if (p.size() >= 2 && p[1] == ':') return true;
#endif
    return !p.empty() && isSep(p[0]);
}

std::string normalize(std::string p) {
#ifdef _WIN32
    std::replace(p.begin(), p.end(), '/', '\\');
    if (p.size() == 2 && p[1] == ':') p += '\\';
#endif
    while (p.size() > rootLength(p) && isSep(p.back())) p.pop_back();
    return p;
}

std::string join(const std::string& base, const std::string& name) {
    if (base.empty()) return name;
    return isSep(base.back()) ? base + name : base + kSep + name;
}

// 上一级；根（或没有分隔符）返回空串。
std::string parentOf(const std::string& p) {
    const std::size_t root = rootLength(p);
    if (p.size() <= root) return {};
    const std::size_t cut = p.find_last_of(kSep);
    if (cut == std::string::npos) return {};
    return cut < root ? p.substr(0, root) : p.substr(0, cut);
}

std::string rootOf(const std::string& p) {
#ifdef _WIN32
    return p.size() >= 3 && p[1] == ':' && isSep(p[2]) ? p.substr(0, 3) : std::string();
#else
    return "/";
#endif
}

fs::path toPath(const std::string& utf8) {
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(utf8.begin(), utf8.end()));
#else
    return fs::u8path(utf8);
#endif
}

std::string nameText(const fs::path& path) { return kui::examples::utf8PathText(path.filename()); }

// ---- 读文件系统 ----------------------------------------------------------------------------------------------------

// 操作系统错误码 → 错误标题（见文件头）。
std::string errorTitle(int code) {
#ifdef _WIN32
    switch (code) {
    case 2: case 3: case 15: case 53: case 67: case 123: case 161: return "Folder not found";
    case 5: return "Access denied";
    default: return "Cannot read this folder";
    }
#else
    if (code == ENOENT || code == ENOTDIR) return "Folder not found";
    if (code == EACCES || code == EPERM) return "Access denied";
    return "Cannot read this folder";
#endif
}

std::time_t toTimeT(fs::file_time_type t) {
#if defined(__cpp_lib_chrono) && __cpp_lib_chrono >= 201907L
    return std::chrono::system_clock::to_time_t(std::chrono::clock_cast<std::chrono::system_clock>(t));
#else
    const auto sys = std::chrono::system_clock::now() + std::chrono::duration_cast<std::chrono::system_clock::duration>(
                                                           t - fs::file_time_type::clock::now());
    return std::chrono::system_clock::to_time_t(sys);
#endif
}

// 条目本身（不跟随链接）的隐藏属性：只有 Windows 有。
bool hiddenAttribute(const std::string& path) {
#ifdef _WIN32
    const DWORD attributes = GetFileAttributesW(toPath(path).wstring().c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_HIDDEN) != 0;
#else
    (void)path;
    return false;
#endif
}

bool isFolder(const std::string& path) {
    std::error_code ec;
    return fs::is_directory(fs::status(toPath(path), ec)) && !ec;
}

Entry readEntry(const std::string& folder, const std::string& name) {
    Entry entry;
    entry.name = name;
    const std::string full = join(folder, name);
    const fs::path path = toPath(full);
    entry.hidden = (!name.empty() && name[0] == '.') || hiddenAttribute(full);
    std::error_code ec;
    const fs::file_status status = fs::status(path, ec);   // 跟随链接
    if (ec || status.type() == fs::file_type::not_found) return entry;  // Unknown
    entry.kind = fs::is_directory(status) ? Kind::Folder : Kind::File;
    if (entry.kind == Kind::File) {
        const std::uintmax_t size = fs::file_size(path, ec);
        entry.size = ec ? 0 : size;
        constexpr auto writable = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;
        entry.readOnly = (status.permissions() & writable) == fs::perms::none;
    }
    const auto time = fs::last_write_time(path, ec);
    if (!ec) entry.modified = toTimeT(time);
    return entry;
}

// ASCII 不分大小写比较，相同再按原字节。
bool nameLess(const std::string& a, const std::string& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        unsigned char x = static_cast<unsigned char>(a[i]);
        unsigned char y = static_cast<unsigned char>(b[i]);
        if (x >= 'A' && x <= 'Z') x = static_cast<unsigned char>(x + 32);
        if (y >= 'A' && y <= 'Z') y = static_cast<unsigned char>(y + 32);
        if (x != y) return x < y;
    }
    if (a.size() != b.size()) return a.size() < b.size();
    return a < b;
}

// 读当前文件夹：成功时填 g_entries、清 g_error；失败时 g_entries 为空、g_error 是错误标题。
void readFolder() {
    g_entries.clear();
    g_error.clear();
    const fs::path path = toPath(g_current);
    std::error_code ec;
    const fs::file_status status = fs::status(path, ec);
    if (ec || status.type() == fs::file_type::not_found) {
        g_error = ec ? errorTitle(ec.value()) : "Folder not found";
        return;
    }
    if (!fs::is_directory(status)) {
        g_error = "Not a folder";
        return;
    }
    fs::directory_iterator it(path, ec);
    if (ec) {
        g_error = errorTitle(ec.value());
        return;
    }
    for (; it != fs::directory_iterator(); it.increment(ec)) {
        if (ec) break;
        g_entries.push_back(readEntry(g_current, nameText(it->path())));
    }
    std::sort(g_entries.begin(), g_entries.end(), [](const Entry& a, const Entry& b) {
        const bool fa = a.kind == Kind::Folder;
        const bool fb = b.kind == Kind::Folder;
        if (fa != fb) return fa;
        return nameLess(a.name, b.name);
    });
}

// ---- 显示 ----------------------------------------------------------------------------------------------------------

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

std::string sizeText(std::uintmax_t bytes) {
    if (bytes < 1024) return std::to_string(bytes) + " B";
    // 整数算一位小数、逢 0.05 进位（不用浮点格式化：各语言对恰好一半的舍入规则不同，1280 B = 1.25 KB 就会分歧）。
    const char* units[] = {"KB", "MB", "GB"};
    std::uintmax_t divisor = 1024;
    int unit = 0;
    while (unit < 2 && bytes >= divisor * 1024) {
        divisor *= 1024;
        ++unit;
    }
    const std::uintmax_t tenths = (bytes * 10 + divisor / 2) / divisor;
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " " + units[unit];
}

// 本地时间的日期与时分（「YYYY-MM-DD」、「HH:MM」）。
void localParts(std::time_t t, std::string& date, std::string& clock) {
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char d[16];
    char c[8];
    std::snprintf(d, sizeof d, "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    std::snprintf(c, sizeof c, "%02d:%02d", tm.tm_hour, tm.tm_min);
    date = d;
    clock = c;
}

std::string typeText(const Entry& entry) {
    if (entry.kind == Kind::Folder) return "Folder";
    if (entry.kind == Kind::Unknown) return "Unknown";
    const std::size_t dot = entry.name.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == entry.name.size()) return "File";
    std::string ext = entry.name.substr(dot + 1);
    for (char& c : ext)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    return ext + " file";
}

std::string attributesText(const Entry& entry) {
    std::string text;
    if (entry.hidden) text = "hidden";
    if (entry.readOnly) text += text.empty() ? "read-only" : ", read-only";
    return text.empty() ? "none" : text;
}

std::string plural(std::size_t n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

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

bool showHidden() { return kui::examples::controlChecked(byId("showHidden")); }

const Entry* selectedEntry() {
    if (g_selected.empty()) return nullptr;
    for (std::size_t index : g_rows)
        if (g_entries[index].name == g_selected) return &g_entries[index];
    return nullptr;
}

void renderDetails() {
    const Entry* entry = selectedEntry();
    if (!entry) {
        setText("selName", "Nothing selected");
        setText("selType", "\xE2\x80\x94");
        setText("selSize", "\xE2\x80\x94");
        setText("selDate", "\xE2\x80\x94");
        setText("selClock", "");
        setText("selAttrs", "\xE2\x80\x94");
        setDisabled("openBtn", true);
        return;
    }
    setText("selName", entry->name);
    setText("selType", typeText(*entry));
    setText("selSize", entry->kind == Kind::File ? sizeText(entry->size) : "\xE2\x80\x94");
    if (entry->kind == Kind::Unknown) {
        setText("selDate", "\xE2\x80\x94");
        setText("selClock", "");
    } else {
        std::string date, clock;
        localParts(entry->modified, date, clock);
        setText("selDate", date);
        setText("selClock", clock);
    }
    setText("selAttrs", attributesText(*entry));
    setDisabled("openBtn", entry->kind != Kind::Folder);
}

std::string rowClass(const Entry& entry) {
    std::string cls = entry.kind == Kind::Folder ? "row dir" : entry.kind == Kind::File ? "row file" : "row unknown";
    if (entry.hidden) cls += " hidden-item";
    if (entry.name == g_selected) cls += " selected";
    return cls;
}

// 换选中项只改两行的 class、不重画列表：重画会把这次点击的目标摘出文档，紧跟在 click 后面派发的 dblclick（同一次按下）就到不了列表上。
void select(const std::string& name) {
    const std::string old = g_selected;
    g_selected = name;
    for (std::size_t row = 0; row < g_rows.size(); ++row) {
        const Entry& entry = g_entries[g_rows[row]];
        if (entry.name != old && entry.name != name) continue;
        if (auto* element = g_doc->querySelector("#list .row[data-index=\"" + std::to_string(row) + "\"]"))
            element->setAttribute("class", rowClass(entry));
    }
    renderDetails();
}

// 列表、错误 / 空文件夹提示与状态栏；选中项按名字保留（不在了就取消选中）。
void renderList() {
    const bool hiddenShown = showHidden();
    g_rows.clear();
    std::size_t folders = 0, files = 0, hidden = 0, visible = 0;
    for (std::size_t i = 0; i < g_entries.size(); ++i) {
        const Entry& entry = g_entries[i];
        if (entry.hidden && !hiddenShown) {
            ++hidden;
            continue;
        }
        ++visible;
        if (entry.kind == Kind::Folder)
            ++folders;
        else
            ++files;
        if (g_rows.size() < kMaxRows) g_rows.push_back(i);
    }
    if (!selectedEntry()) g_selected.clear();

    std::string html;
    for (std::size_t row = 0; row < g_rows.size(); ++row) {
        const Entry& entry = g_entries[g_rows[row]];
        const std::string cls = rowClass(entry);
        std::string time;
        if (entry.kind != Kind::Unknown) {
            std::string date, clock;
            localParts(entry.modified, date, clock);
            time = date + " " + clock;
        }
        html += "<div class=\"" + cls + "\" data-index=\"" + std::to_string(row) + "\" role=\"listitem\"><span class=\"icon\"></span>" +
                "<span class=\"c-name\">" + escapeHtml(entry.name) + "</span><span class=\"c-type\">" + escapeHtml(typeText(entry)) +
                "</span><span class=\"c-size\">" + (entry.kind == Kind::File ? sizeText(entry.size) : std::string()) +
                "</span><span class=\"c-time\">" + time + "</span></div>";
    }
    if (auto* list = byId("list")) list->setInnerHTML(html);

    setAttr("error", "class", g_error.empty() ? "notice kx-hidden" : "notice");
    setText("errorTitle", g_error);
    setText("errorPath", g_error.empty() ? std::string() : g_current);
    setAttr("empty", "class", g_error.empty() && visible == 0 ? "notice" : "notice kx-hidden");

    if (!g_error.empty()) {
        setText("status", "Not available");
    } else {
        std::string status = plural(folders, "folder", "folders") + " \xC2\xB7 " + plural(files, "file", "files");
        if (hidden > 0) status += " \xC2\xB7 " + std::to_string(hidden) + " hidden";
        if (visible > g_rows.size()) status += " \xC2\xB7 showing the first " + std::to_string(kMaxRows);
        setText("status", status);
    }
    renderDetails();
}

void renderPlaces() {
    std::string html;
    for (std::size_t i = 0; i < g_places.size(); ++i) {
        html += "<button class=\"place" + std::string(g_places[i].path == g_current ? " active" : "") + "\" type=\"button\" data-index=\"" +
                std::to_string(i) + "\" title=\"" + escapeHtml(g_places[i].path) + "\">" + escapeHtml(g_places[i].name) + "</button>";
    }
    if (auto* places = byId("places")) places->setInnerHTML(html);
}

void navigate(const std::string& path) {
    g_current = normalize(path);
    g_selected.clear();
    kui::examples::setControlValue(byId("address"), g_current);
    setDisabled("upBtn", parentOf(g_current).empty());
    readFolder();
    renderList();
    renderPlaces();
}

void refresh() {
    readFolder();
    renderList();
}

void goToAddress() {
    std::string text = kui::examples::controlValue(byId("address"));
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string::npos) return;
    text = text.substr(first, text.find_last_not_of(" \t") - first + 1);
    navigate(isAbsolute(text) ? text : join(g_current, text));
}

void openSelected() {
    const Entry* entry = selectedEntry();
    if (entry && entry->kind == Kind::Folder) navigate(join(g_current, entry->name));
}

// 点击 / 双击的目标是某一行（行里的子元素不接鼠标），data-index 是 g_rows 的下标。
const Entry* rowOf(kui::Event& e) {
    auto* target = kui::examples::eventTarget(e);
    if (!target) return nullptr;
    const std::string index = target->getAttribute("data-index");
    if (index.empty()) return nullptr;
    const std::size_t row = static_cast<std::size_t>(std::stoul(index));
    return row < g_rows.size() ? &g_entries[g_rows[row]] : nullptr;
}

// 环境变量的 UTF-8 文字（Windows 上按宽字符读再转，_dupenv_s / getenv 给的是系统代码页，用户名带中文时路径就错了）。
std::string envText(const char* name) {
#ifdef _WIN32
    const std::wstring wide(name, name + std::char_traits<char>::length(name));
    std::vector<wchar_t> buffer(32768, L'\0');
    const DWORD length = GetEnvironmentVariableW(wide.c_str(), buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length >= buffer.size()) return {};
    std::string text = kui::examples::utf8PathText(fs::path(std::wstring(buffer.data(), length)));
    std::replace(text.begin(), text.end(), '/', '\\');   // utf8PathText 给的是通用写法（正斜杠），换回原样
    return text;
#else
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string();
#endif
}

void addPlace(const char* name, const std::string& path) {
    if (path.empty()) return;
    const std::string normal = normalize(path);
    if (isFolder(normal)) g_places.push_back({name, normal});
}

template <typename Fn>
void on(const char* id, const char* event, Fn fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event& e) { fn(e); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — File Explorer",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();
    g_doc = doc;

    // 起始文件夹与快捷位置（见文件头）。
    const std::string startEnv = envText("KUI_EXAMPLE_START_DIR");
#ifdef _WIN32
    const std::string home = envText("USERPROFILE");
    std::string temp = envText("TEMP");
    if (temp.empty()) temp = envText("TMP");
    const std::string fallbackRoot = "C:\\";
#else
    const std::string home = envText("HOME");
    std::string temp = envText("TMPDIR");
    if (temp.empty()) temp = "/tmp";
    const std::string fallbackRoot = "/";
#endif
    const std::string start = normalize(!startEnv.empty() ? startEnv : !home.empty() ? home : fallbackRoot);
    if (!startEnv.empty()) addPlace("Start folder", start);
    if (!home.empty()) {
        addPlace("Home", home);
        addPlace("Desktop", join(normalize(home), "Desktop"));
        addPlace("Documents", join(normalize(home), "Documents"));
    }
    addPlace("Temp", temp);
    addPlace("Root", rootOf(start));
    navigate(start);

    on("upBtn", "click", [](kui::Event&) {
        const std::string parent = parentOf(g_current);
        if (!parent.empty()) navigate(parent);
    });
    on("refreshBtn", "click", [](kui::Event&) { refresh(); });
    on("goBtn", "click", [](kui::Event&) { goToAddress(); });
    on("address", "keydown", [](kui::Event& e) {
        if (static_cast<kui::KeyboardEvent&>(e).key() == "Enter") goToAddress();
    });
    on("openBtn", "click", [](kui::Event&) { openSelected(); });
    on("showHidden", "change", [](kui::Event&) { renderList(); });
    on("list", "click", [](kui::Event& e) {
        const Entry* entry = rowOf(e);
        if (entry && entry->name != g_selected) select(entry->name);
    });
    on("list", "dblclick", [](kui::Event& e) {
        const Entry* entry = rowOf(e);
        if (entry && entry->kind == Kind::Folder) navigate(join(g_current, entry->name));
    });
    on("places", "click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        const std::string index = target ? target->getAttribute("data-index") : std::string();
        if (index.empty()) return;
        const std::size_t i = static_cast<std::size_t>(std::stoul(index));
        if (i < g_places.size()) navigate(g_places[i].path);
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    on("themeBtn", "click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
