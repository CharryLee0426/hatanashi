// The baton between two rooms: how many orders he has left on this run, who waits to be called, who has fallen. Owner: W0. DESIGN.md 2.6, ARCHITECTURE.md 14.2. What an order does
// in a fight is in Orders.cpp. A chapter without ChapterDef::orders has none of this, and nothing here changes anything there.
#include "RunShared.h"
#include <algorithm>

namespace hata {

using namespace run_detail;

namespace {

const ChapterOrders* OrdersOf(const RunContent& content, const RunState& run) {
    const ChapterDef* chapter = run.active ? FindChapter(content, run.chapterId) : nullptr;
    return chapter && !chapter->orders.men.empty() ? &chapter->orders : nullptr;
}

}  // namespace

std::vector<std::string> ListOfMen(const RunContent& content, const Profile& profile, std::string_view chapterId) {
    const ChapterDef* chapter = FindChapter(content, chapterId);
    if (!chapter) return {};
    std::vector<std::string> men = chapter->orders.men;
    if (chapter->orders.moreFlag.empty() || profile.HasFlag(chapter->orders.moreFlag)) men.insert(men.end(), chapter->orders.more.begin(), chapter->orders.more.end());
    return men;
}

namespace run_detail {

// Everybody is there again on the next day, in the order of the list, and nobody of them knows what the day before was like.
void BeginOrders(const RunContent& content, Profile& profile) {
    const ChapterOrders* orders = OrdersOf(content, profile.run);
    if (!orders) return;
    profile.run.orders = orders->start;
    profile.roster = ListOfMen(content, profile, profile.run.chapterId);
}

void MoreOrders(const RunContent& content, RunState& run, int more) {
    if (const ChapterOrders* orders = OrdersOf(content, run)) run.orders = std::max(run.orders, std::min(run.orders + more, orders->most));
}

void EnterWithOrders(const RunContent& content, Profile& profile, RoomKind kind) {
    RunState& run = profile.run;
    run.given = 0;
    const ChapterOrders* orders = OrdersOf(content, run);
    if (!orders) return;
    if (kind == RoomKind::Rest) {
        MoreOrders(content, run, orders->rest);
        for (int i = 0; i < orders->restMen && !run.fallen.empty(); ++i) {              // who fell first is back first
            Note(profile.roster, run.fallen.front());
            run.fallen.erase(run.fallen.begin());
        }
    }
    if (kind == RoomKind::Boss) run.orders = orders->boss;                              // neither fewer nor more: six bundles in a row beat him for whoever has never seen him
}

}  // namespace run_detail

void RunDirector::HandBaton(CombatWorld& world, FighterId hero) {
    const Fighter* f = world.Find(hero);
    if (!f || !f->def.canOrder || !OrdersOf(content_, profile_.run)) return;
    book_ = ++books_;
    booked_ = 0;
    profile_.run.given = 0;                                                             // the room begins anew with this world
    world.TakeBaton(hero, profile_.run.orders, profile_.roster, book_);
}

void RunDirector::KeepOrders(const CombatWorld& world) {
    RunState& run = profile_.run;
    const Baton* baton = world.Orders();
    if (!baton || book_ == 0 || baton->book != book_ || !OrdersOf(content_, run)) return;
    run.orders = std::max(run.orders - (baton->given - run.given), 0);                   // more than he had: those with whom somebody has helped him out (Reinforce)
    run.given = baton->given;
    for (; booked_ < baton->fallen.size(); ++booked_) {
        const std::string& id = baton->fallen[booked_];
        if (!Has(profile_.roster, id)) continue;                                        // a stranger
        run.fallen.push_back(id);
        const auto before = std::find_if(profile_.falls.begin(), profile_.falls.end(), [&](const auto& one) { return one.first == id; });
        if (before == profile_.falls.end()) profile_.falls.emplace_back(id, 1); else before->second = std::min(before->second + 1, kMaxCount);
    }
    // Who is still under way comes back to the end of the list whatever happens to this room: only who has fallen is gone. Strangers (CombatWorld::Reinforce) never come onto it.
    std::vector<std::string> men;
    const auto keep = [&](const std::string& id) { if (!Has(run.fallen, id) && !Has(men, id) && Has(profile_.roster, id)) men.push_back(id); };
    for (const std::string& id : baton->men) keep(id);
    for (const std::string& id : profile_.roster) keep(id);
    profile_.roster = std::move(men);
}

int FallsOf(const Profile& profile, std::string_view man) {
    for (const auto& [id, count] : profile.falls) if (id == man) return count;
    return 0;
}

}  // namespace hata
