// What the game thinks of Jason and Lucia: each one's criminal profile, from Professional to Irredeemable, and how close the two
// are. And trackers, which spawned cars come without. Included by marlin.cpp, inside its namespace, after pages.h.
//
// How these work was found by Kerosene and its contributors (MIT: src/criminal.cpp, relationship.cpp, trackers.cpp): a profile is
// the band a score from -100 to 10 is in, and Irredeemable a condition beside it. The relationship only moves within the range the
// story allows just now, so that range is opened for the moment of setting it.
#pragma once

// ---- the criminal profile ------------------------------------------------------------------------------------------------
constexpr uint32_t kLeadKey[2] = {0x257E5BAC, 0x2FE5AF54};  // jason, lucia
const char* const kLeadName[2] = {"Jason", "Lucia"};
const char* const kProfiles[] = {"Professional", "Hardened", "Violent", "Psycho", "Irredeemable"};
constexpr float kProfileScore[4] = {0, -26, -56, -85};
constexpr int kIrredeemable = 4;
int g_profile[2], g_bond = 10;            // what the rows show; the bond in steps of 5
bool g_keepProfile[2], g_keepBond;
float g_keptScore[2];
int g_keptCondition[2], g_keptBond = -1;
float scoreOf(int who) { return vh::invoke<float>(0xDBC5FD94E329B1B7ull, kLeadKey[who]); }
int conditionOf(int who) { return vh::invoke<int>(0x8E7E5529D775CC9Full, kLeadKey[who]); }
void setScoreOf(int who, float v) { vh::invoke<void>(0x4FA3A918D3A62600ull, kLeadKey[who], std::clamp(v, -100.f, 10.f)); }
void setConditionOf(int who, int c) { vh::invoke<void>(0xB99BA0E3611EFFBBull, kLeadKey[who], c); }
int profileOf(int who) {
    if (conditionOf(who) == 3) return kIrredeemable;
    const float s = scoreOf(who);
    return s > -11 ? 0 : s > -41 ? 1 : s > -71 ? 2 : 3;
}
void applyProfile(int who) {
    const int want = g_profile[who];
    if (want == kIrredeemable) setConditionOf(who, 3);
    else {
        if (conditionOf(who)) setConditionOf(who, 0);
        setScoreOf(who, kProfileScore[want]);
    }
    g_keptScore[who] = scoreOf(who), g_keptCondition[who] = conditionOf(who);
    const int now = profileOf(who);
    logf(fmt("profile: %s to %s, reads %s (%.0f, condition %d)", kLeadName[who], kProfiles[want], kProfiles[now], g_keptScore[who], g_keptCondition[who]));
    say(now == want ? fmt("%s is %s now", kLeadName[who], kProfiles[want]) : fmt("The game kept %s as %s", kLeadName[who], kProfiles[now]));
}

// ---- how close they are --------------------------------------------------------------------------------------------------
float bondNow() { return vh::invoke<float>(0x90E741FD01D39097ull); }
struct { bool on = false, quiet = false; int points = 0; ULONGLONG at = 0; } g_bondGrade;
bool setBond(int points, bool quiet) {
    double high = 0, low = 0, blocked = 0;
    const Entity none{};
    if (!gameFieldGet(none, "relationship.range_high", &high) || !gameFieldGet(none, "relationship.range_low", &low) || !gameFieldGet(none, "relationship.blocked", &blocked) ||
        low < 0 || high > 100 || low > high || blocked > 1) return false;  // before the story has made it, or another game
    gameFieldSet(none, "relationship.range_high", std::max(high, double(points))), gameFieldSet(none, "relationship.range_low", std::min(low, double(points))), gameFieldSet(none, "relationship.blocked", 0);
    vh::invoke<void>(0xE511D254B392363Dull, points, 0);
    gameFieldSet(none, "relationship.range_high", high), gameFieldSet(none, "relationship.range_low", low), gameFieldSet(none, "relationship.blocked", blocked);
    g_bondGrade = {true, quiet, points, GetTickCount64() + 250};
    return true;
}
void applyBond() {
    if (!setBond(g_bond * 5, false)) return say("Their relationship can't be changed right now");
    g_keptBond = g_bond * 5;
}
void tickBondGrade() {  // the grade that goes with the points, a moment later
    if (!g_bondGrade.on || GetTickCount64() < g_bondGrade.at) return;
    g_bondGrade.on = false;
    const int p = g_bondGrade.points;
    const Entity none{};
    double blocked = 0;
    if (gameFieldGet(none, "relationship.blocked", &blocked)) {
        gameFieldSet(none, "relationship.blocked", 0);
        vh::invoke<void>(0x3F29BC097139E9E0ull, p < 21 ? 0 : p < 61 ? 1 : p < 86 ? 2 : 3);
        gameFieldSet(none, "relationship.blocked", blocked);
    }
    const float now = bondNow();
    logf(fmt("relationship: %d set, reads %.1f", p, now));
    if (!g_bondGrade.quiet) say(std::fabs(now - float(p)) < 1 ? fmt("Their relationship is at %d now", p) : fmt("The game kept their relationship at %.0f", now));
}

// ---- trackers: a part like a rim or a spoiler, which most expensive cars come with -----------------------------------------
constexpr uint32_t kTrackerSlot = 0x8C570222;
constexpr uint32_t kTrackers[] = {0x8BC8BE8D, 0x3A402C7E, 0xBCD8A25F, 0x6CFDDD3E, 0x2147F71C, kTrackerSlot};
struct Untrack { Vehicle v; int looks = 0; ULONGLONG at = 0; bool had = false, told = false; };
std::vector<Untrack> g_untrack;
uint32_t trackerOn(const Vehicle& v) { return vh::invoke<uint32_t>(0x5F92584040AFFA8Bull, v, uint64_t(kTrackerSlot)); }
void untrack(const Vehicle& v, bool tell) {  // now, and looked at again: the game may fit it late
    if (exists(v)) g_untrack.push_back({v, 0, GetTickCount64() + (tell ? 0 : 100), false, !tell});
}
void tickTrackers() {
    static const int kAgain[] = {400, 1500, 3500};
    const ULONGLONG now = GetTickCount64();
    for (size_t i = 0; i < g_untrack.size();) {
        Untrack& u = g_untrack[i];
        if (now < u.at) { i++; continue; }
        bool done = !exists(u.v);
        if (!done) {
            if (trackerOn(u.v)) {
                u.had = true;
                for (uint32_t t : kTrackers) vh::invoke<void>(0xBAF45734DD937C4Eull, u.v, uint64_t(t));
            } else if (!u.told) u.told = true, say(u.had ? "The tracker is off" : "It has no tracker");
            done = u.looks >= int(std::size(kAgain));
            if (done) {
                const bool still = trackerOn(u.v) != 0;
                if (u.had) logf(still ? "tracker: the game keeps putting it back" : "tracker: taken off");
                if (still && !u.told) say("The game keeps putting the tracker back");
            } else u.at = now + ULONGLONG(kAgain[u.looks++]);
        }
        if (done) g_untrack.erase(g_untrack.begin() + long(i)); else i++;
    }
}

int g_standing = -1;
int standingPage() {
    const auto now = [](int who) { return slowly([who] { return fmt("%s (%.0f)", kProfiles[profileOf(who)], scoreOf(who)); }); };
    std::vector<std::string> bonds;
    for (int i = 0; i <= 20; i++) bonds.push_back(std::to_string(i * 5));
    std::vector<Row> rows;
    for (int who = 0; who < 2; who++) {
        const std::string name = kLeadName[who];
        rows.push_back(head(name));
        rows.push_back(valued(text("Now", "The score behind it goes from 10 down to -100."), now(who)));
        rows.push_back(choice(name + "'s profile", "Enter applies it. It goes into your save.", &g_profile[who], {std::begin(kProfiles), std::end(kProfiles)}, nullptr, false));
        rows.back().act = [who] { applyProfile(who); };
        rows.push_back(toggle("Keep " + name + "'s", "What you do no longer changes it.", &g_keepProfile[who], [who](bool on) { if (on) g_keptScore[who] = scoreOf(who), g_keptCondition[who] = conditionOf(who); }, false));
    }
    rows.push_back(head("The two of them"));
    rows.push_back(valued(text("Now", "From 0 to 100: higher is closer."), slowly([] { return fmt("%.0f", bondNow()); })));
    rows.push_back(choice("Relationship", "Enter applies it. It goes into your save, and the story may look at it.", &g_bond, bonds, nullptr, false));
    rows.back().act = applyBond;
    rows.push_back(toggle("Keep the relationship", "What happens no longer changes it.", &g_keepBond, [](bool on) { g_keptBond = on ? int(std::lround(bondNow())) : -1; }, false));
    return g_standing = addPage("Reputation", std::move(rows));
}
void tickStanding() {  // in heldMain
    tickTrackers(), tickBondGrade();
    static ULONGLONG next = 0;
    const ULONGLONG t = GetTickCount64();
    if (t < next) return;
    next = t + 1000;
    for (int who = 0; who < 2; who++) {
        if (!g_keepProfile[who]) continue;
        if (conditionOf(who) != g_keptCondition[who]) setConditionOf(who, g_keptCondition[who]);
        if (std::fabs(scoreOf(who) - g_keptScore[who]) >= .5f) setScoreOf(who, g_keptScore[who]);
    }
    if (g_keepBond && g_keptBond >= 0 && !g_bondGrade.on && std::fabs(bondNow() - float(g_keptBond)) >= 1) setBond(g_keptBond, true);
    if (!showing(g_standing)) {  // the rows start at what it is
        for (int who = 0; who < 2; who++) g_profile[who] = profileOf(who);
        g_bond = std::clamp(int(std::lround(bondNow() / 5)), 0, 20);
    }
}
