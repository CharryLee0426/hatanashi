// The rooms that ask for more than a fight. Owner: package W2. DESIGN.md 5.7 and 6.
#include "AiShared.h"
#include "Hata/Encounter.h"
#include <algorithm>
#include <iterator>
#include <string_view>

namespace hata {

namespace {
constexpr std::string_view kEncounterKinds[] = {"", "stand_guard", "warn", "bell", "seize", "rearguard", "settle", "hold_banner"};
// What each of them reads. A number that is missing would be 0, and the room would be over before it begins.
const std::vector<std::string_view> kEncounterReads[] = {{}, {"ticks", "radius", "round"}, {"need", "of", "ticks", "every"}, {"ticks", "budget"}, {"ticks", "radius"}, {"need", "every", "radius", "waveEvery", "budget"}, {}, {"ticks"}};
// What each of them may read besides.
const std::vector<std::string_view> kEncounterMay[] = {{}, {}, {}, {"runner"}, {}, {"men"}, {"need", "atOnce", "ticks", "radius", "pace", "steps", "calm"}, {"pace"}};

constexpr std::size_t kMostWhoStay = 4;

std::string LoadRound(const JsonValue& json, VolleyRound& out) {
    if (json.kind != JsonValue::Kind::Object) return "must be an object with ignite, volley, smoke and count";
    for (const auto& [key, value] : json.object) {
        Tick* const part = key == "ignite" ? &out.ignite : key == "volley" ? &out.volley : key == "smoke" ? &out.smoke : key == "count" ? &out.count : nullptr;
        if (!part) return key + " is not known here";
        if (value.kind != JsonValue::Kind::Number || !(value.number >= 1.0 && value.number <= 3600.0) || std::floor(value.number) != value.number) return key + " must be a whole number of ticks, at least 1";
        *part = static_cast<Tick>(value.number);
    }
    return out.ignite && out.volley && out.smoke && out.count ? std::string() : "needs ignite, volley, smoke and count";
}
}

Result LoadEncounter(const JsonValue& json, EncounterDef& out) {
    if (json.kind != JsonValue::Kind::Object) return Result::Fail("encounter: must be an object");
    EncounterDef def;
    const auto fail = [](std::string_view key, std::string_view why) { return Result::Fail("encounter." + std::string(key) + ": " + std::string(why)); };
    for (const auto& [key, value] : json.object) {
        if (key == "kind") {
            const auto known = std::find(std::next(std::begin(kEncounterKinds)), std::end(kEncounterKinds), value.string);
            if (known == std::end(kEncounterKinds)) return fail(key, "must be stand_guard, warn, bell, seize, rearguard, settle or hold_banner");
            def.kind = static_cast<EncounterKind>(known - std::begin(kEncounterKinds));
        } else if (key == "wellFlag") {
            if (value.string.compare(0, 5, "flag_") != 0) return fail(key, "must name a flag_");
            def.wellFlag = value.string;
        } else if (key == "runner") {
            if (value.string.compare(0, 6, "enemy_") != 0) return fail(key, "must name an enemy_");
            def.runner = value.string;
        } else if (key == "men") {
            if (value.kind != JsonValue::Kind::Array || value.array.empty() || value.array.size() > kMostWhoStay) return fail(key, "must be an array of 1 to 4 ids");
            for (const JsonValue& man : value.array) {
                if (man.string.compare(0, 5, "ally_") != 0) return fail(key, "must name an ally_");
                if (std::find(def.men.begin(), def.men.end(), man.string) != def.men.end()) return fail(key, "names " + man.string + " twice");
                def.men.push_back(man.string);
            }
        } else if (key == "pace") {
            if (value.kind != JsonValue::Kind::Number || !(value.number >= 0.25 && value.number <= 1.0)) return fail(key, "must be a share of the usual quickness, 0.25 to 1");
            def.pace = static_cast<float>(value.number);
        } else if (key == "round") {
            if (const std::string wrong = LoadRound(value, def.round); !wrong.empty()) return fail(key, wrong);
        } else {
            const bool real = value.kind == JsonValue::Kind::Number && value.number >= 0.0 && value.number <= 36000.0;
            if (key == "radius") { if (!real || value.number > 50.0) return fail(key, "must be a number of metres, at most 50"); def.radius = static_cast<float>(value.number); continue; }
            int* const whole = key == "ticks" ? &def.ticks : key == "every" ? &def.every : key == "waveEvery" ? &def.waveEvery : key == "need" ? &def.need : key == "of" ? &def.of : key == "budget" ? &def.budget : key == "atOnce" ? &def.atOnce : key == "steps" ? &def.steps : key == "calm" ? &def.calm : nullptr;
            if (!whole) return fail(key, "is not known here");
            if (!real || std::floor(value.number) != value.number) return fail(key, "must be a whole number, 0 or more");
            *whole = static_cast<int>(value.number);
        }
    }
    if (def.kind == EncounterKind::None) return fail("kind", "is missing");
    if (def.of && def.need > def.of) return fail("need", "must not be more than of");
    const std::string kind(kEncounterKinds[static_cast<std::size_t>(def.kind)]);
    const auto& reads = kEncounterReads[static_cast<std::size_t>(def.kind)];
    for (const std::string_view key : reads) {
        const JsonValue* value = json.Find(key);
        if (!value || (key != "round" && !(value->number > 0.0))) return fail(key, "a " + kind + " needs it, above 0");
    }
    for (const auto& [key, value] : json.object) {
        const auto in = [&, name = std::string_view(key)](const std::vector<std::string_view>& names) { return std::find(names.begin(), names.end(), name) != names.end(); };
        const auto& may = kEncounterMay[static_cast<std::size_t>(def.kind)];
        if (key != "kind" && key != "wellFlag" && !in(reads) && !in(may)) return fail(key, "means nothing to a " + kind);
        if (in(may) && value.kind == JsonValue::Kind::Number && !(value.number > 0.0)) return fail(key, "must be above 0; leave it out for the usual number");
    }
    if (def.kind == EncounterKind::Settle) {              // DESIGN.md, section 6
        const auto usual = [](auto& number, auto otherwise) { if (!(number > 0)) number = otherwise; };
        usual(def.need, 6);
        usual(def.atOnce, 3);
        usual(def.ticks, 240);
        usual(def.radius, 1.5f);
        usual(def.pace, 0.85f);
        usual(def.steps, 37);
        usual(def.calm, 3);
        if (def.atOnce > 6) return fail("atOnce", "must not be more than 6, as many as the screen has room for");
    }
    if (def.kind == EncounterKind::HoldBanner && !(def.pace > 0.0f)) def.pace = 1.0f;
    if (def.kind == EncounterKind::StandGuard && def.ticks % def.round.Length() != 0) return fail("ticks", "must be a number of whole rounds of " + std::to_string(def.round.Length()));
    out = std::move(def);
    return {};
}

namespace {
constexpr Tick kKnockTicks = 30;
constexpr Tick kSummonTicks = 1200;               // whoever does not go to his post is fetched as well
constexpr Tick kArriveTicks = 600;                // a man who has been sent and is not in the world by then does not come any more
constexpr int kLanesPerRound = 3;                 // as in the first phase of Gensai
constexpr int kMostWarned = 4, kMostGuards = 6;   // on the field at once
constexpr int kNextWaveAt = 1;                    // so many are left when the next ones come

// The bell. He runs a stretch, stops and looks round, and runs on, so that he is there just before the time is over, however far it is.
constexpr Tick kStretch = 90, kBeforeTime = 30;
constexpr float kSlowestRun = 0.75f;              // of his speed; a run that is slower looks like a walk
constexpr float kAtTheBell = 1.0f;                // metres from the bell to his skin, if the map does not say more
constexpr std::size_t kMostCalled = 6;

// The ferry.
constexpr int kMostAshore = 4, kInAWave = 2;      // enemies on the field at once, and how many come together
constexpr Tick kSaysItself = 600;                 // if he says nothing they step out by themselves
constexpr Tick kMeansIt = 90;                     // so long after the order the same key does not send him on board: it may have been pressed twice

// The mound.
constexpr float kPaceMetres = 0.65f;
constexpr float kStrayCos = 0.8660254f;           // 30 degrees off the way
constexpr float kAtTheStone = 1.0f;               // nearer than this there is no direction yet, and his steps begin anew. So wide is the way at its beginning, too
constexpr float kAwake = 3.0f;                    // so near the point "stand" he has come to himself
constexpr Tick kFallTicks = 180;                  // if the engine does not take him there, the men come all the same

using namespace ai_detail;

// Metres that he still has to run until he can lay hands on it; 0 = he can.
float ToTheRope(const PointDef& bell, const Fighter& f) { return std::max(0.0f, LengthOf(f.position - bell.at) - std::max(bell.radius, kAtTheBell) - f.def.radius); }
}

bool ReplacesPlan(EncounterKind kind) { return kind != EncounterKind::None && kind != EncounterKind::Bell && kind != EncounterKind::Seize && kind != EncounterKind::HoldBanner; }

// `active` as well: a lunge covers the same ground in more ticks. What does not depend on how quick he is stays as it was: reach, force, stagger.
void EncounterDirector::Shape(FighterDef& def) const {
    if (!state_.running || (def_.kind != EncounterKind::Settle && def_.kind != EncounterKind::HoldBanner)) return;
    const auto longer = [&](Tick& ticks) { if (ticks > 0) ticks = std::max<Tick>(1, static_cast<Tick>(static_cast<float>(ticks) / def_.pace + 0.5f)); };
    if (def_.kind == EncounterKind::Settle) def.downTicks = def_.ticks;
    def.moveSpeed *= def_.pace;
    def.turnDegreesPerSecond *= def_.pace;
    longer(def.dodgeTicks);
    for (MoveDef& move : def.moves) for (Tick* const part : {&move.startup, &move.active, &move.recovery, &move.cancelFrom, &move.tracking}) longer(*part);
}

void EncounterDirector::Joined(CombatWorld& world, FighterId id, int point) {
    theirs_.emplace_back(id, point);
    Fighter* const f = world.FindMutable(id);
    if (!state_.running || !f) return;
    const auto counted = std::count_if(men_.begin(), men_.end(), [](const Sent& man) { return !man.lost; });
    for (Sent& man : men_) {
        if (man.point != point || man.who != kNoFighter) continue;
        man.who = id;
        man.at = clock_;
        if (def_.kind == EncounterKind::Bell) way_ = ToTheRope(points_[static_cast<std::size_t>(point)], *f);
        if (def_.kind != EncounterKind::Settle) return;
        // Somebody who comes so late that another one has been called in his place is an enemy like any other, or the room could never be quiet.
        if (man.lost && counted >= def_.need) return;
        man.lost = false;
        f->undying = true;
        return;
    }
}

int EncounterDirector::PointOf(FighterId id) const {
    for (const auto& [who, point] : theirs_) if (who == id) return point;
    return -1;
}

bool EncounterDirector::Leads(FighterId id) const { return state_.running && def_.kind == EncounterKind::Bell && id != kNoFighter && !men_.empty() && men_.front().who == id; }

Command EncounterDirector::Lead(const CombatWorld& world, FighterId id) const {
    const Fighter* const f = world.Find(id);
    if (!f || !Leads(id)) return {};
    const Sent& man = men_.front();
    const PointDef& bell = points_[static_cast<std::size_t>(man.point)];
    const Vec2 toward = UnitOr(bell.at - f->position, f->facing);
    const Tick last = def_.ticks - kBeforeTime;
    float share = 1.0f;
    if (clock_ < last && man.at < last) {
        const Tick end = std::min(last, man.at + ((clock_ - man.at) / kStretch + 1) * kStretch);
        const float then = way_ * static_cast<float>(last - end) / static_cast<float>(last - man.at);        // so far he may still be from it when this stretch is over
        const float need = (ToTheRope(bell, *f) - then) / (static_cast<float>(end - clock_) * kFixedDt * std::max(f->def.moveSpeed, 0.1f));
        if (need <= 0.0f) return Face(toward);
        share = std::clamp(need, kSlowestRun, 1.0f);
    }
    return Walk((toward + Separation(world, *f) * 0.5f) * share);
}

bool EncounterDirector::Calms() const { return def_.kind == EncounterKind::Settle && def_.calm > 0 && state_.reached >= def_.calm; }

std::vector<int> EncounterDirector::PointsOf(std::string_view id) const {
    std::vector<int> found;
    for (std::size_t i = 0; i < points_.size(); ++i) if (points_[i].id == id) found.push_back(static_cast<int>(i));
    std::stable_sort(found.begin(), found.end(), [&](int a, int b) { return points_[static_cast<std::size_t>(a)].order < points_[static_cast<std::size_t>(b)].order; });
    return found;
}

void EncounterDirector::Start(const EncounterDef& def, const std::vector<PointDef>& points, const std::vector<std::string>& group, const std::vector<std::pair<std::string, int>>& costs, std::uint64_t seed) {
    *this = EncounterDirector();
    def_ = def;
    points_ = points;
    group_ = group;
    costs_ = costs;
    rng_ = Rng(seed);
    const std::size_t doors = PointsOf("door").size();
    if (def.kind == EncounterKind::Warn) {
        // A map with fewer doors than the data asks for must not keep anybody in the room.
        def_.of = std::min(def.of, static_cast<int>(doors));
        def_.need = std::min(def.need, def_.of);
    }
    state_.running = (def.kind == EncounterKind::StandGuard && !PointsOf("stand").empty()) || (def.kind == EncounterKind::Warn && doors > 0);
    if (def.kind == EncounterKind::Bell && !PointsOf("bell").empty()) DrawBell();
    if (def.kind == EncounterKind::Settle) {
        def_.need = std::min(def.need, static_cast<int>(group.size()));
        state_.running = def_.need > 0 && static_cast<int>(PointsOf("stake").size()) >= def.need;
    }
    if (def.kind == EncounterKind::HoldBanner) state_.running = def.ticks > 0;
    if (def.kind == EncounterKind::Seize) state_.running = !PointsOf("banner").empty();
    if (def.kind == EncounterKind::Rearguard) state_.running = !group.empty() && !def.men.empty() && !PointsOf("boat").empty() && PointsOf("post").size() >= def.men.size();
    drawnFrom_ = group.size();
    state_.left = state_.running && def.kind != EncounterKind::Settle ? def.ticks : 0;
}

int EncounterDirector::CostOf(const std::string& id) const { for (const auto& [name, cost] : costs_) if (name == id) return cost; return 0; }

// Who runs, and who comes when it has rung. Drawn at once: nothing that happens in the room changes it.
void EncounterDirector::DrawBell() {
    if (def_.runner.empty()) {
        int least = 0;
        for (const auto& [name, cost] : costs_) if (name.compare(0, 6, "enemy_") == 0 && cost > 0 && (!least || cost < least)) { least = cost; def_.runner = name; }
        if (def_.runner.empty() && !group_.empty()) def_.runner = group_.front();
    }
    state_.running = !def_.runner.empty();
    for (int budget = def_.budget; called_.size() < kMostCalled;) {
        std::vector<const std::string*> pool;
        for (auto it = group_.begin(); it != group_.end(); ++it) if (std::find(group_.begin(), it, *it) == it && CostOf(*it) > 0 && CostOf(*it) <= budget) pool.push_back(&*it);
        if (pool.empty()) break;
        called_.push_back(*pool[rng_.Below(static_cast<std::uint32_t>(pool.size()))]);
        budget -= CostOf(called_.back());
    }
    if (called_.empty() && state_.running) called_.push_back(def_.runner);              // everybody here is too dear: one more like him, so that the bell means something
}

bool EncounterDirector::Open(int point) const {
    return state_.running && def_.kind == EncounterKind::Warn && point >= 0 && point < static_cast<int>(points_.size()) && points_[static_cast<std::size_t>(point)].id == "door"
        && std::find(open_.begin(), open_.end(), point) == open_.end();
}

void EncounterDirector::Press(int point, bool down) { pressed_ = down && Open(point) ? point : -1; }

// Sends as many of the group as there is room for. They come in from the edge, so it takes a while until the world has them.
void EncounterDirector::SendWave(int most, std::vector<EncounterEvent>& events) {
    const std::size_t count = std::min(group_.size() - sent_, static_cast<std::size_t>(std::max(0, most - foes_)));
    if (!count) return;
    EncounterEvent wave{EncounterEvent::Kind::Wave};
    wave.enemies.assign(group_.begin() + static_cast<std::ptrdiff_t>(sent_), group_.begin() + static_cast<std::ptrdiff_t>(sent_ + count));
    sent_ += count;
    foes_ += static_cast<int>(count);
    sinceWave_ = 0;
    events.push_back(std::move(wave));
}

void EncounterDirector::CountFoes(const CombatWorld& world) {
    if (!sent_) return;
    ++sinceWave_;
    int standing = 0;
    for (const Fighter& f : world.Fighters()) {
        if (f.team != Team::Enemy) continue;
        standing += !f.out && f.phase != Phase::Dead;             // who lies on the ground may still stand up
        if (std::find(arrived_.begin(), arrived_.end(), f.id) == arrived_.end()) arrived_.push_back(f.id);
    }
    const int onTheWay = sinceWave_ > kArriveTicks ? 0 : std::max(0, static_cast<int>(sent_) - static_cast<int>(arrived_.size()));
    foes_ = standing + onTheWay;
}

void EncounterDirector::Finish(bool well, std::vector<EncounterEvent>& events) {
    state_.running = state_.mayLeave = false;
    state_.left = 0;
    EncounterEvent done{EncounterEvent::Kind::Done};
    done.well = well;
    events.push_back(std::move(done));
}

void EncounterDirector::StepGuard(const Fighter& player, std::vector<EncounterEvent>& events) {
    if (gone_) {
        if (foes_ <= kNextWaveAt) SendWave(kMostGuards, events);
        if (!foes_ && sent_ == group_.size()) Finish(false, events);
        return;
    }
    const PointDef& post = points_[static_cast<std::size_t>(PointsOf("stand").front())];
    const bool there = LengthOf(player.position - post.at) <= def_.radius;
    if (there && !begun_) { begun_ = true; clock_ = 0; }
    if (!there && (begun_ || clock_ >= kSummonTicks)) {
        gone_ = true;
        state_.left = 0;
        state_.progress = 0.0f;
        events.push_back({EncounterEvent::Kind::Left, PointsOf("stand").front()});
        SendWave(kMostGuards, events);
        return;
    }
    if (!begun_) { ++clock_; return; }

    const Tick tick = clock_ % def_.round.Length();
    const auto tell = [&](EncounterEvent::Kind kind) {
        const std::vector<int> ends = PointsOf("lane");
        for (const int lane : lanes_) for (const int end : ends) if (points_[static_cast<std::size_t>(end)].order == 2 * lane) { events.push_back({kind, end}); break; }
    };
    if (tick == 0) { lanes_ = VolleyLanes(kLanesPerRound, rng_); tell(EncounterEvent::Kind::Ignite); }
    if (def_.round.Fires(tick)) tell(EncounterEvent::Kind::Volley);
    if (const int count = def_.round.Counts(tick); count >= 0) events.push_back({EncounterEvent::Kind::Count, -1, count});
    ++clock_;
    state_.left = def_.ticks - clock_;
    state_.progress = static_cast<float>(clock_) / static_cast<float>(def_.ticks);
    if (clock_ >= def_.ticks) Finish(true, events);
}

void EncounterDirector::StepWarn(const Fighter& player, std::vector<EncounterEvent>& events) {
    const bool free = player.phase == Phase::Idle;
    if (!Open(pressed_)) pressed_ = -1;
    if (pressed_ != knocking_ || !free) held_ = 0;
    knocking_ = pressed_;
    if (pressed_ >= 0 && free && ++held_ >= kKnockTicks) {
        events.push_back({EncounterEvent::Kind::Knocked, pressed_});
        open_.push_back(pressed_);
        state_.reached = static_cast<int>(open_.size());
        pressed_ = knocking_ = -1;
        held_ = 0;
    }
    state_.progress = static_cast<float>(held_) / static_cast<float>(kKnockTicks);

    ++clock_;
    state_.left = std::max(0, def_.ticks - clock_);
    if (clock_ < def_.ticks) return;
    if (foes_ <= kNextWaveAt) SendWave(kMostWarned, events);
    const Tick since = clock_ - def_.ticks;
    const std::vector<int> stacks = PointsOf("stack");
    if (foes_ && since > 0 && since % def_.every == 0 && since / def_.every <= static_cast<Tick>(stacks.size())) events.push_back({EncounterEvent::Kind::Lit, stacks[static_cast<std::size_t>(since / def_.every - 1)]});
    if (!foes_ && sent_ == group_.size() && state_.reached >= def_.need) Finish(state_.reached >= def_.of, events);        // the map may have a door more than the data names
}

void EncounterDirector::Send(int point, const std::string& enemy, std::vector<EncounterEvent>& events) {
    EncounterEvent comes{EncounterEvent::Kind::Comes, point};
    comes.enemies = {enemy};
    men_.push_back({point, clock_});
    events.push_back(std::move(comes));
}

void EncounterDirector::StepBell(const CombatWorld& world, std::vector<EncounterEvent>& events) {
    const int bell = PointsOf("bell").front();
    if (men_.empty()) Send(bell, def_.runner, events);
    ++clock_;
    state_.left = std::max(0, def_.ticks - clock_);
    state_.progress = std::min(1.0f, static_cast<float>(clock_) / static_cast<float>(def_.ticks));
    const FighterId runner = men_.front().who;
    const Fighter* const f = world.Find(runner);
    if (!f) {                                                                           // nobody has come in: there is nobody who could ring it
        if (clock_ >= std::min(kArriveTicks, def_.ticks)) Finish(true, events);
        return;
    }
    if (!InFight(*f) || f->health <= 0.0f) { Finish(true, events); return; }            // before anything else: a blow that fells him with his hand on the rope has come in time
    const bool there = ToTheRope(points_[static_cast<std::size_t>(bell)], *f) <= 0.0f;
    if (!(there && f->phase == Phase::Idle) && clock_ < def_.ticks) return;             // whoever is staggered beside it does not ring it yet
    EncounterEvent rung{EncounterEvent::Kind::Bell, bell};
    rung.who = there ? runner : kNoFighter;
    events.push_back(std::move(rung));
    EncounterEvent wave{EncounterEvent::Kind::Wave};
    wave.enemies = called_;
    events.push_back(std::move(wave));
    Finish(false, events);
}

// True as long as nobody is to come yet.
bool EncounterDirector::OnTheSlope(const Fighter& player, std::vector<EncounterEvent>& events) {
    if (below_) return false;
    const std::vector<int> stones = PointsOf("pace"), stands = PointsOf("stand");
    if (stones.empty()) { below_ = true; return false; }                                // no room for a slope: he is in the mound already
    if (opened_) {
        below_ = stands.empty() || LengthOf(player.position - points_[static_cast<std::size_t>(stands.front())].at) <= kAwake || ++clock_ > kFallTicks;
        if (below_) { clock_ = 0; state_.progress = 0.0f; }
        return !below_;
    }
    const PointDef& stone = points_[static_cast<std::size_t>(stones.front())];
    const Vec2 gone = player.position - stone.at;
    const Vec2 ahead = UnitOr(stone.facing, {1.0f, 0.0f});
    const float distance = LengthOf(gone), along = DotOf(gone, ahead), beside = std::fabs(CrossOf(gone, ahead)), near = std::max(stone.radius, kAtTheStone);
    if (distance <= near) {
        if (steps_ > 0) events.push_back({EncounterEvent::Kind::Paced, stones.front(), 0});                // he has gone back to it, and whoever shows the count must hear of it
        counting_ = true;
        steps_ = 0;
    } else if (counting_ && along < distance * kStrayCos && (along < 0.0f || beside > near)) {
        counting_ = false;                                                              // until he stands at the stone again
        steps_ = 0;
        events.push_back({EncounterEvent::Kind::Paced, stones.front(), 0});
    } else if (counting_) {
        const int made = std::min(def_.steps, static_cast<int>((along + 0.001f) / kPaceMetres));
        while (steps_ < made) events.push_back({EncounterEvent::Kind::Paced, stones.front(), ++steps_});
        if (steps_ >= def_.steps) {
            opened_ = true;
            clock_ = 0;
            events.push_back({EncounterEvent::Kind::Opened, stands.empty() ? -1 : stands.front()});
        }
    }
    state_.progress = static_cast<float>(steps_) / static_cast<float>(def_.steps);
    return true;
}

void EncounterDirector::StepSettle(const CombatWorld& world, const Fighter& player, std::vector<EncounterEvent>& events) {
    if (OnTheSlope(player, events)) return;
    ++clock_;
    int here = 0;                                                                       // or on their way
    for (Sent& man : men_) {
        if (man.sits || man.lost) continue;
        const Fighter* const f = world.Find(man.who);
        if (f ? f->out || f->phase == Phase::Dead : clock_ - man.at > kArriveTicks) { man.lost = true; continue; }
        const bool gives = f && (f->phase == Phase::Stagger || f->phase == Phase::Broken || f->phase == Phase::Down);
        if (!gives || LengthOf(f->position - points_[static_cast<std::size_t>(man.point)].at) > def_.radius) { ++here; continue; }
        man.sits = true;
        ++state_.reached;
        EncounterEvent settled{EncounterEvent::Kind::Settled, man.point};
        settled.who = man.who;
        events.push_back(std::move(settled));
    }
    const std::vector<int> stakes = PointsOf("stake");
    const std::size_t most = std::min(group_.size(), stakes.size());
    for (; here < def_.atOnce && state_.reached + here < def_.need && men_.size() < most; ++here) Send(stakes[men_.size()], group_[men_.size()], events);
    state_.progress = static_cast<float>(state_.reached) / static_cast<float>(def_.need);
    if (!here) Finish(state_.reached >= def_.need, events);                             // or nobody is left who could still sit down
}

// Beside an ordinary fight, as the bell is; `over`: nobody of it stands any more.
void EncounterDirector::StepBanner(const CombatWorld& world, const Fighter& player, bool over, std::vector<EncounterEvent>& events) {
    if (const Prop* banner = world.BannerOf(player.id); banner && !banner->given && LengthOf(player.position - banner->position) <= player.def.banner.radius) ++stood_;
    state_.progress = static_cast<float>(stood_) / static_cast<float>(def_.ticks);
    state_.left = def_.ticks - stood_;
    if (stood_ >= def_.ticks || over) Finish(stood_ >= def_.ticks, events);
}

void EncounterDirector::StepSeize(const CombatWorld& world, const Fighter& player, bool over, std::vector<EncounterEvent>& events) {
    const int banner = PointsOf("banner").front();
    const Vec2 at = points_[static_cast<std::size_t>(banner)].at;
    if (world.Wins(player, at, def_.radius, FieldDef().quiet)) ++stood_;
    state_.progress = static_cast<float>(stood_) / static_cast<float>(def_.ticks);
    state_.left = def_.ticks - stood_;
    if (stood_ < def_.ticks) { if (over) Finish(false, events); return; }
    EncounterEvent seized{EncounterEvent::Kind::Seized, banner};
    float nearest = 0.0f;
    for (const Fighter& f : world.Fighters()) {
        if (f.team != Team::Enemy || !InFight(f)) continue;
        if (const float far = LengthOf(f.position - at); seized.who == kNoFighter || far < nearest) { seized.who = f.id; nearest = far; }
    }
    events.push_back(std::move(seized));
    Finish(true, events);
}

void EncounterDirector::Order() { said_ = said_ || (state_.running && state_.asks); }
void EncounterDirector::Leave() { leaves_ = leaves_ || (state_.running && state_.mayLeave); }

// Puts as many behind those of the group who have not come yet as it takes for a wave, out of the men of this group and as `budget` pays for them together.
// The first may not be so dear that nobody can come with him.
void EncounterDirector::DrawWave() {
    int least = 0, budget = def_.budget;
    for (std::size_t i = sent_; i < group_.size(); ++i) budget -= CostOf(group_[i]);
    for (std::size_t i = 0; i < drawnFrom_; ++i) if (const int cost = CostOf(group_[i]); cost > 0 && (!least || cost < least)) least = cost;
    for (int i = static_cast<int>(group_.size() - sent_); i < kInAWave && (budget >= least || i == 0); ++i) {
        const int most = budget - (i + 1 < kInAWave ? least : 0);
        std::vector<std::size_t> pool;
        for (std::size_t k = 0; k < drawnFrom_; ++k) if (std::find(group_.begin(), group_.begin() + static_cast<std::ptrdiff_t>(k), group_[k]) == group_.begin() + static_cast<std::ptrdiff_t>(k) && CostOf(group_[k]) <= std::max(most, least)) pool.push_back(k);
        if (pool.empty()) return;
        const std::string drawn = group_[pool[rng_.Below(static_cast<std::uint32_t>(pool.size()))]];
        group_.push_back(drawn);
        budget -= CostOf(drawn);
    }
}

void EncounterDirector::StepRearguard(const CombatWorld& world, std::vector<EncounterEvent>& events) {
    const int boat = PointsOf("boat").front();
    if (!sent_) {
        SendWave(kInAWave, events);
        state_.asks = true;
        events.push_back({EncounterEvent::Kind::Asks, boat});
        return;
    }
    if (!begun_) {
        if (!said_ && ++clock_ < kSaysItself) return;
        begun_ = true;
        state_.asks = false;
        clock_ = 0;
        events.push_back({EncounterEvent::Kind::Ordered, boat});
        const std::vector<int> posts = PointsOf("post");
        for (std::size_t i = 0; i < def_.men.size(); ++i) { Send(posts[i], def_.men[i], events); events.back().side = Team::Player; }
        return;
    }
    if (leaves_) {
        events.push_back({EncounterEvent::Kind::Left, boat});
        Finish(false, events);
        return;
    }
    if (++since_ >= kMeansIt) state_.mayLeave = true;
    const Vec2 at = points_[static_cast<std::size_t>(boat)].at;
    const bool held = std::any_of(world.Fighters().begin(), world.Fighters().end(), [&](const Fighter& f) { return f.team == Team::Enemy && InFight(f) && LengthOf(f.position - at) <= def_.radius; });
    if (!held && ++stood_ >= def_.every) {
        stood_ = 0;
        const std::vector<int> queue = PointsOf("queue");
        events.push_back({EncounterEvent::Kind::Boarded, static_cast<std::size_t>(state_.reached) < queue.size() ? queue[static_cast<std::size_t>(state_.reached)] : -1, state_.reached + 1});
        ++state_.reached;
    }
    state_.progress = static_cast<float>(stood_) / static_cast<float>(def_.every);
    state_.left = (def_.need - state_.reached) * def_.every - stood_;
    if (state_.reached >= def_.need) { Finish(true, events); return; }
    if (++clock_ < def_.waveEvery || foes_ + kInAWave > kMostAshore) return;            // a wave that finds no room waits, and the next one is counted from it
    clock_ = 0;
    DrawWave();
    SendWave(std::min(kMostAshore, foes_ + kInAWave), events);
}

std::vector<EncounterEvent> EncounterDirector::Step(const CombatWorld& world, FighterId id, int stillToCome) {
    std::vector<EncounterEvent> events;
    const Fighter* player = world.Find(id);
    if (!state_.running || !player || !InFight(*player)) return events;
    CountFoes(world);
    const auto over = [&] { return stillToCome <= 0 && std::none_of(world.Fighters().begin(), world.Fighters().end(), [](const Fighter& f) { return f.team == Team::Enemy && !f.out && f.phase != Phase::Dead; }); };
    switch (def_.kind) {
        case EncounterKind::StandGuard: StepGuard(*player, events); break;
        case EncounterKind::Warn: StepWarn(*player, events); break;
        case EncounterKind::Bell: StepBell(world, events); break;
        case EncounterKind::Settle: StepSettle(world, *player, events); break;
        case EncounterKind::HoldBanner: StepBanner(world, *player, over(), events); break;
        case EncounterKind::Seize: StepSeize(world, *player, over(), events); break;
        case EncounterKind::Rearguard: StepRearguard(world, events); break;
        case EncounterKind::None: break;
    }
    return events;
}

}  // namespace hata
