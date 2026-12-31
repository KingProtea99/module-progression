#pragma once

#include "progression/sim/ProgressionSystem.h"

#include <string>

// View models for the level bar and the skill list (assets/ui/skill_window.ui). Fill them every frame with fill(); when a
// row is pressed, ask the simulation to learn skill `index`.
namespace progression {

inline constexpr u32 kRows = 8;

MEALKIT_STRUCT(RowVm) {
    MEALKIT_FIELD(std::string, title, {}, "Skill");
    MEALKIT_FIELD(std::string, about, {}, "Description");
    MEALKIT_FIELD(bool, described, false, "Has a description to show");
    MEALKIT_FIELD(std::string, ranks, {}, "\"1 / 3\"");
    MEALKIT_FIELD(std::string, needs, {}, "What is missing: a level or another skill (empty: nothing)");
    MEALKIT_FIELD(u32, index, 0, "Skill number");
    MEALKIT_FIELD(bool, blocked, false, "Can't be learned now (shown dimmed)");
};

MEALKIT_VIEWMODEL(SkillVm) {
    MEALKIT_FIELD(bool, open, false, "The screen is shown");
    MEALKIT_FIELD(std::string, level, {}, "Level number");
    MEALKIT_FIELD(std::string, xp, {}, "\"40 / 100\" (empty at the highest level)");
    MEALKIT_FIELD(std::string, points, {}, "Points to spend");
    MEALKIT_FIELD(mealkit::f32, progress, 0.0f, "0..1 toward the next level");
    MEALKIT_LIST(RowVm, rows, kRows, "Skills");
};

// The strings file line of a key when there is one, otherwise the text itself. `strings` has has(key) and get(key).
template <class Strings>
inline std::string textOf(const Strings& strings, const std::string& key) {
    if (strings.has(key)) return std::string(strings.get(key));
    return key;
}

// Shows kRows skills from `first`. `need` is what the next level takes: needed(hero.level, tuning), 0 at the highest level.
template <class Strings>
inline void fill(SkillVm& vm, const Hero& hero, const Files& files, u32 need, const Strings& strings, u32 first = 0) {
    vm.level = std::to_string(hero.level);
    vm.points = std::to_string(hero.points);
    vm.xp = need ? std::to_string(hero.xp) + " / " + std::to_string(need) : std::string();
    vm.progress = need ? static_cast<mealkit::f32>(hero.xp) / static_cast<mealkit::f32>(need) : 1.0f;
    vm.rowsCount = 0;
    for (u32 i = first; i < files.book.skills && vm.rowsCount < kRows; ++i) {
        const Skill& skill = files.book.skill[i];
        RowVm& row = vm.rows[vm.rowsCount++];
        row.title = textOf(strings, files.titles[i]);
        row.about = files.abouts[i].empty() ? std::string() : textOf(strings, files.abouts[i]);
        row.described = !row.about.empty();
        row.ranks = std::to_string(hero.rank[i]) + " / " + std::to_string(skill.ranks);
        const Result r = canLearn(hero, files.book, i);
        row.needs.clear();
        if (r == Result::LowLevel) row.needs = textOf(strings, "progression.level") + " " + std::to_string(skill.level);
        if (r == Result::Needs) row.needs = textOf(strings, files.titles[skill.after]);
        row.index = i;
        row.blocked = r != Result::Ok;
    }
}

// For the registered system: its component knows what the next level takes, whatever game.compose sets
template <class Strings>
inline void fill(SkillVm& vm, const Progression& p, const Files& files, const Strings& strings, u32 first = 0) {
    fill(vm, p.hero, files, p.needed, strings, first);
}

} // namespace progression
