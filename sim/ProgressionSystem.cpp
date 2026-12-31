// Registers progression for module composition (docs/index.md "Designer surface")
#include "progression/sim/ProgressionSystem.h"

#include "mealkit/core/SystemRegistry.h"
#include "mealkit/core/TextFormat.h"

namespace progression {

using mealkit::f32;
using mealkit::systems::Components;
using mealkit::systems::Context;
using mealkit::systems::FileNames;
using mealkit::systems::kNoObject;
using mealkit::systems::SourceFile;

namespace {

inline constexpr mealkit::text::Format kFormat{"skill", 1};

enum Event : u32 { kLevelUp, kLearned, kRefused };
enum Action : u32 { kGain, kLearn, kRespec };

bool number(const std::string& text, u32& out) {
    u32 value = 0;
    if (text.empty() || text.size() > 3) return false;
    for (const char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + static_cast<u32>(c - '0');
    }
    out = value;
    return true;
}

} // namespace

bool read(Files& out, const std::vector<SourceFile>& files, FileNames& names, std::vector<std::string>& errors) {
    const size_t before = errors.size();
    out = {};
    std::vector<std::string> after, where;
    for (const SourceFile& f : files) {
        std::vector<mealkit::text::Block> blocks;
        mealkit::text::readBlocks(f.text, kFormat, f.asset, "skill", blocks, errors);
        for (const mealkit::text::Block& b : blocks) {
            const std::string at = f.asset + "(" + std::to_string(b.line) + "): ";
            if (out.skill(b.name) != kNone) {
                errors.push_back(at + "another file has a skill '" + b.name + "' too");
                continue;
            }
            if (out.book.skills >= kMaxSkills) {
                errors.push_back(at + "more than " + std::to_string(kMaxSkills) + " skills");
                continue;
            }
            Skill skill;
            skill.key = mealkit::fnv1a(b.name.c_str());
            std::string title = b.name, about, needs;
            for (const auto& [key, value] : b.fields) {
                if (key == "title") title = value;
                else if (key == "about") about = value;
                else if (key == "after") needs = value;
                else if (key == "ranks" && number(value, skill.ranks) && skill.ranks) continue;
                else if ((key == "cost" && number(value, skill.cost)) || (key == "level" && number(value, skill.level))) continue;
                else errors.push_back(at + "can't read '" + key + " " + value + "'");
            }
            out.book.skill[out.book.skills++] = skill;
            out.names.push_back(b.name);
            out.titles.push_back(title);
            out.abouts.push_back(about);
            after.push_back(needs);
            where.push_back(at);
        }
    }
    // `after` may name a skill written further down
    for (u32 i = 0; i < out.book.skills; ++i) {
        if (after[i].empty()) continue;
        out.book.skill[i].after = out.skill(after[i]);
        if (out.book.skill[i].after == kNone) errors.push_back(where[i] + "needs unknown skill '" + after[i] + "'");
    }
    for (u32 i = 0; i < out.book.skills; ++i) {
        u32 at = i;
        for (u32 steps = 0; at != kNone && steps <= out.book.skills; ++steps) at = out.book.skill[at].after;
        if (at != kNone) errors.push_back(where[i] + "'" + out.names[i] + "' needs itself (follow the 'after' lines)");
    }
    if (errors.size() != before) out = {}; // a broken set has no skills rather than half of them
    mealkit::Hasher h;
    for (const std::string& n : out.names) h.bytes(n.data(), n.size() + 1);
    out.numbering = static_cast<u32>(h.value ^ (h.value >> 32));
    names.with = out.names;
    names.events = out.names;
    return errors.size() == before;
}

namespace {

void attach(Context& c, Progression& p, u32) {
    p = {};
    p.files = c.dataAs<Files>().numbering;
    p.needed = needed(p.hero.level, c.tuningAs<Tuning>());
}

// Skills added, removed or renamed while the match runs (solo play) are numbered differently: levels stay, points come back
void follow(Context& c, Progression& p) {
    const Files& files = c.dataAs<Files>();
    if (p.files == files.numbering) return;
    for (u32& rank : p.hero.rank) {
        p.hero.points += rank;
        rank = 0;
    }
    p.files = files.numbering;
}

void stepAll(Context& c, Components<Progression> all) {
    all.forEach([&](Progression& p, u32) {
        follow(c, p);
        p.needed = needed(p.hero.level, c.tuningAs<Tuning>()); // the settings may be edited while the match runs
    });
}

// gain: amount of experience. learn: Context::name is the skill. respec: every skill is forgotten.
bool act(Context& c, Progression& p, u32 slot, u32 action, f32 amount) {
    const Files& files = c.dataAs<Files>();
    follow(c, p);
    switch (action) {
    case kGain: {
        if (!(amount >= 1.0f && amount < 1e8f)) return false; // const-ok: far above any reward
        const Tuning& t = c.tuningAs<Tuning>();
        if (!needed(p.hero.level, t)) return false;
        const u32 levels = gain(p.hero, t, static_cast<u32>(amount));
        p.needed = needed(p.hero.level, t);
        for (u32 i = 0; i < levels; ++i) c.emit(kLevelUp, slot);
        return true;
    }
    case kLearn: {
        const u32 skill = c.name ? files.skill(c.name) : kNone;
        if (skill == kNone) return false;
        const Result r = learn(p.hero, files.book, skill);
        c.emit(r == Result::Ok ? kLearned : kRefused, slot, kNoObject, 1.0f, files.names[skill].c_str());
        return r == Result::Ok;
    }
    case kRespec: return respec(p.hero, files.book);
    default: return false;
    }
}

} // namespace

MEALKIT_SYSTEM(progression, "progression") {
    system.component<Progression>();
    system.tuningType<Tuning>();
    system.files<Files, &read>("skill", ".skill");
    system.events = {"levelUp", "learned", "refused"};
    system.actions = {"gain", "learn", "respec"};
    system.named = {"learn"};
    system.onInit<Progression, &attach>();
    system.onStep<Progression, &stepAll>();
    system.onAct<Progression, &act>();
}

} // namespace progression
