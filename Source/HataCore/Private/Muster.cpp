// 点卯: a monk reads the list of the dead aloud, and the last of his men who has fallen stands up again. Owner: W0. DESIGN.md 3.2, ARCHITECTURE.md 14.2.
//
// While somebody who can do that stands in the fight, whoever falls on his side is not dead yet: he lies there (Phase::Down) for MusterDef::lies
// ticks. He himself is never among them, nor another one like him, nor a boss, nor whoever has been called up once already. Which of the two it is
// was settled on the step before, so that it does not matter whether the monk or his man falls first on one and the same tick. When the last who
// can call falls, all who lie are dead on that step, and so is he who has been called and is still getting up.
#include "CombatShared.h"

namespace hata {

using namespace combat_detail;

namespace {
// By the list once and never again: whoever has been called does not lie there when he falls, he is dead (LiesFor). Who lies there by his own def (FighterDef::downTicks) is called as
// often as somebody has the right to: the attendants of the last boss.
bool CanAnswer(const Fighter& f) { return f.phase == Phase::Down && !f.out && f.answers == 0; }
}  // namespace

const Fighter* CombatWorld::LastFallen(Team team, Vec2 at, float within) const {
    const Fighter* last = nullptr;
    for (const Fighter& f : fighters_) {
        if (f.team != team || !CanAnswer(f) || LengthOf(f.position - at) > within) continue;
        if (!last || f.fellOn > last->fellOn) last = &f;                                 // of two who fell on one tick the one with the lower id
    }
    return last;
}

bool CombatWorld::Answer(FighterId id, float share) {
    Fighter* f = FindMutable(id);
    if (!f || !CanAnswer(*f) || !(share > 0.0f)) return false;
    f->answers = kAnswerTicks;
    f->answersWith = share;
    Tell(WorldEventKind::Named, f->id, -1, f->position, f->def.id);
    return true;
}

std::string_view CombatWorld::Lies(FighterId id) const {
    const Fighter* f = Find(id);
    if (!f || f->phase != Phase::Down || f->out) return {};
    return f->answers > 0 ? "man_answers" : CanAnswer(*f) ? "man_lies" : "";
}

void CombatWorld::Muster() {
    // The list is read to the end: that is the one tick on which he strikes nobody.
    for (const Fighter& f : fighters_) {
        const MoveDef* move = MoveAt(f.def, f.moveIndex);
        if (!move || move->muster.lies <= 0 || f.phase != Phase::Active || f.phaseTick != 0 || f.hitstop > 0) continue;
        if (const Fighter* man = LastFallen(f.team, f.position, move->range)) Answer(man->id, move->muster.share);
    }
    for (const Team team : {Team::Player, Team::Enemy}) {
        Tick lies = 0;
        for (const Fighter& f : fighters_) if (f.team == team && InFight(f)) for (const MoveDef& move : f.def.moves) lies = std::max(lies, move.muster.lies);
        for (Fighter& f : fighters_) {
            if (f.team != team) continue;
            if (f.phase == Phase::Down && f.lies > 0 && lies == 0) Bury(f);
            else if (InFight(f)) f.lies = f.boss || f.answered || f.def.downTicks > 0 || CallsTheRoll(f.def) ? 0 : lies;
            f.drummed = false;
        }
    }
}

}  // namespace hata
