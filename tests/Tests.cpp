// Progression module tests: levels, skills and what they need, saving, loading and its problems, the registered system, the view.
#include "progression/sim/ProgressionSystem.h"
#include "progression/view/ProgressionView.h"

#include "mealkit/core/Composition.h"
#include "mealkit/core/Hash.h"
#include "mealkit/platform/Paths.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <type_traits>

static int g_failed = 0;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) {                                                                                                    \
            std::printf("%s(%d): FAIL %s\n", __FILE__, __LINE__, #x);                                                  \
            ++g_failed;                                                                                                \
        }                                                                                                              \
    } while (0)

using namespace progression;
using mealkit::f32;
namespace sys = mealkit::systems;

static_assert(std::is_trivially_copyable_v<Hero> && !mealkit::reflect::hasStringField<Hero>() && !mealkit::reflect::hasStringField<Saved>());

struct NoStrings {
    bool has(const std::string&) const { return false; }
    std::string get(const std::string&) const { return {}; }
};

static bool mentions(const std::vector<std::string>& errors, const char* text) {
    for (const std::string& e : errors)
        if (e.find(text) != std::string::npos) return true;
    return false;
}

static std::string exampleText(const std::string& moduleFolder) {
    std::ifstream in(moduleFolder + "/docs/examples/hero.skill", std::ios::binary);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

static void rules(const std::string& moduleFolder) {
    Files files;
    sys::FileNames names;
    std::vector<std::string> errors;
    CHECK(read(files, {{"skill/hero.skill", exampleText(moduleFolder)}}, names, errors) && errors.empty() && files.book.skills == 3);
    Tuning t;
    Hero h;
    CHECK(needed(1, t) == 100 && needed(2, t) == 150 && needed(50, t) == 0);
    CHECK(gain(h, t, 99) == 0 && gain(h, t, 1) == 1 && h.level == 2 && h.xp == 0 && h.points == 1);
    CHECK(gain(h, t, 150 + 200 + 7) == 2 && h.level == 4 && h.xp == 7 && h.points == 3);
    CHECK(canLearn(h, files.book, 2) == Result::LowLevel && learn(h, files.book, 1) == Result::Ok && learn(h, files.book, 1) == Result::Full);
    CHECK(learn(h, files.book, 0) == Result::Ok && learn(h, files.book, 0) == Result::Ok && learn(h, files.book, 0) == Result::NoPoints && h.points == 0);
    CHECK(learn(h, files.book, 9) == Result::Unknown);
    Hero fresh;
    fresh.level = 5;
    fresh.points = 2;
    CHECK(canLearn(fresh, files.book, 2) == Result::Needs);

    // Saved by name; a removed skill gives a point per rank back, fewer ranks give points back
    const Saved saved = save(h, files.book);
    Files changed;
    CHECK(read(changed, {{"skill/b.skill", "@format skill 1\nskill tough\n  ranks 1\n  cost 3\n"}}, names, errors));
    Hero back;
    load(back, changed.book, t, saved);
    CHECK(back.level == 4 && back.xp == 7 && back.rank[0] == 1 && back.points == 3 + 1);
    Tuning low;
    low.maxLevel = 3;
    load(back, files.book, low, saved);
    CHECK(back.level == 3 && back.xp == 0 && needed(back.level, low) == 0);
    CHECK(respec(h, files.book) && h.points == 3 && !respec(h, files.book));
    CHECK(gain(h, t, kMaxXp) > 0 && h.level == 50 && h.xp == 0 && gain(h, t, 100) == 0);

    SkillVm vm;
    Hero shown;
    shown.points = 1;
    fill(vm, shown, files, needed(shown.level, t), NoStrings{});
    CHECK(vm.level == "1" && vm.xp == "0 / 100" && vm.rowsCount == 3 && !vm.rows[0].blocked && vm.rows[1].needs == "progression.level 3" && vm.rows[2].blocked);
    fill(vm, shown, files, needed(shown.level, t), NoStrings{}, 2);
    CHECK(vm.rowsCount == 1 && vm.rows[0].index == 2);
}

static void loading() {
    Files files;
    sys::FileNames names;
    std::vector<std::string> errors;
    const char* bad = "@format skill 1\nskill a\n  after b\nskill b\n  after a\nskill c\n  after none\n  ranks 0\n";
    CHECK(!read(files, {{"skill/bad.skill", bad}}, names, errors) && files.book.skills == 0);
    CHECK(mentions(errors, "'a' needs itself") && mentions(errors, "needs unknown skill 'none'") && mentions(errors, "can't read 'ranks 0'"));
}

static void composed(const std::string& moduleFolder) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "mealkit_progression_tests";
    fs::remove_all(dir);
    fs::create_directories(dir / "assets/skill");
    fs::copy_file(fs::path(moduleFolder) / "docs/examples/hero.skill", dir / "assets/skill/hero.skill");
    const std::string before = mealkit::projectRoot();
    mealkit::setProjectRoot(dir.string());

    sys::Composition composition;
    std::vector<std::string> errors;
    CHECK(sys::parseComposition("@format compose 1\nkind Match\n  use progression\n    firstLevelXp 10\norder\n  progression\n", "game.compose",
                                composition, errors));
    sys::Runner runner;
    sys::ComponentStore parts;
    CHECK(runner.setup(composition, {}, parts, errors));
    for (const std::string& e : errors) std::printf("%s\n", e.c_str());
    const Progression* p = progressionOf(parts);
    const auto act = [&](const char* action, f32 amount, const char* with) { return runner.actMatch(parts, "progression", action, amount, 1, with); };
    runner.clearEvents();
    CHECK(p && p->needed == 10 && !act("learn", 1, "tough") && act("gain", 70, nullptr) && p->hero.level == 3 && p->needed == 110 && runner.events().size() == 3);
    CHECK(act("learn", 1, "tough") && act("learn", 1, "dash") && !act("learn", 1, "nothing") && !act("gain", 0, nullptr));
    CHECK(std::strcmp(runner.events().back().event.name, "dash") == 0 && act("respec", 1, nullptr) && p->hero.points == 2);

    mealkit::setProjectRoot(before);
    fs::remove_all(dir);
}

int main() {
    rules(PROGRESSION_MODULE_DIR);
    loading();
    composed(PROGRESSION_MODULE_DIR);
    if (g_failed) {
        std::printf("%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("progression tests passed\n");
    return 0;
}
