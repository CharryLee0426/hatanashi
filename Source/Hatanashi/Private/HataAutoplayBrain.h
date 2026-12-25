#pragma once
// How the unattended player decides. Needs no Unreal types, so it can be tuned in a simulator without the engine.
//
// It sees what is on the map and nothing else: positions, stances and the ticks of each attack, but not what an enemy
// is going to do next. It plays a few of its options forward with the real rules, assuming that enemies only finish what
// they have begun, and takes the best. That is quicker and more exact than a person, but it is no cheating: every
// decision goes through a key or a stick, and the fight answers it like anybody else's.
#include "Hata/Narrative.h"
#include "Hata/Run.h"

namespace hata::autoplay {

struct Obstacle { Vec2 at; float radius; };
// A man of the mound. Nobody gets rid of him but by stopping him within `radius` of his own stake: anywhere else he stands up again.
struct Led { FighterId man = kNoFighter; Vec2 stake; float radius = 0.0f; };

// A place that he wants to be at as long as nothing is urgent. Without a radius there is none.
struct Errand { Vec2 at; float radius = 0.0f; };

struct View {
    const CombatWorld* world = nullptr;
    FighterId me = kNoFighter;
    const KitDef* kit = nullptr;
    std::string bossState;                    // BrainMemory::mechanicState of a boss, if there is one
    Vec2 centre;                              // of the ground a fight can use
    std::vector<float> reach{11.0f};          // how far that goes, in equal steps around the centre from the x axis on
    std::vector<Obstacle> posts;
    int batch = 1;                            // steps that pass before the next decision counts: more than one below 60 frames a second
    std::vector<Led> led;                     // everybody who has a stake
    FighterId first = kNoFighter;             // the man who runs to a bell and strikes nobody: he is to fall before anybody else, wherever he runs
    FighterId spared = kNoFighter;            // the same man, when he is to get there: nobody is struck at while he is near
    Errand stay;                              // see Plants
};

enum class Button : std::uint8_t { None, Light, Thrust, Heavy, Dodge };
struct Hands {
    Vec2 stick;                               // on the ground, at most 1 long
    Button press = Button::None;
    Vec2 aim;                                 // where the press should go
    bool guard = false, brace = false;        // held
    FighterId watch = kNoFighter;             // whom to look at
    bool leads = false;                       // a man of the mound is on his way to his stake ...
    Vec2 post;                                // ... and comes there when I stand here
};
Hands Fight(const View& view);

// His banner, as the bannerman of Tests/Core/BotsBanner.h uses it: with two of them around him he plants it, keeps near it and before it, takes it back
// when it is of no use any more, and leaves it to them when it is about to fall. True: the key is down on this step, and he does nothing else.
// `beside`: he wants it to stand there. `keeps`: it is what the room asks for, so he never takes it back. `stay`: where he has to be because of it.
struct Bannerman {
    Tick stands = 0, struck = 0, again = 0, pressed = -100;       // struck: when a blow of his last landed
    int presses = 0;
    bool giving = false, useless = false;
};
bool Plants(const View& view, Bannerman& mind, Errand beside, bool keeps, Errand& stay);

// His orders, as the test players of Tests/Core/Career5.h and BotsGenkei.h give them: with what he sees he takes the one that fits those who stand there, keeps them
// for those who look dangerous, and does not press the key while a blow is on its way. Against somebody who gives orders himself: the one that beats his.
// None: he gives none on this step. `fightsAfter`: rooms that are still to come before the last one; he keeps one order for each.
struct Orderly {
    Tick again = 0;
    std::string answered;                                         // the order of the boss that he has answered already
};
OrderKind Calls(const View& view, Orderly& mind, int fightsAfter, Vec2& aim);

// Choices between rooms. Wants names the room that a script has to reach, for example the hidden well.
int PickDoor(const RunContent& content, const Profile& profile, const std::vector<RoomChoice>& doors, float maxHealth, std::string_view wants);
int PickBoon(const std::vector<BoonDef>& offers, const std::vector<int>& prices, int coins);          // -1 when it can pay for none

}  // namespace hata::autoplay
