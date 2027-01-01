// A hero who earns experience, levels up and learns skills.
#include "progression/sim/Progression.h"

#include "mealkit/editor/ModuleDemo.h"

namespace {

using mealkit::u32;
using namespace progression;

constexpr const char* kTitles[] = {"Toughness", "Sprint", "Double jump"};
constexpr const char* kAbout[] = {"More health, three ranks", "Run faster", "Level 3, after Sprint"};

Book demoBook() {
    Book book;
    book.skills = 3;
    book.skill[0] = {1, 3, 1, 1, kNone};
    book.skill[1] = {2, 1, 1, 2, kNone};
    book.skill[2] = {3, 1, 2, 3, 1};
    return book;
}

} // namespace

MEALKIT_MODULE_DEMO(progression_demo, "progression", "Earn experience, level up and learn skills") {
    static mealkit::editor::ModuleDemo demo;
    static Book book = demoBook();
    static Hero hero;
    static Tuning tuning;

    demo.begin(window, "Experience, levels and a small skill tree. The skills are text files; the hero is game state.");
    if (demo.restarted()) hero = {};
    const auto earnXp = [&](u32 amount) {
        demo.event("+%u experience", amount);
        if (gain(hero, tuning, amount)) demo.event("level %u!", hero.level);
    };

    demo.beginMain();
    char words[96];
    std::snprintf(words, sizeof(words), "Level %u    %u skill points", hero.level, hero.points);
    demo.section(words);
    const u32 need = needed(hero.level, tuning);
    std::snprintf(words, sizeof(words), "%u / %u experience", hero.xp, need);
    demo.bar(need ? static_cast<float>(hero.xp) / static_cast<float>(need) : 1.0f, words, ImGui::GetFontSize() * 1.8f);
    demo.section("Skills");
    if (ImGui::BeginTable("##skills", 3, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_PadOuterX)) {
        ImGui::TableSetupColumn("##what", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("##rank", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 7.0f);
        ImGui::TableSetupColumn("##learn", ImGuiTableColumnFlags_WidthFixed, ImGui::GetFontSize() * 6.0f);
        for (u32 i = 0; i < book.skills; ++i) {
            const Skill& s = book.skill[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFontSize() * 2.6f);
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(kTitles[i]);
            ImGui::TextDisabled("%s", kAbout[i]);
            ImGui::TableNextColumn();
            ImGui::Text("%u / %u  (cost %u)", hero.rank[i], s.ranks, s.cost);
            ImGui::TableNextColumn();
            ImGui::BeginDisabled(canLearn(hero, book, i) != Result::Ok);
            if (demo.button("Learn", -FLT_MIN) && learn(hero, book, i) == Result::Ok) demo.event("learned %s", kTitles[i]);
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    demo.endMain();

    demo.beginSide();
    demo.section("Do something");
    if (demo.button("Beat an enemy (+60)", -FLT_MIN)) earnXp(60);
    if (demo.button("Finish a quest (+250)", -FLT_MIN)) earnXp(250);
    if (demo.button("Forget all skills", -FLT_MIN) && respec(hero, book)) demo.event("skills forgotten, points back");
    demo.endSide();

    demo.lookFor({{"Finish a quest", "Extra experience carries into the next level."}, {"Learn Sprint", "Only then can Double jump be learned."}});
    demo.events();
    demo.code("const u32 levels = progression::gain(slot.hero, tuning.progression, 60);\n"
              "progression::learn(slot.hero, book, press.skill); // from the player's confirmed command");
}
