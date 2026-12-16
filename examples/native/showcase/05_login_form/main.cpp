// 登录表单：宿主持有账号表（一个演示账号 ada@example.com，注册会再加）、登录状态与操作记录，页面上的每一段提示都是从表单内容现算出来的。
// 登录 / 注册 / 找回密码三个面板由宿主切换（hidden 属性），登录成功后换成会话面板。校验：邮箱去空格、转小写后要有一个 @、本地部分与带点的域名；密码不能为空；
// 注册要名字、未被占用的邮箱、至少 8 位且含字母与数字的密码、两次一致的确认——出错的字段在下面写一句话并标 aria-invalid，焦点移到第一个出错的字段。
// 登录连续输错三次后锁定（Sign in 禁用），找回密码成功才解锁；失败后密码框清空。显示 / 隐藏密码按钮把密码框的 type 在 password 与 text 之间切；记住我让退出登录后邮箱仍留在输入框里。
// 注册面板里随键入更新密码强度条与三条要求；第三方登录按钮只给一句「演示里没有」的提示。右边的操作记录只写邮箱与动作，键入的密码不会出现在页面文字或记录里。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/showcase/05_login_form";
constexpr int kInputCount = 7;
constexpr int kMaxAttempts = 3;

// 七个输入框的下标：错误文字存在 errs[下标]，页面里是 <id>Err。
const char* const kInputIds[kInputCount] = {"siEmail", "siPass", "suName", "suEmail", "suPass", "suConfirm", "fgEmail"};
const char* const kStrengthLabels[5] = {"Enter a password", "Weak", "Fair", "Good", "Strong"};
const char* const kStrengthClasses[5] = {"fill", "fill lvl1", "fill lvl2", "fill lvl3", "fill lvl4"};

struct Account {
    std::string name;
    std::string email;
    std::string pass;
};

struct State {
    kui::Document* doc = nullptr;
    std::vector<Account> accounts;
    std::string mode = "signin";  // signin / signup / forgot / session
    int failures = 0;
    bool locked = false;
    bool showPass = false;
    int session = -1;
    bool remembered = false;
    std::string msgClass;  // 空 = 不显示提示条
    std::string msgText;
    std::string errs[kInputCount];
    std::vector<std::string> log;
};

State g;

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id); }

void setText(const std::string& id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void setHidden(const char* id, bool hidden) {
    auto* element = byId(id);
    if (hidden) element->setAttribute("hidden", "");
    else element->removeAttribute("hidden");
}

std::string trim(const std::string& text) {
    std::size_t a = 0;
    std::size_t b = text.size();
    while (a < b && (text[a] == ' ' || text[a] == '\t')) ++a;
    while (b > a && (text[b - 1] == ' ' || text[b - 1] == '\t')) --b;
    return text.substr(a, b - a);
}

std::string lower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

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

// 一个 @、本地部分非空、域名至少 3 个字符且带点（不以点开头 / 结尾、没有连续的点），全串没有空白与控制字符。
bool validEmail(const std::string& email) {
    if (email.empty()) return false;
    for (unsigned char c : email) {
        if (c <= ' ' || c == 0x7f) return false;
    }
    const std::size_t at = email.find('@');
    if (at == std::string::npos || at == 0 || email.find('@', at + 1) != std::string::npos) return false;
    const std::string domain = email.substr(at + 1);
    if (domain.size() < 3 || domain.find('.') == std::string::npos) return false;
    if (domain.front() == '.' || domain.back() == '.' || domain.find("..") != std::string::npos) return false;
    return true;
}

bool hasLetter(const std::string& text) {
    for (char c : text) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return true;
    }
    return false;
}

bool hasDigit(const std::string& text) {
    for (char c : text) {
        if (c >= '0' && c <= '9') return true;
    }
    return false;
}

// 密码强度 0～4：满 8 位得 1 分，含字母 +1，含数字 +1，满 12 位 +1；不足 8 位时至多 1 分；空串 0 分。
int strengthOf(const std::string& pass) {
    if (pass.empty()) return 0;
    int score = (pass.size() >= 8 ? 1 : 0) + (hasLetter(pass) ? 1 : 0) + (hasDigit(pass) ? 1 : 0) + (pass.size() >= 12 ? 1 : 0);
    if (pass.size() < 8 && score > 1) score = 1;
    return score;
}

std::string firstName(const std::string& name) {
    const std::size_t space = name.find(' ');
    return space == std::string::npos ? name : name.substr(0, space);
}

std::string upperFirst(const std::string& name) {
    if (name.empty()) return "?";
    char c = name[0];
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return std::string(1, c);
}

std::string attemptsLeft(int left) { return std::to_string(left) + (left == 1 ? " attempt left." : " attempts left."); }

std::string fieldsNeed(int count) { return std::to_string(count) + (count == 1 ? " field needs attention" : " fields need attention"); }

void addLog(const std::string& text) { g.log.push_back(text); }

void setMsg(const char* cls, const std::string& text) {
    g.msgClass = std::string("msg ") + cls;
    g.msgText = text;
}

void clearMsg() {
    g.msgClass.clear();
    g.msgText.clear();
}

void clearErrors() {
    for (auto& e : g.errs) e.clear();
}

// 把整份状态推回页面。
void render() {
    static const char* const kPanes[4] = {"paneSignin", "paneSignup", "paneForgot", "paneSession"};
    static const char* const kModes[4] = {"signin", "signup", "forgot", "session"};
    for (int i = 0; i < 4; ++i) setHidden(kPanes[i], g.mode != kModes[i]);

    auto* msg = byId("msg");
    if (g.msgText.empty()) {
        msg->setClassName("msg");
        msg->setAttribute("hidden", "");
        msg->setTextContent("");
    } else {
        msg->setClassName(g.msgClass);
        msg->removeAttribute("hidden");
        msg->setTextContent(g.msgText);
    }

    for (int i = 0; i < kInputCount; ++i) {
        setText(std::string(kInputIds[i]) + "Err", g.errs[i]);
        auto* input = byId(kInputIds[i]);
        if (g.errs[i].empty()) input->removeAttribute("aria-invalid");
        else input->setAttribute("aria-invalid", "true");
    }

    // 登录面板：锁定时 Sign in 不可用；显示 / 隐藏密码。
    auto* submit = byId("siSubmit");
    if (g.locked) submit->setAttribute("disabled", "");
    else submit->removeAttribute("disabled");
    auto* passInput = byId("siPass");
    const char* const wantType = g.showPass ? "text" : "password";
    if (passInput->getAttribute("type") != wantType) passInput->setAttribute("type", wantType);
    byId("siToggle")->setAttribute("aria-pressed", g.showPass ? "true" : "false");
    byId("siToggle")->setAttribute("aria-label", g.showPass ? "Hide password" : "Show password");
    setText("siToggle", g.showPass ? "Hide" : "Show");

    // 注册面板：强度条与三条要求，按密码框里现在的内容算。
    const std::string pass = kui::examples::controlValue(byId("suPass"));
    const int score = strengthOf(pass);
    byId("strengthFill")->setClassName(kStrengthClasses[score]);
    setText("strengthLabel", kStrengthLabels[score]);
    byId("reqLen")->setClassName(pass.size() >= 8 ? "req ok" : "req");
    byId("reqLetter")->setClassName(hasLetter(pass) ? "req ok" : "req");
    byId("reqDigit")->setClassName(hasDigit(pass) ? "req ok" : "req");

    // 会话面板。
    if (g.session >= 0) {
        const Account& account = g.accounts[static_cast<std::size_t>(g.session)];
        setText("avatar", upperFirst(account.name));
        setText("welcome", "Welcome back, " + firstName(account.name));
        setText("sessEmail", account.email);
        setHidden("sessRemember", !g.remembered);
    }

    // 操作记录：最新的在最上面。
    std::string html;
    for (std::size_t i = g.log.size(); i > 0; --i) {
        html += "<div class=\"kx-log-line\"><span class=\"kx-log-time\">#" + std::to_string(i) + "</span>" + escapeHtml(g.log[i - 1]) + "</div>";
    }
    byId("log")->setInnerHTML(html);
    setText("logCount", std::to_string(g.log.size()) + (g.log.size() == 1 ? " event" : " events"));
}

void focusById(const char* id) {
    if (auto* element = byId(id)) element->focus();
}

void showMode(const std::string& mode) {
    g.mode = mode;
    g.showPass = false;
    clearMsg();
    clearErrors();
    render();
    if (mode == "signin") focusById("siEmail");
    else if (mode == "signup") focusById("suName");
    else if (mode == "forgot") focusById("fgEmail");
}

std::string emailError(const std::string& email) {
    if (email.empty()) return "Enter your email address.";
    if (!validEmail(email)) return "Enter a valid email address.";
    return "";
}

int findAccount(const std::string& email) {
    for (std::size_t i = 0; i < g.accounts.size(); ++i) {
        if (g.accounts[i].email == email) return static_cast<int>(i);
    }
    return -1;
}

int countErrors(int first, int last) {
    int count = 0;
    for (int i = first; i <= last; ++i) {
        if (!g.errs[i].empty()) ++count;
    }
    return count;
}

const char* firstInvalid(int first, int last) {
    for (int i = first; i <= last; ++i) {
        if (!g.errs[i].empty()) return kInputIds[i];
    }
    return nullptr;
}

void signIn() {
    if (g.locked) return;
    const std::string email = lower(trim(kui::examples::controlValue(byId("siEmail"))));
    const std::string pass = kui::examples::controlValue(byId("siPass"));
    g.errs[0] = emailError(email);
    g.errs[1] = pass.empty() ? "Enter your password." : "";
    const int bad = countErrors(0, 1);
    if (bad > 0) {
        clearMsg();
        addLog("Sign-in blocked: " + fieldsNeed(bad));
        render();
        focusById(firstInvalid(0, 1));
        return;
    }
    clearErrors();
    const int found = findAccount(email);
    if (found >= 0 && g.accounts[static_cast<std::size_t>(found)].pass == pass) {
        g.failures = 0;
        g.session = found;
        g.remembered = kui::examples::controlChecked(byId("siRemember"));
        g.mode = "session";
        g.showPass = false;
        clearMsg();
        kui::examples::setControlValue(byId("siPass"), "");
        addLog("Signed in as " + email);
        render();
        return;
    }
    ++g.failures;
    kui::examples::setControlValue(byId("siPass"), "");
    addLog("Sign-in failed for " + email + " (attempt " + std::to_string(g.failures) + " of " + std::to_string(kMaxAttempts) + ")");
    if (g.failures >= kMaxAttempts) {
        g.locked = true;
        setMsg("msg-err", "Too many failed attempts. Reset your password to unlock sign-in.");
        addLog("Sign-in locked after " + std::to_string(kMaxAttempts) + " failed attempts");
        render();
        return;
    }
    setMsg("msg-err", "Incorrect email or password. " + attemptsLeft(kMaxAttempts - g.failures));
    render();
    focusById("siPass");
}

void signUp() {
    const std::string name = trim(kui::examples::controlValue(byId("suName")));
    const std::string email = lower(trim(kui::examples::controlValue(byId("suEmail"))));
    const std::string pass = kui::examples::controlValue(byId("suPass"));
    const std::string confirm = kui::examples::controlValue(byId("suConfirm"));
    g.errs[2] = name.empty() ? "Enter your name." : "";
    g.errs[3] = emailError(email);
    if (g.errs[3].empty() && findAccount(email) >= 0) g.errs[3] = "An account with this email already exists.";
    if (pass.empty()) g.errs[4] = "Enter a password.";
    else if (pass.size() < 8) g.errs[4] = "Use at least 8 characters.";
    else if (!hasLetter(pass) || !hasDigit(pass)) g.errs[4] = "Include a letter and a digit.";
    else g.errs[4] = "";
    g.errs[5] = confirm != pass ? "Passwords do not match." : "";
    const int bad = countErrors(2, 5);
    if (bad > 0) {
        clearMsg();
        addLog("Sign-up blocked: " + fieldsNeed(bad));
        render();
        focusById(firstInvalid(2, 5));
        return;
    }
    g.accounts.push_back({name, email, pass});
    clearErrors();
    kui::examples::setControlValue(byId("suName"), "");
    kui::examples::setControlValue(byId("suEmail"), "");
    kui::examples::setControlValue(byId("suPass"), "");
    kui::examples::setControlValue(byId("suConfirm"), "");
    kui::examples::setControlValue(byId("siEmail"), email);
    kui::examples::setControlValue(byId("siPass"), "");
    g.mode = "signin";
    g.showPass = false;
    setMsg("msg-ok", "Account created. Sign in to continue.");
    addLog("Account created for " + email);
    render();
    focusById("siPass");
}

void resetPassword() {
    const std::string email = lower(trim(kui::examples::controlValue(byId("fgEmail"))));
    g.errs[6] = emailError(email);
    if (!g.errs[6].empty()) {
        clearMsg();
        addLog("Reset blocked: " + fieldsNeed(1));
        render();
        focusById("fgEmail");
        return;
    }
    clearErrors();
    g.failures = 0;
    g.locked = false;
    g.mode = "signin";
    g.showPass = false;
    kui::examples::setControlValue(byId("fgEmail"), "");
    kui::examples::setControlValue(byId("siEmail"), email);
    setMsg("msg-info", "If an account exists for " + email + ", a reset link is on its way.");
    addLog("Reset link requested for " + email);
    render();
    focusById("siPass");
}

void signOut() {
    const Account& account = g.accounts[static_cast<std::size_t>(g.session)];
    const std::string email = account.email;
    const bool keep = g.remembered;
    g.session = -1;
    g.remembered = false;
    g.mode = "signin";
    g.showPass = false;
    clearMsg();
    clearErrors();
    kui::examples::setControlValue(byId("siEmail"), keep ? email : "");
    kui::examples::setControlValue(byId("siPass"), "");
    kui::examples::setControlChecked(byId("siRemember"), keep);
    addLog("Signed out");
    render();
    focusById("siEmail");
}

void social(const char* provider) {
    setMsg("msg-info", std::string(provider) + " sign-in isn't available in this demo.");
    addLog(std::string(provider) + " sign-in is not available in the demo");
    render();
}

int inputIndex(const std::string& id) {
    for (int i = 0; i < kInputCount; ++i) {
        if (id == kInputIds[i]) return i;
    }
    return -1;
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Login Form",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.accounts.push_back({"Ada Lovelace", "ada@example.com", "kui-demo-1"});
    render();

    byId("siSubmit")->addEventListener("click", [](kui::Event&) { signIn(); });
    byId("suSubmit")->addEventListener("click", [](kui::Event&) { signUp(); });
    byId("fgSubmit")->addEventListener("click", [](kui::Event&) { resetPassword(); });
    byId("signOut")->addEventListener("click", [](kui::Event&) { signOut(); });
    byId("toForgot")->addEventListener("click", [](kui::Event&) { showMode("forgot"); });
    byId("toSignup")->addEventListener("click", [](kui::Event&) { showMode("signup"); });
    byId("toSignin")->addEventListener("click", [](kui::Event&) { showMode("signin"); });
    byId("fgBack")->addEventListener("click", [](kui::Event&) { showMode("signin"); });
    byId("googleBtn")->addEventListener("click", [](kui::Event&) { social("Google"); });
    byId("githubBtn")->addEventListener("click", [](kui::Event&) { social("GitHub"); });
    byId("siToggle")->addEventListener("click", [](kui::Event&) {
        g.showPass = !g.showPass;
        render();
    });

    // 键入时清掉这个字段的错误（密码强度条随 render() 一起更新）。
    for (int i = 0; i < kInputCount; ++i) {
        byId(kInputIds[i])->addEventListener("input", [i](kui::Event&) {
            g.errs[i].clear();
            render();
        });
    }

    // 回车提交：在哪个面板的输入框里按，就提交哪个面板。
    byId("card")->addEventListener("keydown", [](kui::Event& e) {
        auto& key = static_cast<kui::KeyboardEvent&>(e);
        if (key.key() != "Enter") return;
        auto* target = kui::examples::eventTarget(e);
        if (!target) return;
        const int index = inputIndex(std::string(target->getAttribute("id")));
        if (index < 0) return;
        e.preventDefault();
        if (index <= 1) signIn();
        else if (index <= 5) signUp();
        else resetPassword();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
