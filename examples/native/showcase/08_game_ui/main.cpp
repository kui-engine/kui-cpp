// 游戏 HUD：由一个回合制小游戏驱动。宿主持有玩家（10×10 小地图上的位置、HP / MP、护盾、药水与专注的冷却）、三只不动的火元素与任务进度，页面上的血条 / 蓝条 / 分数 / 小地图 / 敌人框 / 任务 / 战斗记录 / 快捷栏
// 都是这份状态的映射；版面是一棵不重叠的 flex 树（分数在小地图上方，不再和小地图叠在一起）。
// 操作：方向键或 WASD 在小地图上走一格（出界、被敌人挡住都不动）；快捷栏点击或按 1～8：1 Sword（相邻的敌人各受 60）、2 Shield（挡住下一回合的全部伤害）、3 Potion（+250 HP，冷却 3 秒）、
// 4 Fire（100 MP，最近的敌人 4 格内受 80）、5 Frost（80 MP，3 格内所有敌人各受 40）、6 Lightning（120 MP，最近的敌人 6 格内受 100）、7 Heal（150 MP，+300 HP）、8 Focus（+100 MP，冷却 5 秒）。
// 移动与攻击（1、4、5、6）会让回合结束：相邻的敌人各打你 40（护盾挡住整回合并用掉）；HP 归零游戏结束；击败敌人得其伤害分 + 500，三只全灭任务完成再 +1000；R 或 Play again 重新开始。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/showcase/08_game_ui";
constexpr int kGrid = 10;
constexpr int kCell = 12;
constexpr int kEnemies = 3;
constexpr int kSlots = 8;
constexpr int kMaxHp = 1000;
constexpr int kMaxMp = 500;
constexpr int kEnemyMaxHp = 100;
constexpr int kEnemyDamage = 40;
constexpr int kPotionMs = 3000;
constexpr int kFocusMs = 5000;
constexpr int kTickMs = 100;
constexpr int kFeedLines = 4;
constexpr const char* kWelcome = "Move with the arrow keys or WASD. Use the hotbar (1-8).";

const char* const kEnemyNames[kEnemies] = {"Fire Elemental I", "Fire Elemental II", "Fire Elemental III"};
const int kEnemyStart[kEnemies][2] = {{8, 2}, {2, 7}, {8, 4}};
const int kMpCost[kSlots] = {0, 0, 0, 100, 80, 120, 150, 0};

struct Enemy {
    int x;
    int y;
    int hp;
};

struct State {
    kui::Document* doc = nullptr;
    int hp = 750;
    int mp = 300;
    int px = 5;
    int py = 5;
    Enemy enemies[kEnemies] = {};
    int score = 0;
    int kills = 0;
    bool shield = false;
    int cdPotion = 0;
    int cdFocus = 0;
    int active = 0;
    bool over = false;
    bool won = false;
    std::vector<std::string> log;
};

State g;

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id); }

void setText(const std::string& id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void setWidth(const std::string& id, int percent) { byId(id)->setAttribute("style", "width: " + std::to_string(percent) + "%"); }

void reset() {
    g.hp = 750;
    g.mp = 300;
    g.px = 5;
    g.py = 5;
    for (int i = 0; i < kEnemies; ++i) g.enemies[i] = {kEnemyStart[i][0], kEnemyStart[i][1], kEnemyMaxHp};
    g.score = 0;
    g.kills = 0;
    g.shield = false;
    g.cdPotion = 0;
    g.cdFocus = 0;
    g.active = 0;
    g.over = false;
    g.won = false;
    g.log.clear();
    g.log.push_back(kWelcome);
}

void say(const std::string& text) { g.log.push_back(text); }

// 3 位一组加逗号：12450 -> 12,450。
std::string withCommas(int value) {
    const std::string digits = std::to_string(value);
    std::string out;
    for (std::size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return out;
}

int distanceTo(const Enemy& e) { return std::max(std::abs(e.x - g.px), std::abs(e.y - g.py)); }

// 范围内最近的活敌人（距离相同取下标小的），没有返回 -1。
int nearestWithin(int range) {
    int best = -1;
    for (int i = 0; i < kEnemies; ++i) {
        if (g.enemies[i].hp <= 0 || distanceTo(g.enemies[i]) > range) continue;
        if (best < 0 || distanceTo(g.enemies[i]) < distanceTo(g.enemies[best])) best = i;
    }
    return best;
}

std::string cooldownText(int ms) { return ms > 0 ? std::to_string((ms + 999) / 1000) + "s" : std::string(); }

// 快捷栏：当前用过的槽位带 active，蓝不够的带 low，冷却中的带 cooling 并写剩余秒数。
void renderSlots() {
    for (int i = 0; i < kSlots; ++i) {
        const bool cooling = (i == 2 && g.cdPotion > 0) || (i == 7 && g.cdFocus > 0);
        const bool low = kMpCost[i] > 0 && g.mp < kMpCost[i];
        byId("slot" + std::to_string(i))->setClassName(std::string("slot") + (i == g.active ? " active" : "") + (low ? " low" : "") + (cooling ? " cooling" : ""));
        setText("cd" + std::to_string(i), i == 2 ? cooldownText(g.cdPotion) : i == 7 ? cooldownText(g.cdFocus) : std::string());
    }
}

// 把整份状态推回页面。
void render() {
    setWidth("hpFill", g.hp * 100 / kMaxHp);
    byId("hpFill")->setClassName(g.hp * 4 <= kMaxHp ? "fill fill-hp low" : "fill fill-hp");
    setText("hpNum", std::to_string(g.hp) + "/" + std::to_string(kMaxHp));
    setWidth("mpFill", g.mp * 100 / kMaxMp);
    setText("mpNum", std::to_string(g.mp) + "/" + std::to_string(kMaxMp));
    setText("score", "Score: " + withCommas(g.score));

    std::string dots = "<div class=\"dot player\" style=\"left: " + std::to_string(g.px * kCell + 2) + "px; top: " + std::to_string(g.py * kCell + 2) + "px\"></div>";
    for (int i = 0; i < kEnemies; ++i) {
        const Enemy& e = g.enemies[i];
        const std::string id = std::to_string(i);
        setWidth("enemyFill" + id, e.hp);
        setText("enemyNum" + id, e.hp > 0 ? std::to_string(e.hp) + "/" + std::to_string(kEnemyMaxHp) : std::string("Defeated"));
        byId("enemy" + id)->setClassName(e.hp > 0 ? "enemy" : "enemy dead");
        if (e.hp > 0) dots += "<div class=\"dot enemy\" data-i=\"" + id + "\" style=\"left: " + std::to_string(e.x * kCell + 2) + "px; top: " + std::to_string(e.y * kCell + 2) + "px\"></div>";
    }
    byId("minimap")->setInnerHTML(dots);

    setText("questText", g.won ? std::string("Quest complete!") : "Defeat the fire elementals (" + std::to_string(g.kills) + "/" + std::to_string(kEnemies) + ")");
    setWidth("questFill", g.kills * 100 / kEnemies);

    std::string feed;
    const std::size_t first = g.log.size() > static_cast<std::size_t>(kFeedLines) ? g.log.size() - static_cast<std::size_t>(kFeedLines) : 0;
    for (std::size_t i = first; i < g.log.size(); ++i) feed += "<div class=\"feed-line\">" + g.log[i] + "</div>";
    byId("feed")->setInnerHTML(feed);

    auto* overlay = byId("overlay");
    if (g.over || g.won) {
        overlay->removeAttribute("hidden");
        setText("overTitle", g.won ? "Quest complete!" : "Game over");
        setText("overSub", (g.won ? std::string("All three elementals are down. Score: ") : std::string("You were defeated. Score: ")) + withCommas(g.score));
    } else {
        overlay->setAttribute("hidden", "");
    }
    renderSlots();
}

// 对敌人 i 造成 damage（不超过它剩下的血）：伤害值记分，击败再加 500，三只全灭任务完成再加 1000。
void hit(int i, int damage, const char* verb) {
    Enemy& e = g.enemies[i];
    const int dealt = std::min(damage, e.hp);
    e.hp -= dealt;
    g.score += dealt;
    say(std::string(verb) + " hits " + kEnemyNames[i] + " for " + std::to_string(dealt));
    if (e.hp > 0) return;
    ++g.kills;
    g.score += 500;
    say(std::string(kEnemyNames[i]) + " defeated! +500");
    if (g.kills == kEnemies) {
        g.won = true;
        g.score += 1000;
        say("Quest complete! +1000");
    }
}

// 回合结束：相邻（距离 ≤ 1）的活敌人各打 40；护盾挡住整回合并用掉。
void endTurn() {
    int adjacent = 0;
    int firstIndex = -1;
    for (int i = 0; i < kEnemies; ++i) {
        if (g.enemies[i].hp > 0 && distanceTo(g.enemies[i]) <= 1) {
            ++adjacent;
            if (firstIndex < 0) firstIndex = i;
        }
    }
    if (adjacent == 0) return;
    if (g.shield) {
        g.shield = false;
        say("Shield absorbs " + std::to_string(adjacent) + (adjacent == 1 ? " hit" : " hits"));
        return;
    }
    const int damage = kEnemyDamage * adjacent;
    g.hp = std::max(0, g.hp - damage);
    say(adjacent == 1 ? std::string(kEnemyNames[firstIndex]) + " hits you for " + std::to_string(kEnemyDamage)
                      : std::to_string(adjacent) + " enemies hit you for " + std::to_string(damage));
    if (g.hp == 0) {
        g.over = true;
        say("You were defeated");
    }
}

void useSlot(int slot) {
    if (g.over || g.won) return;
    g.active = slot;
    switch (slot) {
        case 0: {  // Sword
            bool any = false;
            for (int i = 0; i < kEnemies; ++i) {
                if (g.enemies[i].hp > 0 && distanceTo(g.enemies[i]) <= 1) {
                    any = true;
                    hit(i, 60, "Sword");
                }
            }
            if (!any) say("Sword: nothing in reach");
            else if (!g.won) endTurn();
            break;
        }
        case 1:  // Shield
            if (g.shield) {
                say("Shield is already up");
            } else {
                g.shield = true;
                say("Shield raised");
            }
            break;
        case 2:  // Potion
            if (g.cdPotion > 0) {
                say("Potion is cooling down");
            } else {
                const int healed = std::min(250, kMaxHp - g.hp);
                g.hp += healed;
                g.cdPotion = kPotionMs;
                say("Potion restores " + std::to_string(healed) + " HP");
            }
            break;
        case 3:    // Fire
        case 5: {  // Lightning
            const bool fire = slot == 3;
            const char* name = fire ? "Fire" : "Lightning";
            if (g.mp < kMpCost[slot]) {
                say(std::string("Not enough mana for ") + name);
                break;
            }
            const int target = nearestWithin(fire ? 4 : 6);
            if (target < 0) {
                say(std::string(name) + ": no target in range");
                break;
            }
            g.mp -= kMpCost[slot];
            hit(target, fire ? 80 : 100, name);
            if (!g.won) endTurn();
            break;
        }
        case 4: {  // Frost
            if (g.mp < kMpCost[4]) {
                say("Not enough mana for Frost");
                break;
            }
            std::vector<int> targets;
            for (int i = 0; i < kEnemies; ++i) {
                if (g.enemies[i].hp > 0 && distanceTo(g.enemies[i]) <= 3) targets.push_back(i);
            }
            if (targets.empty()) {
                say("Frost: no target in range");
                break;
            }
            g.mp -= kMpCost[4];
            for (int i : targets) hit(i, 40, "Frost");
            if (!g.won) endTurn();
            break;
        }
        case 6: {  // Heal
            if (g.mp < kMpCost[6]) {
                say("Not enough mana for Heal");
                break;
            }
            g.mp -= kMpCost[6];
            const int healed = std::min(300, kMaxHp - g.hp);
            g.hp += healed;
            say("Heal restores " + std::to_string(healed) + " HP");
            break;
        }
        case 7: {  // Focus
            if (g.cdFocus > 0) {
                say("Focus is cooling down");
            } else {
                const int gained = std::min(100, kMaxMp - g.mp);
                g.mp += gained;
                g.cdFocus = kFocusMs;
                say("Focus restores " + std::to_string(gained) + " MP");
            }
            break;
        }
        default: break;
    }
    render();
}

void move(int dx, int dy) {
    if (g.over || g.won) return;
    const int nx = g.px + dx;
    const int ny = g.py + dy;
    if (nx < 0 || nx >= kGrid || ny < 0 || ny >= kGrid) return;
    for (int i = 0; i < kEnemies; ++i) {
        if (g.enemies[i].hp > 0 && g.enemies[i].x == nx && g.enemies[i].y == ny) {
            say(std::string("Blocked by ") + kEnemyNames[i]);
            render();
            return;
        }
    }
    g.px = nx;
    g.py = ny;
    endTurn();
    render();
}

void tick() {
    if (g.cdPotion <= 0 && g.cdFocus <= 0) return;
    g.cdPotion = std::max(0, g.cdPotion - kTickMs);
    g.cdFocus = std::max(0, g.cdFocus - kTickMs);
    renderSlots();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Game UI",
        .width  = 900,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    reset();
    render();

    // 键盘：挂在根元素上，焦点在哪都收得到（没有元素聚焦时按键也派给根元素）。
    doc->documentElement()->addEventListener("keydown", [](kui::Event& e) {
        auto& key = static_cast<kui::KeyboardEvent&>(e);
        const std::string name = key.key();
        if (name == "r" || name == "R") {
            e.preventDefault();
            reset();
            render();
        } else if (name.size() == 1 && name[0] >= '1' && name[0] <= '8') {
            e.preventDefault();
            useSlot(name[0] - '1');
        } else if (name == "ArrowUp" || name == "w" || name == "W") {
            e.preventDefault();
            move(0, -1);
        } else if (name == "ArrowDown" || name == "s" || name == "S") {
            e.preventDefault();
            move(0, 1);
        } else if (name == "ArrowLeft" || name == "a" || name == "A") {
            e.preventDefault();
            move(-1, 0);
        } else if (name == "ArrowRight" || name == "d" || name == "D") {
            e.preventDefault();
            move(1, 0);
        }
    });

    byId("hotbar")->addEventListener("click", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        auto* button = target ? target->closest("button.slot") : nullptr;
        if (!button || !button->hasAttribute("data-slot")) return;
        useSlot(std::atoi(std::string(button->getAttribute("data-slot")).c_str()));
    });
    byId("restartBtn")->addEventListener("click", [](kui::Event&) {
        reset();
        render();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    kui::Platform::setInterval([]() { tick(); }, kTickMs);
    return kui::Platform::run();
}
