# Levels and Skills

Experience fills a level bar, each level gives skill points, and players spend them on a list of skills you write as text.

- Version 0.1.2, engine 0.9.74 or later, requires the `sim` engine module
- State: `progression::Hero`
- Code: `sim/Progression.h` (rules and saving), `sim/ProgressionSystem.cpp` (registered system), `view/ProgressionView.h` (screen), `editor/Demo.cpp` (demo in the editor)

## Adding

```
tools\module.ps1 add -Project <your project> progression
```

Copy `modules/progression/docs/examples/hero.skill` to your project's `assets/skill/` and edit it.

## Writing skills

```
@format skill 1

skill double_dash
  title Double dash
  after dash
  level 5
  cost 2
```

| Line | Meaning |
|---|---|
| `ranks` | How often it can be learned (default 1) |
| `cost` | Points per rank (default 1) |
| `level` | Level needed (default 1) |
| `after` | A skill that needs at least one rank first |
| `title`, `about` | Strings keys or the text |

At most 32 skills.

## Designer surface

```
kind Pawn
  use progression
    firstLevelXp 100
    moreXpPerLevel 50
order
  progression
```

Under `kind Match` instead, the party shares one level. Going from level n to n+1 takes `firstLevelXp + (n-1) * moreXpPerLevel`; `maxLevel` (50) and `pointsPerLevel` (1) are settings too.

| | Names |
|---|---|
| Events | `levelUp` (once per level), `learned`, `refused`. `from` picks a skill |
| Actions | `gain` (amount of experience), `learn` (with a skill), `respec` (forgets all, points back) |

Experience for finished quests:

```
row quest_xp
when quest.completed
run progression.gain
amount 50
```

**Respawns.** On `kind Pawn`, experience, level and skills belong to that one character object. If your game makes a new Pawn at every respawn (projects from the templates do after a fall), the new one starts over. Either let the same Pawn come back, as `health` does with `respawn`, or have the game declare a `Player` kind and put the system there. That takes a little code: `systems.setup(composition, {"Pawn", "Player"}, ...)`, `systems.place(state.parts, "Player", slot, tick)` for every player at match start and when one joins, and `mealkit::sim::Id<PlayerSlot>{slot, 1}` as the id for `systems.act`. A flow row stays with the object that reported the event, so it does not reach from a `Pawn` system to a `Player` system.

## From code

```cpp
#include "progression/sim/Progression.h"
MEALKIT_FIELD(progression::Hero, hero, {}, "Hero");

const auto levels = progression::gain(state.hero, tuning.progression, 25);
if (progression::learn(state.hero, files.book, files.skill("dash")) == progression::Result::Ok) unlockDash();
```

## Saving

`progression::save(hero, files.book)` gives a `Saved` for your SaveData, `progression::load(hero, files.book, tuning, saved)` brings it back. Skills are saved by name. In multiplayer, send `Saved` with the match start data.

## The screen

`assets/ui/skill_window.ui` shows the level, experience, points and 8 skills. With the registered system fill it with `fill(vm, component, files, ctx.strings, first)`, from code with `fill(vm, hero, files, progression::needed(hero.level, tuning), ctx.strings, first)`, set `vm.open`, and handle `progression.learn`: the row's `index` is the skill.

A button press reaches only this PC: send it to the simulation as a command (`mealkit::sim::sendCommand`, the row number in it) and act on it in `World::step()`, so every player sees the same result.

## Version history

- 0.1.3: the game text in Japanese, Chinese (Simplified and Traditional), Spanish, French, German and Brazilian Portuguese (machine translated)
- 0.1.2: the docs say what a respawn resets on `kind Pawn`, and how to keep it
- 0.1.0: first version
