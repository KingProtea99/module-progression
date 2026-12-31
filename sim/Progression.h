#pragma once

#include "mealkit/core/Hash.h"
#include "mealkit/core/Reflect.h"

// Experience, levels and skills (docs/index.md). The skills are the Book (from the .skill files, not state). The state
// (Hero) is integers only, so it hashes, snapshots and rolls back like any other field: in a Pawn for each player, in
// WorldState for a shared party level. What a learned skill does is the game's job.
namespace progression {

using mealkit::u32;
using mealkit::u64;
using mealkit::u8;

inline constexpr u32 kMaxSkills = 32;
inline constexpr u32 kMaxXp = 999999999u;
inline constexpr u32 kNone = 0xFFFFFFFFu;

// The level curve: going from level n to n+1 takes firstLevelXp + (n-1) * moreXpPerLevel
MEALKIT_STRUCT(Tuning) {
    MEALKIT_FIELD(u32, firstLevelXp, 100, "Experience for level 2|range=1..1000000");
    MEALKIT_FIELD(u32, moreXpPerLevel, 50, "Each level takes this much more|range=0..1000000");
    MEALKIT_FIELD(u32, maxLevel, 50, "Highest level|range=1..999");
    MEALKIT_FIELD(u32, pointsPerLevel, 1, "Skill points per level|range=0..100");
};

struct Skill {
    u64 key = 0;       // of the name: finds it again in a save after the files changed
    u32 ranks = 1;     // how often it can be learned
    u32 cost = 1;      // points per rank
    u32 level = 1;     // needs this level
    u32 after = kNone; // needs a rank of this skill
};

struct Book {
    Skill skill[kMaxSkills];
    u32 skills = 0;
};

MEALKIT_STRUCT(Hero) {
    MEALKIT_FIELD(u32, level, 1, "Level");
    MEALKIT_FIELD(u32, xp, 0, "Experience into this level");
    MEALKIT_FIELD(u32, points, 0, "Skill points to spend");
    MEALKIT_ARRAY(u32, kMaxSkills, rank, "Learned ranks per skill");
};

MEALKIT_ENUM(Result, u8, Ok, NoPoints, LowLevel, Needs, Full, Unknown)

// Experience the next level takes (0 at the highest level)
inline u32 needed(u32 level, const Tuning& t) {
    if (level >= t.maxLevel) return 0;
    const u64 n = static_cast<u64>(t.firstLevelXp) + static_cast<u64>(level ? level - 1 : 0) * t.moreXpPerLevel;
    return n > kMaxXp ? kMaxXp : n ? static_cast<u32>(n) : 1u;
}

// Adds experience and returns how many levels were gained. Nothing is kept at the highest level.
inline u32 gain(Hero& h, const Tuning& t, u32 amount) {
    u64 xp = static_cast<u64>(h.xp) + amount;
    u32 levels = 0;
    for (u32 need = needed(h.level, t); need && xp >= need; need = needed(h.level, t)) {
        xp -= need;
        ++h.level;
        ++levels;
        h.points += t.pointsPerLevel;
    }
    h.xp = needed(h.level, t) ? static_cast<u32>(xp) : 0;
    return levels;
}

// Whether learn() would work, for greying out a button
inline Result canLearn(const Hero& h, const Book& book, u32 skill) {
    if (skill >= book.skills) return Result::Unknown;
    const Skill& s = book.skill[skill];
    if (h.rank[skill] >= s.ranks) return Result::Full;
    if (h.level < s.level) return Result::LowLevel;
    if (s.after < book.skills && !h.rank[s.after]) return Result::Needs;
    return h.points < s.cost ? Result::NoPoints : Result::Ok;
}

inline Result learn(Hero& h, const Book& book, u32 skill) {
    const Result r = canLearn(h, book, skill);
    if (r != Result::Ok) return r;
    h.points -= book.skill[skill].cost;
    ++h.rank[skill];
    return Result::Ok;
}

// Forgets every skill and gives the points back
inline bool respec(Hero& h, const Book& book) {
    bool changed = false;
    for (u32 i = 0; i < book.skills; ++i) {
        if (!h.rank[i]) continue;
        h.points += h.rank[i] * book.skill[i].cost;
        h.rank[i] = 0;
        changed = true;
    }
    return changed;
}

// ---------------------------------------------------------------- Keeping a hero between matches

MEALKIT_STRUCT(Saved) {
    MEALKIT_FIELD(u32, level, 1, "Level");
    MEALKIT_FIELD(u32, xp, 0, "Experience into this level");
    MEALKIT_FIELD(u32, points, 0, "Skill points to spend");
    MEALKIT_ARRAY(u64, kMaxSkills, skill, "Learned skills (0: unused)");
    MEALKIT_ARRAY(u32, kMaxSkills, rank, "Their ranks");
};

inline Saved save(const Hero& h, const Book& book) {
    Saved out;
    out.level = h.level;
    out.xp = h.xp;
    out.points = h.points;
    u32 n = 0;
    for (u32 i = 0; i < book.skills; ++i) {
        if (!h.rank[i]) continue;
        out.skill[n] = book.skill[i].key;
        out.rank[n++] = h.rank[i];
    }
    return out;
}

// Replaces the hero. Skills are found by name. A removed skill or a lowered number of ranks gives points back at today's cost
// (a removed one: one point per rank, its cost is no longer known).
inline void load(Hero& h, const Book& book, const Tuning& t, const Saved& saved) {
    h = {};
    h.level = saved.level < 1 ? 1 : saved.level > t.maxLevel ? t.maxLevel : saved.level;
    h.xp = needed(h.level, t) && saved.xp < needed(h.level, t) ? saved.xp : 0;
    h.points = saved.points;
    for (u32 s = 0; s < kMaxSkills; ++s) {
        if (!saved.skill[s]) continue;
        u32 i = 0;
        while (i < book.skills && book.skill[i].key != saved.skill[s]) ++i;
        if (i == book.skills) {
            h.points += saved.rank[s];
            continue;
        }
        h.rank[i] = saved.rank[s] < book.skill[i].ranks ? saved.rank[s] : book.skill[i].ranks;
        h.points += (saved.rank[s] - h.rank[i]) * book.skill[i].cost;
    }
}

} // namespace progression
