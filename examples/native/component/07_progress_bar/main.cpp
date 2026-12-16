// 进度条组件：每根条都是 role="progressbar"。左边是一个下载队列——三个文件按各自的速度同时推进（每个 50 ms 的定时器节拍加 速度档 × 文件速率 个百分点，
// 封顶 100），总条是三个文件的平均（整数除法）；每个文件的条、百分比文字与 aria-valuenow 由宿主同时写，文件的状态标签依次是 Queued / Downloading / Paused / Done，
// 完成的条换成成功色。Start 从头开始（只在 Idle / Done 时可点），Pause 与 Resume 是同一个按钮，Reset 回到 0；1x / 2x / 4x 三个 aria-pressed 的分段按钮随时可换，
// 下一个节拍起生效。下面是不确定进度条：不知道要多久的事情不写 aria-valuenow、只写 aria-busy，用一段来回扫的 CSS 动画表示，按钮开关它。
// 右边是分步进度（5 步向导：Back / Next，到两端按钮 disabled，aria-valuenow / aria-valuetext 同步）与 State——Overall 一行读回的是 #total 的 aria-valuenow，
// 与画面上的百分比对照。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <algorithm>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/07_progress_bar";
constexpr int kFileCount = 3;
constexpr int kRates[kFileCount] = {4, 3, 2};   // 1x 时每个节拍各文件前进的百分点
constexpr int kTickMs = 50;
constexpr int kStepCount = 5;
const char* const kStepNames[kStepCount] = {"Account", "Profile", "Plan", "Review", "Done"};

enum class Queue { Idle, Running, Paused, Done };

struct State {
    kui::Document* doc = nullptr;
    Queue queue = Queue::Idle;
    int value[kFileCount] = {0, 0, 0};
    int speed = 1;
    int step = 3;
    bool busy = false;
    kui::u32 timer = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void setDisabled(const char* id, bool disabled) {
    auto* element = byId(id);
    if (disabled) element->setAttribute("disabled", "");
    else element->removeAttribute("disabled");
}

std::string percent(int value) { return std::to_string(value) + "%"; }

int overall() {
    int sum = 0;
    for (int value : g.value) sum += value;
    return sum / kFileCount;
}

// 文件 i 的状态标签：没动过是 Queued，完成是 Done，中途暂停是 Paused，其余是 Downloading。
void fileStatus(int i, const char*& text, const char*& tagClass) {
    if (g.value[i] >= 100) { text = "Done"; tagClass = "kx-tag kx-tag-success"; }
    else if (g.value[i] == 0 && g.queue != Queue::Running) { text = "Queued"; tagClass = "kx-tag"; }
    else if (g.queue == Queue::Paused) { text = "Paused"; tagClass = "kx-tag kx-tag-warning"; }
    else { text = "Downloading"; tagClass = "kx-tag kx-tag-accent"; }
}

void render() {
    int done = 0;
    for (int i = 0; i < kFileCount; ++i) {
        const std::string n = std::to_string(i);
        const std::string value = percent(g.value[i]);
        byId(("fill" + n).c_str())->style()->setProperty("width", value);
        byId(("bar" + n).c_str())->setAttribute("aria-valuenow", std::to_string(g.value[i]));
        byId(("bar" + n).c_str())->setClassName(g.value[i] >= 100 ? "meter done" : "meter");
        setText(("pct" + n).c_str(), value);
        const char* text = "";
        const char* tagClass = "";
        fileStatus(i, text, tagClass);
        setText(("st" + n).c_str(), text);
        byId(("st" + n).c_str())->setClassName(tagClass);
        if (g.value[i] >= 100) ++done;
    }
    const int total = overall();
    byId("totalFill")->style()->setProperty("width", percent(total));
    byId("total")->setAttribute("aria-valuenow", std::to_string(total));
    byId("total")->setClassName(total >= 100 ? "meter meter-lg done" : "meter meter-lg");
    setText("totalText", percent(total));

    static const char* const kQueueNames[] = {"Idle", "Running", "Paused", "Done"};
    setText("state", kQueueNames[static_cast<int>(g.queue)]);
    setText("ovr", std::string(byId("total")->getAttribute("aria-valuenow")) + "%");   // 读回 aria-valuenow
    setText("doneCount", std::to_string(done) + " of " + std::to_string(kFileCount));
    setText("speedInfo", std::to_string(g.speed) + "x");
    for (int speed : {1, 2, 4}) {
        byId(("speed" + std::to_string(speed)).c_str())->setAttribute("aria-pressed", speed == g.speed ? "true" : "false");
    }
    setDisabled("startBtn", g.queue == Queue::Running || g.queue == Queue::Paused);
    setDisabled("pauseBtn", g.queue != Queue::Running && g.queue != Queue::Paused);
    setText("pauseBtn", g.queue == Queue::Paused ? "Resume" : "Pause");
}

void stopTimer() {
    if (g.timer) {
        kui::Platform::clearTimer(g.timer);
        g.timer = 0;
    }
}

void tick() {
    bool all = true;
    for (int i = 0; i < kFileCount; ++i) {
        g.value[i] = std::min(100, g.value[i] + kRates[i] * g.speed);
        if (g.value[i] < 100) all = false;
    }
    if (all) {
        g.queue = Queue::Done;
        stopTimer();
    }
    render();
}

void startTimer() {
    stopTimer();
    g.timer = kui::Platform::setInterval([]() { tick(); }, kTickMs);
}

void renderSteps() {
    for (int i = 0; i < kStepCount; ++i) {
        const char* cls = i < g.step - 1 ? "seg-step done" : i == g.step - 1 ? "seg-step cur" : "seg-step";
        byId(("seg" + std::to_string(i)).c_str())->setClassName(cls);
    }
    const std::string label = "Step " + std::to_string(g.step) + " of " + std::to_string(kStepCount) + ": " + kStepNames[g.step - 1];
    auto* bar = byId("stepsBar");
    bar->setAttribute("aria-valuenow", std::to_string(g.step));
    bar->setAttribute("aria-valuetext", label);
    setText("stepLabel", label);
    setDisabled("backBtn", g.step <= 1);
    setDisabled("nextBtn", g.step >= kStepCount);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Progress Bar",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    render();
    renderSteps();

    byId("startBtn")->addEventListener("click", [](kui::Event&) {
        if (g.queue == Queue::Running || g.queue == Queue::Paused) return;
        for (int& value : g.value) value = 0;
        g.queue = Queue::Running;
        render();
        startTimer();
    });
    byId("pauseBtn")->addEventListener("click", [](kui::Event&) {
        if (g.queue == Queue::Running) {
            g.queue = Queue::Paused;
            stopTimer();
        } else if (g.queue == Queue::Paused) {
            g.queue = Queue::Running;
            startTimer();
        } else {
            return;
        }
        render();
    });
    byId("resetBtn")->addEventListener("click", [](kui::Event&) {
        stopTimer();
        g.queue = Queue::Idle;
        for (int& value : g.value) value = 0;
        render();
    });
    for (int speed : {1, 2, 4}) {
        byId(("speed" + std::to_string(speed)).c_str())->addEventListener("click", [speed](kui::Event&) {
            g.speed = speed;
            render();
        });
    }

    byId("busyBtn")->addEventListener("click", [](kui::Event&) {
        g.busy = !g.busy;
        auto* bar = byId("busyBar");
        bar->setClassName(g.busy ? "meter busy" : "meter");
        bar->setAttribute("aria-busy", g.busy ? "true" : "false");
        setText("busyBtn", g.busy ? "Stop syncing" : "Start syncing");
    });

    byId("backBtn")->addEventListener("click", [](kui::Event&) {
        if (g.step > 1) --g.step;
        renderSteps();
    });
    byId("nextBtn")->addEventListener("click", [](kui::Event&) {
        if (g.step < kStepCount) ++g.step;
        renderSteps();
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
