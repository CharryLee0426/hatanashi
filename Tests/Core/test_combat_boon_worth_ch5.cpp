// What each boon of the general is worth on the way through chapter 5. The player is the program of BoonsCh5.h, in every way in which it can give its orders: a boon is judged by whoever makes the
// most of it, against himself without it and against somebody without it who gives the order that fits. 独行 is in the hands of somebody who gives none, and of somebody who spares them.
// What is asked: in one pair of hands for which it is made, against the same hands without it, each of them is worth at least about half of what was measured with 1000 players, and no error can
// make nothing of it. Those rows have as many players as that takes. No row is ever worth more than 3 rooms.
// Two rulers. "loses less": he never falls, and what he saves in a fight is told in rooms, as in chapter 4: a ninth of the way is one. "comes farther": he carries his wounds and falls, and it is
// how many more rooms he sees. "test_combat_boon_worth_ch5 0 1 2000" measures with 2000 players; the numbers in DESIGN.md 2.8 come from there. Nobody's feel is in them.
// Shards: 15
#include "BoonsCh5.h"

namespace {

using namespace baton;

Trip Go(int k, const Kind& kind, const Way& way, const Ids& own, bool unending) {
    static const Past past = Midway(); Profile p = Taisho(k % 4 != 0);
    const Trip t = Walk(1000000u + static_cast<std::uint64_t>(k), {kind, way, false, ""}, past, own, {}, unending, p); CHECK(!t.endless); return t;
}
struct Worth { Gain less, farther; double given = 0, men = 0; };
Worth Against(const Kind& kind, const Way& way, const Ids& own, const Way& other, int players) {
    std::vector<double> less, farther; double base = 0; Worth w;
    for (int k = 0; k < players; ++k) {
        const Trip a = Go(k, kind, other, {}, true), b = Go(k, kind, way, own, true), c = Go(k, kind, other, {}, false), d = Go(k, kind, way, own, false);
        less.push_back(a.Each() - b.Each()); base += a.Each() / players; farther.push_back(d.rooms - c.rooms); w.given += 1.0 * d.given / players; w.men += 1.0 * d.men / players;
    }
    w.less = Of(less, base / Keep().roomsBeforeBoss); w.farther = Of(farther); return w;
}

}  // namespace

int main(int argc, char** argv) {
    const Shard shard(argc, argv);
    const int players = argc > 3 ? std::max(2, std::atoi(argv[3])) : kSlowBuild ? 4 : 60;
    int job = 0;
    // In whose hands: what fits, and then the way that makes the most of it. Against whom: somebody who gives what fits and does not have it, and himself without it.
    struct Hands { Way way, other; };
    // For whom it is made, how many of them it takes, on which of the two rulers, and what it must be worth there at least.
    struct Made { const Kind* kind; Way way; int players; bool farther; double least; };
    struct Card { const char* id; std::vector<Hands> hands; Made made; };
    const std::vector<Card> all{
        {"boon_long_drum", {{kFits, kFits}, {kCharges, kFits}}, {&career5::kAverage, kCharges, 150, false, 0.75}},
        {"boon_double_shield", {{kFits, kFits}, {kShields, kFits}}, {&career5::kAverage, kShields, 500, false, 0.23}},
        {"boon_second_rank", {{kFits, kFits}, {kVolleys, kFits}}, {&career5::kAverage, kVolleys, 150, false, 0.55}},
        {"boon_called_name", {{kFits, kFits}, {kCalls, kFits}}, {&career5::kWeakest, kCalls, 500, true, 0.2}},
        {"boon_spare_men", {{kFits, kFits}, {kCharges, kFits}}, {&career5::kAverage, kCharges, 100, false, 0.22}},
        {"boon_walk_alone", {{kNever, kFits}, {kSparing, kFits}}, {&career5::kAverage, kNever, 100, false, 1.7}}};
    const std::array<const Kind*, 3> people{&career5::kCareful, &career5::kAverage, &career5::kWeakest};
    const auto tell = [](const char* what, const Kind& kind, const Way& way, const char* other, const Worth& w) {
        std::printf("  %-18s %-8s %-9s against %-9s loses less %+.2f +- %.2f rooms, comes %+.2f +- %.2f farther; %.1f orders, %.2f men lost\n", what, kind.same.same.level.name, way.name, other, w.less.mean, w.less.error, w.farther.mean, w.farther.error, w.given, w.men); std::fflush(stdout);
    };
    const auto fair = [](const Worth& w) { return kSlowBuild || (w.less.mean - 3 * w.less.error < 3.0 && w.farther.mean - 3 * w.farther.error < 3.0); };
    for (const Card& card : all) {
        if (const Made& made = card.made; shard.Owns(job++)) {
            const Worth w = Against(*made.kind, made.way, {card.id}, made.way, argc > 3 || kSlowBuild ? players : made.players); tell(card.id + 5, *made.kind, made.way, "himself", w);
            const Gain& worth = made.farther ? w.farther : w.less;
            if (!kSlowBuild) CHECK(worth.mean > made.least && worth.mean - 2 * worth.error > 0);
            CHECK(fair(w));
        }
        if (shard.Owns(job++)) for (const Kind* kind : people) for (const Hands& h : card.hands) { const Worth w = Against(*kind, h.way, {card.id}, h.other, players); tell(card.id + 5, *kind, h.way, h.other.name, w); CHECK(fair(w)); }
    }
    // And with none of them: is it worth giving orders at all, and which way.
    for (const Kind* kind : people) {
        if (!shard.Owns(job++)) continue;
        for (const Way& way : {kFits, kVolleys, kCharges, kShields, kSparing}) {
            const Worth w = Against(*kind, way, {}, kNever, players); tell("without any of them", *kind, way, "never", w);
            if (!kSlowBuild && std::string_view(way.name) == kFits.name) CHECK(w.less.mean - 3 * w.less.error > 0.5);
        }
    }
    return Report("combat_boon_worth_ch5");
}
