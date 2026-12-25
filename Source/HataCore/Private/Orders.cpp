// The baton of command: three orders, and the men who answer them. Owner: package W0 of chapter 5. DESIGN.md 2.6 has the numbers, ARCHITECTURE.md 14.2 the
// rules and 14.3 who calls what. The brain of a man who has been ordered is in EnemyAllies.cpp.
// Nothing here is done in a world in which nobody has taken the baton, and nothing draws a random number.
#include "CombatShared.h"

namespace hata {
namespace {

using namespace combat_detail;

constexpr float kApartBehind = 1.2f;            // metres to either side of the line on which they come running
constexpr float kFanBehind = 1.5f;              // the gunners stand behind him: from here the fan of a volley opens, so that whoever stands beside him is in it
constexpr float kGripReach = 0.5f;              // so near, chest to chest, he takes hold of him
constexpr float kAsideCosts = 6.0f;             // whom he does not point at counts as that much farther away, and twice as much behind him
constexpr float kOwnWay = 0.3f;                 // of two who stand side by side each of the men takes the one on his own side
constexpr float kNeighbour = 4.0f;              // whoever stands so near to the one who is held is the one from whom he is dragged away
constexpr float kRound = 3.5f;                  // metres a second at which he goes round him while he drags him
constexpr float kHeldPace = 0.4f;               // and at that share of his pace he can still walk
constexpr float kAtHisPlace = 0.6f;
constexpr Tick kWaitsForBody = 180;             // for a man whom the engine has not brought
constexpr Tick kNobodyToHold = 60, kGivesUp = 300, kStandsBy = 90;      // he finds nobody; he reaches nobody; and so long at most does it take until a bundle counts as being in its place
constexpr Tick kLooksAgain = 10;                // while he drags him: whether he gets anywhere
constexpr const char* kGrip = "order_charge";

bool CanHold(const Fighter& leader, const Fighter& f) { return f.team != leader.team && InFight(f) && f.health > 0.0f && !f.boss && !f.unseen; }
bool Front(const Fighter& man, Vec2 from) { return DotOf(man.facing, UnitOr(from - man.position, man.facing)) >= 0.5f; }

}  // namespace

const char* NameOf(OrderKind kind) { return kind == OrderKind::Volley ? "volley" : kind == OrderKind::Charge ? "charge" : kind == OrderKind::Shield ? "shield" : ""; }
bool Beats(OrderKind mine, OrderKind his) {
    return (mine == OrderKind::Shield && his == OrderKind::Volley) || (mine == OrderKind::Volley && his == OrderKind::Charge) || (mine == OrderKind::Charge && his == OrderKind::Shield);
}

// ---- Who has it, and what he may do --------------------------------------------------------------------------------------------

void CombatWorld::TakeBaton(FighterId id, int orders, std::vector<std::string> men, int book) {
    baton_.clear();
    if (!Find(id)) return;
    Baton baton;
    baton.who = id;
    baton.left = std::max(orders, 0);
    baton.men = std::move(men);
    baton.book = book;
    baton_.push_back(std::move(baton));
}

OrderBar CombatWorld::WhyNot(FighterId id, OrderKind kind) const {
    const Fighter* f = Find(id);
    if (!f || !f->def.canOrder || baton_.empty() || baton_.front().who != id || kind == OrderKind::None) return OrderBar::NotHis;
    const Baton& baton = baton_.front();
    if (baton.away) return OrderBar::Away;
    if (baton.kind != OrderKind::None) return OrderBar::UnderWay;
    if (std::none_of(fighters_.begin(), fighters_.end(), [&](const Fighter& other) { return other.team != f->team && StillCounts(other); })) return OrderBar::NoFoe;
    return baton.left <= 0 ? OrderBar::Spent : baton.men.empty() ? OrderBar::NoMen : OrderBar::None;
}

int CombatWorld::OrdersGiven(FighterId id) const { return !baton_.empty() && baton_.front().who == id ? baton_.front().given : 0; }

const OrderMan* CombatWorld::OrderOf(FighterId body) const {
    if (body == kNoFighter || baton_.empty()) return nullptr;
    for (const OrderMan& man : baton_.front().sent) if (man.body == body && !man.back) return &man;
    return nullptr;
}

void CombatWorld::Reinforce(FighterId id, int orders, std::string_view stranger) {
    if (baton_.empty() || baton_.front().who != id) return;
    Baton& baton = baton_.front();
    baton.left = std::max(baton.left, orders);
    while (static_cast<int>(baton.men.size()) < orders) baton.men.emplace_back(stranger);
}

void CombatWorld::PutAway(FighterId id) {
    Fighter* f = FindMutable(id);
    if (!f) return;
    if (f->action.kind == CommandKind::Plant || f->action.kind == CommandKind::Order) if (f->phase == Phase::Startup) { f->phase = Phase::Idle; f->phaseTick = 0; f->moveIndex = -1; }
    if (f->plant.banner != 0) RemoveProp(f->plant.banner);
    f->plant = {};
    f->def.canPlant = f->def.canOrder = false;
    f->gains = {};
    if (baton_.empty() || baton_.front().who != id) return;
    Baton& baton = baton_.front();
    baton.away = true;
    baton.asked = OrderKind::None;
    if (baton.kind == OrderKind::None) return;
    baton.worked = true;                                                                // it is taken back, and not wasted
    for (OrderMan& man : baton.sent) if (!man.back) Dismiss(man);
    CloseOrder();
}

// ---- Giving one ----------------------------------------------------------------------------------------------------------------

void CombatWorld::Obey() {
    Baton& baton = baton_.front();
    Fighter* f = FindMutable(baton.who);
    if (!f) return;
    const OrdersDef& def = f->def.orders;
    if (baton.asked != OrderKind::None) {
        if (now_ >= baton.until || !InFight(*f) || WhyNot(baton.who, baton.asked) != OrderBar::None) baton.asked = OrderKind::None;
        else if (f->hitstop > 0) ++baton.until;                                         // as with every other press
        else if (CanBegin(*f)) {
            const std::string& move = baton.asked == OrderKind::Volley ? def.volleyMove : baton.asked == OrderKind::Charge ? def.chargeMove : def.shieldMove;
            if (BeginStill(*f, move, CommandKind::Order, UnitOr(baton.askedAim, f->facing))) baton.asked = OrderKind::None;
        }
    }
    const MoveDef* move = MoveAt(f->def, f->moveIndex);
    if (f->action.kind == CommandKind::Order && f->phase == Phase::Active && f->phaseTick == 0 && move && baton.landed != f->action.swing) {
        baton.landed = f->action.swing;                                                 // a blow on this very tick keeps him on it, as with the banner: it counts once all the same
        const OrderKind kind = move->id == def.volleyMove ? OrderKind::Volley : move->id == def.chargeMove ? OrderKind::Charge : OrderKind::Shield;
        if (WhyNot(baton.who, kind) == OrderBar::None) Give(*f, kind);
    }

    // Whoever holds and whoever is held walk together, whatever the two of them want.
    if (baton.kind == OrderKind::Charge) for (OrderMan& man : baton.sent) {
        if (man.back || man.busy == 0) continue;
        Fighter& mine = *FindMutable(man.body);
        Fighter* his = FindMutable(man.whom);
        if (!his || !InFight(*his)) continue;
        const Tick since = now_ - man.busy;
        if (since > def.charge.pullTicks || def.charge.pullTicks <= 0) {
            if (his->phase == Phase::Idle || his->phase == Phase::Guard) his->desiredVelocity = his->desiredVelocity * kHeldPace;
            continue;
        }
        const float pace = def.charge.pull * static_cast<float>(kTicksPerSecond) / static_cast<float>(def.charge.pullTicks);
        if (since % kLooksAgain == 0) {                                                 // a wall or a rail is in the way: then back past his leader
            if (LengthOf(his->position - man.mark) < pace * static_cast<float>(kLooksAgain) * kFixedDt * 0.5f && his->hitstop == 0 && mine.hitstop == 0) man.way = UnitOr(baton.at - his->position, man.way * -1.0f);
            man.mark = his->position;
        }
        if (his->hitstop == 0) his->desiredVelocity = man.way * pace;
        // He pulls and does not push: he goes round to that side, and the one whom he holds turns after him and shows the leader his flank.
        const Vec2 place = his->position + man.way * (mine.def.radius + his->def.radius + kGripReach * 0.5f) - mine.position;
        const float far = LengthOf(place);
        if (mine.hitstop == 0 && mine.phase != Phase::Stagger && mine.phase != Phase::Broken) mine.desiredVelocity = man.way * pace + UnitOr(place, man.way) * std::min(far * 8.0f, kRound);
    }
}

void CombatWorld::Give(Fighter& f, OrderKind kind) {
    Baton& baton = baton_.front();
    const OrdersDef& def = f.def.orders;
    const int wanted = kind == OrderKind::Volley ? def.volley.men : kind == OrderKind::Charge ? def.charge.men : def.shield.men;
    --baton.left;
    ++baton.given;
    baton.kind = baton.last = kind;
    baton.since = baton.lastAt = now_;
    baton.at = f.position;
    baton.aim = f.facing;
    baton.worked = false;
    baton.rounds = 0;
    baton.sent.clear();
    baton.stopped.clear();
    for (int i = 0; i < wanted && !baton.men.empty(); ++i) {
        OrderMan man;
        man.id = std::move(baton.men.front());
        baton.men.erase(baton.men.begin());
        baton.sent.push_back(std::move(man));
    }
    const int sent = static_cast<int>(baton.sent.size());
    Tell(WorldEventKind::OrderGiven, f.id, sent, f.position, NameOf(kind));
    if (kind == OrderKind::Volley) return;
    const Vec2 left{-baton.aim.y, baton.aim.x};
    for (int i = 0; i < sent; ++i) {
        const float aside = kApartBehind * (static_cast<float>(sent - 1) * 0.5f - static_cast<float>(i)) * (kind == OrderKind::Shield ? -2.0f : 2.0f);      // each on the side on which he will stand
        Tell(WorldEventKind::ManComes, f.id, i, baton.at - baton.aim * def.from + left * aside, baton.sent[static_cast<std::size_t>(i)].id);
    }
}

FighterId CombatWorld::AddOrdered(const FighterDef& def, int man, Vec2 at) {
    if (baton_.empty()) return kNoFighter;
    Baton& baton = baton_.front();
    if ((baton.kind != OrderKind::Charge && baton.kind != OrderKind::Shield) || man < 0 || man >= static_cast<int>(baton.sent.size())) return kNoFighter;
    OrderMan& one = baton.sent[static_cast<std::size_t>(man)];
    const Fighter& leader = *Find(baton.who);
    if (one.body != kNoFighter || one.back || !InFight(leader)) return kNoFighter;
    const OrdersDef orders = leader.def.orders;
    FighterDef his = def;
    his.maxHealth = orders.man.health;
    his.maxPosture = orders.man.posture;
    his.moveSpeed = orders.man.speed;
    his.radius = orders.man.radius;
    his.turnDegreesPerSecond = 720.0f;
    his.guardMoveScale = 1.0f;
    his.downTicks = 0;
    his.parryWindow = 0;
    his.counter = {};
    his.cover = baton.kind == OrderKind::Shield ? CoverDef{orders.shield.radius, orders.shield.hits} : CoverDef{};
    const FighterId id = Add(his, leader.team, at, baton.aim);
    Fighter& f = *FindMutable(id);
    f.ordered = true;
    f.retires = orders.spares;
    one.body = id;
    one.since = std::max(now_, 1);
    return id;
}

// ---- A volley ------------------------------------------------------------------------------------------------------------------

// The fan is that of the moment in which he gave the order. The gunners fire at the nearest, whether anything shelters him or not: then it is the Cover that has it.
void CombatWorld::VolleyContacts(std::vector<Contact>& contacts) {
    Baton& baton = baton_.front();
    if (baton.kind != OrderKind::Volley) return;
    const Fighter& f = *Find(baton.who);
    const OrdersDef::Volley def = f.def.orders.volley;
    const Tick due = baton.since + def.after + static_cast<Tick>(baton.rounds) * def.again;
    if (now_ < due) return;
    const float share = baton.rounds == 0 ? 1.0f : def.againShare;
    const Vec2 from = baton.at - baton.aim * kFanBehind;
    const float edge = RotationOf(std::clamp(def.halfAngle, 0.0f, 180.0f)).cos;
    struct Aimed { float distance; FighterId who; };
    std::vector<Aimed> aimed;
    for (const Fighter& t : fighters_) {
        const Vec2 way = t.position - from;
        const float distance = LengthOf(way);
        if (t.team == f.team || !InFight(t) || t.unseen || distance > def.range + kFanBehind || DotOf(UnitOr(way, baton.aim), baton.aim) < edge) continue;
        aimed.push_back({distance, t.id});
    }
    std::stable_sort(aimed.begin(), aimed.end(), [](const Aimed& a, const Aimed& b) { return a.distance < b.distance; });
    if (aimed.size() > baton.sent.size()) aimed.resize(baton.sent.size());               // one ball for each of them
    const int move = FindMove(f.def, f.def.orders.volleyMove);
    for (const Aimed& one : aimed) {
        const Fighter& t = *Find(one.who);
        const Vec2 back = UnitOr(from - t.position, baton.aim * -1.0f);
        const Prop* cover = nullptr;
        float at = 0.0f;
        for (const Prop& prop : props_) {
            const Vec2 offset = prop.position - t.position;
            const float along = DotOf(offset, back);
            if (prop.def.kind != PropKind::Cover || prop.def.side == f.team || along <= 0.0f || along >= one.distance || std::fabs(CrossOf(back, offset)) > prop.def.radius) continue;
            if (!cover || along > at) { cover = &prop; at = along; }                     // the first one that the ball comes to
        }
        if (cover) { HitProp(cover->id, 1, 0.0f, f.id, cover->position); continue; }
        Contact c;
        c.attacker = f.id;
        c.target = t.id;
        c.moveIndex = move;
        c.swing = ++swings_;
        c.ranged = true;
        c.telegraph = Telegraph::Projectile;
        c.direction = back * -1.0f;
        c.outcome = HitOutcome::Hit;                                                     // there is no blade that turns a ball
        c.damage = def.damage * share * t.volleyTaken;
        c.postureDamage = def.posture * share * t.volleyTaken;
        c.stops = t.volleyTaken >= 1.0f;                                                 // whoever turns aside from it is not stopped by it either
        contacts.push_back(c);
        baton.worked = true;
    }
    ++baton.rounds;
}

// ---- What becomes of those who have come ---------------------------------------------------------------------------------------

FighterId CombatWorld::WhomToHold(const OrderMan& man) const {
    const Baton& baton = baton_.front();
    const Fighter& leader = *Find(baton.who);
    const Fighter* best = nullptr;
    float least = 0.0f;
    for (const Fighter& f : fighters_) {
        if (!CanHold(leader, f) || std::any_of(baton.sent.begin(), baton.sent.end(), [&](const OrderMan& other) { return &other != &man && !other.back && other.whom == f.id; })) continue;
        const Vec2 way = f.position - baton.at;
        const float own = LengthOf(f.position - fighters_[static_cast<std::size_t>(man.body)].position) * kOwnWay;
        const float counts = LengthOf(way) + (1.0f - DotOf(UnitOr(way, baton.aim), baton.aim)) * kAsideCosts + own;
        if (!best || counts < least) { best = &f; least = counts; }
    }
    return best ? best->id : kNoFighter;
}

// He is done, and goes back to the end of the list.
void CombatWorld::Dismiss(OrderMan& man) {
    man.back = true;
    baton_.front().men.push_back(man.id);
    Fighter* f = FindMutable(man.body);
    if (!f) return;
    f->holding = kNoFighter;
    if (f->out) return;
    std::erase_if(buffer_, [&](const Buffered& b) { return b.id == f->id; });
    f->phase = Phase::Idle;
    f->phaseTick = 0;
    f->moveIndex = -1;
    f->hitstop = f->pushTicks = f->slowTicks = 0;
    f->desiredVelocity = {};
    f->out = true;
    Tell(WorldEventKind::ManGoes, f->id, static_cast<std::int32_t>(&man - baton_.front().sent.data()), f->position, man.id);
}

void CombatWorld::CloseOrder() {
    Baton& baton = baton_.front();
    if (!baton.worked) Tell(WorldEventKind::OrderWasted, baton.who, -1, baton.at, NameOf(baton.kind));
    baton.kind = OrderKind::None;
    baton.over = now_;
    baton.sent.clear();
    baton.stopped.clear();
}

void CombatWorld::Serve() {
    Baton& baton = baton_.front();
    if (baton.kind == OrderKind::None) return;
    const Fighter leader = *Find(baton.who);
    const OrdersDef& def = leader.def.orders;
    if (baton.kind == OrderKind::Volley) {
        if (baton.rounds < (def.volley.again > 0 ? 2 : 1)) return;
        for (OrderMan& man : baton.sent) Dismiss(man);
        CloseOrder();
        return;
    }
    const bool over = !InFight(leader);
    int place = 0;
    for (OrderMan& man : baton.sent) {
        const int mine = place++;
        if (man.back) continue;
        if (man.body == kNoFighter) { if (over || now_ - baton.since > kWaitsForBody) Dismiss(man); continue; }
        Fighter& f = *FindMutable(man.body);
        if (f.phase == Phase::Dead) {
            man.back = man.fell = true;
            f.holding = kNoFighter;
            baton.fallen.push_back(man.id);
            continue;
        }
        if (f.out) {                                                                    // OrdersDef::spares
            Tell(WorldEventKind::ManRetires, f.id, mine, f.position, man.id);
            Dismiss(man);
            continue;
        }
        if (over) { Dismiss(man); continue; }
        if (baton.kind == OrderKind::Shield) {
            if (f.coverHits < f.def.cover.hits) baton.worked = true;
            if (f.coverHits <= 0) { Dismiss(man); continue; }
            const ShieldPlace his = PlaceBefore(leader, def.shield, f.def.radius, mine, static_cast<int>(baton.sent.size()));
            if (man.busy == 0 && (LengthOf(f.position - his.at) <= kAtHisPlace || now_ - man.since >= kStandsBy)) man.busy = now_;
            if (man.busy > 0 && now_ - man.busy >= def.shield.ticks) { baton.worked = true; Dismiss(man); }        // whoever had his peace behind them has used them well
            continue;
        }
        const Fighter* whom = Find(man.whom);
        if (man.busy > 0) {
            const Tick since = now_ - man.first;
            const bool holds = whom && CanHold(leader, *whom);
            if (holds && def.charge.every > 0 && since > 0 && since % def.charge.every == 0) Inflict(f.id, man.whom, 0.0f, def.charge.posture, kGrip, -1);
            if (since >= def.charge.ticks) { Dismiss(man); continue; }
            if (holds) continue;
            man.busy = 0;                                                                // that one lies there: the next
            man.whom = f.holding = kNoFighter;
            man.since = now_;
        }
        if (!whom || !CanHold(leader, *whom)) {
            man.whom = WhomToHold(man);
            whom = Find(man.whom);
            if (!whom && now_ - man.since >= kNobodyToHold) Dismiss(man);
            if (!whom) continue;
        }
        if (now_ - man.since >= kGivesUp) { Dismiss(man); continue; }
        const Vec2 to = whom->position - f.position;
        if (LengthOf(to) > f.def.radius + whom->def.radius + kGripReach || (f.phase != Phase::Idle && f.phase != Phase::Guard) || Charging(*whom)) continue;        // whoever runs into him, see AtTheMen
        man.busy = now_;
        if (man.first == 0) man.first = now_;
        man.mark = whom->position;
        f.holding = whom->id;
        baton.worked = true;
        // Away from the one who stands beside him; where nobody does, off to the side, each of the two men to his own.
        const Fighter* beside = nullptr;
        for (const Fighter& other : fighters_) {
            if (other.id == whom->id || other.team != whom->team || !InFight(other)) continue;
            const float far = LengthOf(other.position - whom->position);
            if (far <= kNeighbour && (!beside || far < LengthOf(beside->position - whom->position))) beside = &other;
        }
        const Vec2 off = UnitOr(whom->position - leader.position, baton.aim), left{-off.y, off.x};
        man.way = beside ? UnitOr(whom->position - beside->position, left) : mine % 2 == 0 ? left : left * -1.0f;
    }
    if (std::all_of(baton.sent.begin(), baton.sent.end(), [](const OrderMan& man) { return man.back; })) CloseOrder();
}

// A charge knocks down one of them and runs on. Whatever nobody can parry strikes down whoever carries a bundle. Any other blow from in front ends in the bundle,
// for him and for the leader behind him, and takes one of the hits that it withstands, once for each swing; shots and lanes end there as in every Cover. What the leader has turned
// aside himself, or slipped through, is his: nobody takes a parry from him, whoever stands before him. A blow that he has parried reaches nobody else; one through which he has slipped goes on.
bool CombatWorld::AtTheMen(Contact& c) {
    Baton& baton = baton_.front();
    if (baton.kind != OrderKind::Charge && baton.kind != OrderKind::Shield) return false;
    const Fighter& target = fighters_[static_cast<std::size_t>(c.target)];
    const Fighter* attacker = Find(c.attacker);
    const bool shields = baton.kind == OrderKind::Shield, blade = c.hazard < 0 && !c.ranged && attacker;
    const auto had = [&]() -> const Baton::Stopped* {
        for (const Baton::Stopped& one : baton.stopped) if (one.by == c.attacker && one.swing == c.swing) return &one;
        return nullptr;
    };
    if (target.id == baton.who) {
        if (c.outcome == HitOutcome::Parried && blade) baton.stopped.push_back({c.attacker, c.swing, target.id});
        if (c.outcome == HitOutcome::Parried || c.outcome == HitOutcome::PerfectDodge || c.outcome == HitOutcome::Dodged) return false;
    }
    if (OrderOf(target.id)) {
        const bool runs = blade && c.telegraph == Telegraph::Charge, torn = shields && c.telegraph == Telegraph::Unparryable && c.canStagger && c.outcome == HitOutcome::Hit;
        if (runs) {
            if (const Baton::Stopped* one = had(); one && one->man != target.id) return true;
            baton.stopped.push_back({c.attacker, c.swing, target.id});
        }
        if (runs || torn) { c.outcome = HitOutcome::Hit; c.damage = target.health; return false; }
    }
    if (!shields || !blade || c.telegraph == Telegraph::Unparryable || c.telegraph == Telegraph::Charge || (target.id != baton.who && !OrderOf(target.id))) return false;
    if (had()) return true;                                                             // it has ended in a bundle already
    const Vec2 to = attacker->position - target.position;
    for (const OrderMan& man : baton.sent) {
        const Fighter* f = man.back ? nullptr : Find(man.body);
        if (!f || !InFight(*f) || f->coverHits <= 0 || !Front(*f, attacker->position)) continue;
        const auto bundle = std::find_if(props_.begin(), props_.end(), [&](const Prop& prop) { return prop.def.kind == PropKind::Cover && prop.def.carrier == f->id; });
        if (bundle == props_.end()) continue;
        if (target.id != f->id) {
            const Vec2 offset = bundle->position - target.position, back = UnitOr(to, target.facing);
            if (DotOf(offset, back) <= 0.0f || std::fabs(CrossOf(back, offset)) > bundle->def.radius) continue;
        }
        baton.stopped.push_back({c.attacker, c.swing, f->id});
        HitProp(bundle->id, 1, 0.0f, c.attacker, bundle->position);
        return true;
    }
    return false;
}

}  // namespace hata
