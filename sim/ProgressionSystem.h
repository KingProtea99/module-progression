#pragma once

#include "progression/sim/Progression.h"

#include "mealkit/core/Composition.h"

#include <string>
#include <string_view>
#include <vector>

// The registered system (sim/ProgressionSystem.cpp, docs/index.md "Designer surface"): its skills are the project's
// assets/skill/*.skill files
namespace progression {

// What the files hold. View code reads it with runner.fileData<progression::Files>("progression")
struct Files {
    Book book;
    u32 numbering = 0;               // changes when skills are numbered differently
    std::vector<std::string> names;  // skill names
    std::vector<std::string> titles; // per skill: a strings key or the text
    std::vector<std::string> abouts; // per skill: the description

    u32 skill(std::string_view name) const {
        for (u32 i = 0; i < names.size(); ++i)
            if (names[i] == name) return i;
        return kNone;
    }
};

// Reads .skill texts. Also usable without composition.
bool read(Files& out, const std::vector<mealkit::systems::SourceFile>& files, mealkit::systems::FileNames& names, std::vector<std::string>& errors);

// State of the registered system
MEALKIT_STRUCT(Progression) {
    MEALKIT_FIELD(Hero, hero, {}, "Hero");
    MEALKIT_FIELD(u32, needed, 0, "Experience the next level takes (0: highest level)");
    MEALKIT_FIELD(u32, files, 0, "Which skill files the numbers belong to");
};

inline const Progression* progressionOf(const mealkit::systems::ComponentStore& parts, const char* kind = mealkit::systems::kMatchKind,
                                        u32 slot = 0) {
    return parts.find<Progression>(kind, slot, "progression");
}

} // namespace progression
