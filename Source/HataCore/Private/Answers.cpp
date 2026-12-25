// What somebody does with the habits of the other side: a third blow with the same key is parried, a spear that is thrust into a post is caught there, and two banners in one
// circle are both worth nothing. Owner: W0. DESIGN.md 4.4, ARCHITECTURE.md 14.2. The brain of the one who does it says when: Reading, MoveDef::caughtBy, FieldDef::meets. In a world
// where nobody says so none of this does anything.
#include "CombatShared.h"

namespace hata {

using namespace combat_detail;

namespace {

// A key is a string of moves: whichever of them he is at, it is the first one that names it.
int KeyOf(const FighterDef& def, int move) {
    for (std::size_t links = def.moves.size(); links-- > 0;) {
        const auto before = std::find_if(def.moves.begin(), def.moves.end(), [&](const MoveDef& m) { return m.next == def.moves[static_cast<std::size_t>(move)].id; });
        if (before == def.moves.end()) break;
        move = static_cast<int>(before - def.moves.begin());
    }
    return move;
}
// He sees what is done before him, unless he is busy with what he has just done himself.
bool Watches(const Fighter& f) { return f.reading.window > 0 && InFight(f) && f.phase != Phase::Recovery && f.phase != Phase::Stagger && f.phase != Phase::Broken && f.phase != Phase::Held; }

}  // namespace

int CombatWorld::SameKeys(FighterId id) const {
    const Fighter* f = Find(id);
    if (!f || f->keys.count == 0) return 0;
    for (const Fighter& reader : fighters_) if (reader.team != f->team && reader.reading.window > 0 && InFight(reader)) return now_ - f->keys.at[static_cast<std::size_t>(f->keys.count) - 1] < reader.reading.window ? f->keys.count : 0;
    return 0;
}

// After everybody has begun what he begins on this step, so that it does not matter who was asked first.
void CombatWorld::ReadKeys() {
    for (Fighter& f : fighters_) {
        if (f.action.kind != CommandKind::Attack || f.action.began != now_ || f.moveIndex < 0) continue;
        const auto reader = std::find_if(fighters_.begin(), fighters_.end(), [&](const Fighter& other) { return other.team != f.team && Watches(other); });
        if (reader == fighters_.end()) continue;
        Fighter::Keys& keys = f.keys;
        const int key = KeyOf(f.def, f.moveIndex);
        if (key != keys.key) keys = {key, 0, {}};
        if (keys.count == 2 && now_ - keys.at[0] >= reader->reading.window) { keys.at[0] = keys.at[1]; keys.count = 1; }
        if (keys.count == 1 && now_ - keys.at[0] >= reader->reading.window) keys.count = 0;
        if (keys.count < 2) { keys.at[static_cast<std::size_t>(keys.count++)] = now_; continue; }
        keys = {};                                                                      // it begins anew with the next one
        f.action.read = true;
        Tell(WorldEventKind::KeysRead, reader->id, f.id, f.position, f.def.moves[static_cast<std::size_t>(key)].id);
    }
}

// The nearest post in the line of his weapon, and how far away its middle is.
const Prop* CombatWorld::PostBefore(const Fighter& f, const MoveDef& move, float& along) const {
    const Prop* post = nullptr;
    for (const Prop& prop : props_) {
        if (prop.def.kind != PropKind::Cover || prop.def.tag != move.caughtBy) continue;
        const Vec2 offset = prop.position - f.position;
        const float ahead = DotOf(offset, f.facing);
        if (ahead <= 0.0f || ahead - prop.def.radius > move.range || std::fabs(CrossOf(f.facing, offset)) > prop.def.radius || (post && ahead >= along)) continue;
        post = &prop;
        along = ahead;
    }
    return post;
}

// Only what has struck nobody is caught: a spear that is in somebody has come to its end.
void CombatWorld::Catch() {
    for (Fighter& f : fighters_) {
        const MoveDef* move = MoveAt(f.def, f.moveIndex);
        if (!move || move->caughtBy.empty() || f.phase != Phase::Active || f.action.kind != CommandKind::Attack || f.landed || f.caught != 0) continue;
        float along = 0.0f;
        const Prop* post = PostBefore(f, *move, along);
        if (!post) continue;
        f.caught = post->id;
        Tell(WorldEventKind::Caught, f.id, post->id, f.position + f.facing * std::max(along - post->def.radius, 0.0f), post->def.tag);
    }
}

bool CombatWorld::BannersMeet() const {
    if (field_.empty()) return false;
    const FieldState& field = field_.front();
    if (!field.def.meets || field.prop == 0 || field.owner != FieldOwner::Enemy || field.circle <= 0.0f) return false;
    return std::any_of(fighters_.begin(), fighters_.end(), [&](const Fighter& f) {
        const Prop* own = f.team == Team::Player ? BannerOf(f.id) : nullptr;
        return own && !own->given && LengthOf(own->position - field.at) <= field.circle;
    });
}

}  // namespace hata
