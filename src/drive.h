// Marlin 1.2: the gearbox, the speed limit and your own vehicles. Included by marlin.cpp, inside its namespace, after features.h.
//
// The gearbox's place in the game and what its fields mean are from Kerosene (MIT, src/drivetrain_car.cpp). Game build
// 1.0.2.1 only: every address is checked against the game's own bytes first, and nothing is written when one differs.
#pragma once

constexpr uint32_t kBuild = 1794606036;
#ifdef MARLIN_SIM
extern "C" __declspec(dllimport) uint64_t sim_part(int which);
#endif
bool codeIs(uint32_t rva, const void* bytes, size_t n) {
    uint8_t now[16];
    const auto base = reinterpret_cast<const uint8_t*>(getGameBase());
    return base && n <= sizeof now && memRead(base + rva, now, n) && !memcmp(now, bytes, n);
}

// ---- the gearbox -------------------------------------------------------------------------------------------------------
struct Box {
    Vehicle v;
    uint32_t ecs = 0;
    uint8_t* t = nullptr;       // the gearbox
    uint8_t* engine = nullptr;
    int count = 0, first = 0, reverse = -1, lo = 0, hi = 0;
    int clutch = 0;             // the kind of clutch it has
    bool ours = false;          // its limits are Marlin's
    int top() const { return count - first; }
} g_box;
int g_gear = 1;                 // the gear asked for, 1 the first forward one, 0 neutral
bool g_restN = false;           // neutral because the car stands: the gas puts it in first
bool g_askN = false;            // the key for neutral
int g_beforeN = 1;
float g_perSpeed = 0;           // the engine's speed for each m/s, before the gear's ratio; learned while driving
int g_shiftAsk = 0;             // presses not dealt with yet
ULONGLONG g_clutchUntil = 0, g_refusedAt = 0;
std::string g_gearText;         // what the speedometer shows: "3", "R", "N", empty without a gearbox
float g_revs = 0;               // 0 to 1, of the red line
const char* g_boxWhy = "";
constexpr int kNoClutch = 3;    // a kind the game has: nothing passes through, and the engine turns by itself
const int kShiftMs[] = {0, 90, 220};
template <class T> T& at(uint8_t* p, size_t o) { return *reinterpret_cast<T*>(p + o); }

bool boxCode() {
#ifdef MARLIN_SIM
    return true;
#else
    static int ok = 0;
    if (ok) return ok > 0;
    static const uint8_t get[16] = {0x89, 0xc8, 0x25, 0, 0, 0x3e, 0, 0x3d, 0, 0, 4, 0, 0x75, 0x3a, 0x81, 0xe1}, stock[5] = {0xe8, 0x6b, 0x0d, 0, 0};
    ok = getGameVersion() == kBuild && codeIs(0x5056860, get, 16) && codeIs(0x50572a0, get, 16) && codeIs(0x575280, get, 13) && codeIs(0x5198b80, stock, 5) ? 1 : -1;
    logf(ok > 0 ? "gearbox: ready" : "gearbox: off, the game's code is not the one it knows (or another gearbox mod is loaded)");
    return ok > 0;
#endif
}
uint8_t* component(uint32_t rva, uint32_t ecs) {
#ifdef MARLIN_SIM
    return reinterpret_cast<uint8_t*>(sim_part(rva == 0x5056860 ? 0 : rva == 0x50572a0 ? 1 : 2));
#else
    return reinterpret_cast<uint8_t* (*)(uint32_t)>(reinterpret_cast<uint8_t*>(getGameBase()) + rva)(ecs);
#endif
}
uint32_t ecsOf(Vehicle v) {
#ifdef MARLIN_SIM
    return v.valid() ? 5 : 0;
#else
    alignas(16) Entity ref = v;
    const auto obj = reinterpret_cast<uint8_t* (*)(const Entity*)>(reinterpret_cast<uint8_t*>(getGameBase()) + 0xD35050)(&ref);
    uint32_t id = 0;
    return obj && memRead(obj + 0x9C, &id, 4) ? id : 0;
#endif
}
bool sane(const uint8_t* p) { const auto a = reinterpret_cast<uintptr_t>(p); return a >= 0x10000 && a < 0x800000000000ull && !(a & 7); }
bool sameBox() {
    if (!g_box.t || !exists(g_box.v)) return false;
    uint8_t* c = component(0x5056860, g_box.ecs);
    return c && c + 0x10 == g_box.t && at<int>(g_box.t, 0xd4) == g_box.count && at<int>(g_box.t, 0xe8) == g_box.first;
}
void giveBoxBack() {
    if (!g_box.ours) return;
    g_box.ours = false;
    if (!sameBox()) return;
    at<int>(g_box.t, 0xdc) = g_box.lo, at<int>(g_box.t, 0xd8) = g_box.hi, at<int>(g_box.t, 0x50) = g_box.clutch;
    at<float>(g_box.t, 0x58) = at<float>(g_box.t, 0x60) = 1.f, at<uint8_t>(g_box.t, 0x6c) = 0;
}
bool mountBox(Vehicle v) {
    giveBoxBack();
    g_box = Box{}, g_boxWhy = "Not on this version of the game";
    if (!boxCode()) return false;
    g_boxWhy = "This vehicle has no gears to change";
    Box b;
    b.v = v, b.ecs = ecsOf(v);
    if (!b.ecs || component(0x575280, b.ecs)) return false;
    uint8_t *trans = component(0x5056860, b.ecs), *drive = component(0x50572a0, b.ecs), probe[0x100];
    if (!sane(trans) || !sane(drive) || !memRead(trans + 0x10, probe, sizeof probe) || !memRead(drive + 0xf0, &b.engine, 8) || !sane(b.engine) || !memRead(b.engine, probe, 0x80)) return false;
    b.t = trans + 0x10;
    b.count = at<int>(b.t, 0xd4), b.first = at<int>(b.t, 0xe8), b.reverse = at<int>(b.t, 0xe4), b.lo = at<int>(b.t, 0xdc), b.hi = at<int>(b.t, 0xd8), b.clutch = at<int>(b.t, 0x50);
    uint8_t* ratios = at<uint8_t*>(b.t, 0x28);
    if (b.count < 1 || b.count > 16 || b.first < 0 || b.first >= b.count || b.reverse < -1 || b.reverse >= b.first || !sane(ratios) || b.clutch < 0 || b.clutch > 4 || !memRead(ratios, probe, size_t(b.count) * 4)) return false;
    if (at<uint8_t>(b.t, 0xf5) || b.top() < 2) return g_boxWhy = "This one has a single gear", false;
    g_box = b, g_boxWhy = "";
    g_gear = g_beforeN = std::clamp(at<int>(b.t, 0xc4) - b.first + 1, 1, b.top()), g_restN = false, g_perSpeed = 0;
    return true;
}
float ratioOf(int gear) { return at<float>(at<uint8_t*>(g_box.t, 0x28), size_t(g_box.first + gear - 1) * 4); }
// Out of neutral on the move: the lowest gear the engine can take.
int gearFor(float speed, float red) {
    if (speed < 4) return 1;
    if (g_perSpeed <= 0) return std::clamp(g_beforeN, 1, g_box.top());
    for (int g = 1; g < g_box.top(); g++) if (g_perSpeed * speed * ratioOf(g) < red * .85f) return g;
    return g_box.top();
}
void neutral() {
    if (S.manual) g_askN = true;
    else if (g_open) say("Set Shifting to Manual first");
}
void shift(int by) {
    if (S.manual) g_shiftAsk += by;
    else if (g_open) say("Set Shifting to Manual first");
}
// Every frame, in heldMain.
void tickBox(Vehicle v) {
    static ULONGLONG next = 0;
    static Vehicle tried;
    const ULONGLONG now = GetTickCount64();
    if (!v.valid() || !S.manual) {
        giveBoxBack(), g_box = Box{}, tried = Vehicle{}, g_gearText.clear(), g_shiftAsk = 0, g_askN = false;
        return;
    }
    if (v != g_box.v || !sameBox()) {
        g_gearText.clear();
        if (v == tried && now < next) return;
        tried = v, next = now + 1500;
        if (!mountBox(v)) {
            if (g_shiftAsk || g_askN) g_shiftAsk = 0, g_askN = false, say(g_boxWhy);
            return;
        }
    }
    uint8_t* t = g_box.t;
    const int cur = at<int>(t, 0xc4);
    const float rpm = at<float>(g_box.engine, 0x34), red = at<float>(g_box.engine, 0x70);
    g_revs = red > 10 && rpm >= 0 ? std::clamp(rpm / red, 0.f, 1.1f) : 0;
    const bool back = cur == g_box.reverse && g_box.reverse >= 0;
    const float speed = ENTITY::GET_ENTITY_SPEED(v);
    if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != me()) return giveBoxBack(), g_gearText.clear(), g_askN = false, void(g_shiftAsk = 0);
    VhPad pad{};
    getPadState(&pad);
    const bool gas = keyDown('W') || pad.rightTrigger > 40, brake = keyDown('S') || pad.leftTrigger > 40;
    // Backing up is the game's: it picks reverse by itself once the vehicle stands. It rests in reverse too, without
    // anyone asking for it: that is not backing up.
    if ((back && speed > 1.f) || (speed < 1.5f && brake && !gas)) {
        giveBoxBack(), g_shiftAsk = 0, g_askN = false;
        if (g_gear) g_gear = 1;
        g_gearText = back ? "R" : g_gear ? "1" : "N";
        return;
    }
    if (!g_shiftAsk && !g_askN) {
        if (g_gear && speed < 1.f && !gas && S.stopGear == 0) g_gear = 0, g_restN = true;
        else if (g_gear > 1 && speed < 2.5f && S.stopGear == 1) g_gear = 1;
        if (!g_gear && g_restN && gas) g_gear = speed < 4 ? 1 : gearFor(speed, red), g_restN = false;
    }
    const int was = g_gear;
    if (g_askN) {
        g_askN = false;
        if (g_gear) g_beforeN = g_gear, g_gear = 0, g_restN = false;
        else if (g_restN) g_restN = false;  // it is meant now: the gas only revs the engine
        else g_gear = gearFor(speed, red);
    }
    for (; g_shiftAsk > 0; g_shiftAsk--) g_gear = g_gear ? std::min(g_gear + 1, g_box.top()) : gearFor(speed, red);
    for (; g_shiftAsk < 0; g_shiftAsk++) {
        if (g_gear <= 1) { if (g_gear) g_beforeN = 1; g_gear = 0, g_restN = false; continue; }
        const float up = rpm * ratioOf(g_gear - 1) / std::max(0.01f, ratioOf(std::max(1, was)));
        if (up > red * 1.08f) { g_refusedAt = now; continue; }  // it would tear the engine
        g_gear--;
    }
    g_gearText = g_gear ? std::to_string(g_gear) : "N";
    if (g_gear != was && kShiftMs[S.shiftTime]) g_clutchUntil = now + ULONGLONG(kShiftMs[S.shiftTime]);
    const int held = std::max(1, g_gear), want = g_box.first + held - 1;  // neutral is not a gear, but no clutch
    const float effective = ratioOf(held) * at<float>(t, 0x78);
    if (!std::isfinite(effective) || effective < 0.0001f || effective > 1000.f) return giveBoxBack();
    g_box.ours = true;
    at<int>(t, 0xdc) = at<int>(t, 0xd8) = want;
    const bool open = !g_gear || now < g_clutchUntil;
    static bool wasOpen = false;
    static ULONGLONG closed = 0;
    if (open || cur != want) closed = now;
    else if (now - closed > 600 && speed > 6 && ratioOf(held) > .01f) g_perSpeed = rpm / speed / ratioOf(held);
    if (cur != want || at<int>(t, 0xcc) != want) at<int>(t, 0xc4) = at<int>(t, 0xcc) = want, at<float>(t, 0x70) = 0.f, at<float>(t, 0x84) = effective, wasOpen = true;
    if (open || wasOpen) at<float>(t, 0x58) = at<float>(t, 0x60) = open ? 0.f : 1.f, at<uint8_t>(t, 0x6c) = open;
    // The game closes a clutch that is only opened by itself, within the frame: in neutral there is none.
    const int clutch = g_gear ? g_box.clutch : kNoClutch;
    if (at<int>(t, 0x50) != clutch) {
        at<int>(t, 0x50) = clutch;
        if (g_gear) at<uint8_t>(t, 0x6c) = 1;  // it takes hold slipping, and the game locks it
    }
    wasOpen = open;
}

// ---- the speed limit ---------------------------------------------------------------------------------------------------
// The game posts none that a mod can ask for. This one is worked out from the road under you: motorway or not, how many
// lanes, in town or outside (how many known places are close by). In mph, as Leonida would sign it.
int g_limit = 0;  // 0: no sign
struct Limit { int mph, kmh; };
const Limit kLimits[] = {{0, 0}, {30, 50}, {40, 60}, {45, 80}, {55, 90}, {65, 110}, {70, 120}};
bool g_onRoads = false;  // the vehicle is one that drives on them
int limitHere(Vector3 p) {
    alignas(16) float node[8] = {}, heading[4] = {};
    if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(p, reinterpret_cast<Any>(node), reinterpret_cast<Any>(heading), 1, 3.f, FALSE)) return 0;
    if (std::hypot(node[0] - p.x, node[1] - p.y) > 30.f || std::fabs(node[2] - p.z) > 12.f) return 0;
    alignas(16) int density[4] = {}, flags[4] = {}, ls[4] = {}, ln[4] = {};
    if (!PATHFIND::GET_VEHICLE_NODE_PROPERTIES(p, reinterpret_cast<Any>(density), reinterpret_cast<Any>(flags))) flags[0] = 0;
    alignas(16) float a[8] = {}, b[8] = {}, median[4] = {};
    int lanes = 0;
    if (vh::invoke<BOOL>(0x5A8F016DECD0AD44ull, p, 1.f, 1, a, b, ls, ln, median, FALSE)) {
        const int s = std::clamp(ls[0], 0, 12), n = std::clamp(ln[0], 0, 12);
        lanes = s && n ? s + n : 2 * (s + n);  // one way: half of a divided road
    }
    int close = 0;
    for (const PlaceRow& r : kPlace) close += std::fabs(r.x - p.x) < 450 && std::fabs(r.y - p.y) < 450;
    const bool town = close >= 3;
    const int kind = flags[0] & 1 ? 0 : flags[0] & 64 ? (town ? 5 : 6) : lanes >= 5 ? (town ? 3 : 4) : lanes >= 3 ? (town ? 2 : 4) : town ? 1 : 4;
    static std::vector<int> seen;  // for setting this up better: what the game says about each sort of road, once
    const int key = flags[0] * 1000 + lanes * 10 + town;
    if (seen.size() < 60 && std::find(seen.begin(), seen.end(), key) == seen.end()) seen.push_back(key), logf(fmt("road at %.0f %.0f: flags %d, %d and %d lanes, traffic %d, %d places near: %d mph", p.x, p.y, flags[0], ls[0], ln[0], density[0], close, kLimits[kind].mph));
    return kind;
}
void tickLimit(Vehicle v) {
    static ULONGLONG next = 0;
    static Vehicle had;
    static int last = 0;
    const ULONGLONG now = GetTickCount64();
    if (!v.valid() || !S.speedo || !S.limit) return void(g_limit = last = 0);
    if (v != had) {
        had = v, g_onRoads = true, g_limit = 0;
        const uint64_t key = modelKey(v);
        for (const VehRow& r : kVeh) if (r.key == key && (!strcmp(r.cat, "Planes") || !strcmp(r.cat, "Helicopters") || !strcmp(r.cat, "Boats"))) g_onRoads = false;
    }
    if (now < next) return;
    next = now + 500;
    const int k = g_onRoads ? limitHere(at(v)) : 0;
    if (k == last) g_limit = k;  // twice the same, so a crossing doesn't flicker
    last = k;
}

// ---- your own vehicles ---------------------------------------------------------------------------------------------------
// The game marks a vehicle that belongs to Jason or Lucia with a number. Marlin remembers those you drive, with their
// parts. ScooterBros delivers one, or it is there at once: itself when it is out in the world, a copy of it otherwise.
constexpr int kOwnedMark = 0x45EEBD7D;
struct Owned { std::string name; uint64_t key; uint32_t serial; std::vector<uint32_t> parts; uint32_t owner = 0; bool wrecked = false, recover = false; };
std::vector<Owned> g_owned;
uint32_t g_lastOwned = 0;
uint32_t serialOf(Vehicle v) {
    if (!DECORATOR::DECOR_EXIST_ON(v, kOwnedMark)) return 0;
    const int s = DECORATOR::DECOR_GET_INT(v, kOwnedMark);
    return s == -1 ? 0 : uint32_t(s);
}
std::string vehName(uint64_t key) {
    for (const VehRow& r : kVeh) if (r.key == key) return r.name;
    return "Vehicle";
}
std::vector<uint32_t> partsOf(Vehicle v) {
    std::vector<uint32_t> p(1024);
    p.resize(size_t(std::clamp(getVehicleParts(v, p.data(), 1024), 0, 1024)));
    return p;
}
void remember(Vehicle v, uint32_t serial) {
    auto o = std::find_if(g_owned.begin(), g_owned.end(), [&](const Owned& x) { return x.serial == serial; });
    const uint64_t key = modelKey(v);
    std::vector<uint32_t> parts = partsOf(v);
    if (parts.empty() && o != g_owned.end()) return;
    if (o == g_owned.end()) {
        std::string name = vehName(key), base = name;
        for (int i = 2; std::any_of(g_owned.begin(), g_owned.end(), [&](const Owned& x) { return x.name == name; }); i++) name = base + " " + std::to_string(i);
        g_owned.push_back({name, key, serial, parts}), touch();
        logf("your own " + name + " is known now");
    } else if (o->parts != parts || o->key != key) o->parts = parts, o->key = key, touch();
    if (g_lastOwned != serial) g_lastOwned = serial, touch();
}
void tickOwned(Vehicle v) {
    static ULONGLONG next = 0;
    static Vehicle had;
    const ULONGLONG now = GetTickCount64();
    if (!v.valid()) return void(had = Vehicle{});
    if (v == had && now < next) return;
    had = v, next = now + 15000;
    if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) != me()) return;
    if (const uint32_t s = serialOf(v)) remember(v, s);
}
// ---- the garage as ScooterBros knows it ----------------------------------------------------------------------------------
// The story's vehicle manager (script program 0E8E47D1) keeps every vehicle that is Jason's or Lucia's in a dictionary, and
// the phone app fills its list from it. This only reads that memory, never calls or writes: the manager is found in the
// script heap by its type, as Kerosene finds others (MIT, src/here_script.cpp), and every record has to carry the number it
// is filed under. Field offsets: the game's own scripts, build 1.0.2.1.
int leadNow();
struct GameCar { uint32_t serial, owner; uint64_t model; bool wrecked, recover = false, current = false; };
uint32_t g_storyCars = 0;  // which of the story's own three it has handed over
std::string g_carsWhy;  // why the list can't be read
template <class T> T peek(uint64_t at) {
    T v{};
    if (at < 0x10000 || at > 0x7FFFFFFFFFFFull || !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(at), &v, sizeof v, nullptr)) return T{};
    return v;
}
constexpr uint64_t kTypeOf = 0x00FFFFFFFFFFFFFFull;
uint64_t typeRow(uint64_t program, uint32_t index, uint64_t hash) {
    const uint64_t t = peek<uint64_t>(program + 0x30) + 0x88ull * index;
    return peek<uint32_t>(program + 0x28) > index && peek<uint64_t>(t + 0x10) == hash && peek<uint32_t>(t + 0x1C) == index ? t : 0;
}
uint64_t vehicleProgram() {
#ifdef MARLIN_SIM
    return sim_part(3);
#else
    uint64_t slots = 0;
    __asm__("movq %%gs:0x58, %0" : "=r"(slots));
    for (uint32_t i = 0; slots && i < 128; i++) {
        const uint64_t block = peek<uint64_t>(slots + 8ull * i), thread = block ? peek<uint64_t>(block + 0x1478) : 0;
        const uint64_t root = thread ? peek<uint64_t>(thread + 0x20) : 0, table = root ? peek<uint64_t>(root + 0x148) : 0;
        const uint32_t n = table ? peek<uint32_t>(root + 0x144) : 0;
        for (uint32_t k = 0; k < n && n <= 512; k++) {
            if (peek<uint32_t>(table + 24ull * k + 8) != 0x0E8E47D1u) continue;
            const uint64_t p = peek<uint64_t>(table + 24ull * k);
            if (peek<uint32_t>(p + 0x10) == 0x0E8E47D1u) return p;
        }
    }
    return 0;
#endif
}
// The cars filed in the manager at M; false when it is not laid out as it should be.
// Only records of type 113 count: the ones made from what the two own. The other kinds are the story's and the houses'.
bool carsOf(uint64_t m, uint64_t dictType, uint64_t ownType, std::vector<GameCar>* out) {
    const uint64_t dict = peek<uint64_t>(m + 0x18);
    if (!dict || (peek<uint64_t>(dict) & kTypeOf) != dictType) return false;
    const uint64_t entries = peek<uint64_t>(dict + 0x10);
    const uint32_t n = peek<uint32_t>(dict + 0x18), flags = peek<uint32_t>(m + 0x138);
    g_storyCars = flags;
    if (!n) return true;
    if (n > 1024 || peek<uint32_t>(entries + 8) < n || peek<uint32_t>(entries + 0x10) != 24) return false;
    int wrong = 0;
    for (uint32_t i = 0; i < n; i++) {
        struct Entry { int32_t hash, next; uint32_t key, pad; uint64_t car; };
        const Entry e = peek<Entry>(entries + 0x28 + 24ull * i);
        if (e.hash < 0 || !e.car) continue;
        const uint32_t serial = peek<uint32_t>(e.car + 0x134);
        const uint64_t model = peek<uint64_t>(e.car + 0x140);
        if (serial != e.key) { wrong++; continue; }
        if ((peek<uint64_t>(e.car) & kTypeOf) != ownType) continue;
        // Three belong to the story until it hands them over.
        const uint32_t need = int32_t(serial) == -71101699 ? 8 : int32_t(serial) == -37339770 ? 32 : int32_t(serial) == 1487539390 ? 2 : 0;
        if (!serial || serial == 0xFFFFFFFFu || !model || (flags & need) != need) continue;
        out->push_back({serial, peek<uint32_t>(e.car + 0x128), model, peek<uint8_t>(e.car + 0x98) || peek<uint8_t>(e.car + 0x99)});
    }
    return !wrong;
}
uint64_t g_manager = 0;  // where it was last time
bool gameCars(std::vector<GameCar>* out) {
    uint64_t& manager = g_manager;
    out->clear();
#ifndef MARLIN_SIM
    if (getGameVersion() != kBuild) return g_carsWhy = "Your vehicles can't be listed on this version of the game", false;
#endif
    g_carsWhy = "Your vehicles can't be read yet. Try again when the story is running.";
    const uint64_t program = vehicleProgram();
    const uint64_t type = program ? typeRow(program, 1233, 0x2C8CD7BD1508EAF5ull) : 0, dict = program ? typeRow(program, 6801, 0xFA5E470734D839F8ull) : 0,
                   own = program ? typeRow(program, 113, 0x046656F7E9E93489ull) : 0;
    if (!type || !dict || !own) return logf(fmt("vehicles: %s", program ? "the manager's type is not the one it knows" : "the story's script is not running")), false;
    if (manager && (peek<uint64_t>(manager) & kTypeOf) == type && carsOf(manager, dict, own, out) && !out->empty()) return g_carsWhy.clear(), true;
    out->clear();
#ifdef MARLIN_SIM
    const uint64_t roots[2] = {sim_part(4), 0};
#else
    const uint64_t base = reinterpret_cast<uint64_t>(getGameBase()), roots[2] = {peek<uint64_t>(base + 0xABCE1E8), peek<uint64_t>(base + 0xABCE178)};
#endif
    static std::vector<uint64_t> block(32768);
    const ULONGLONG began = GetTickCount64();
    std::vector<GameCar> cars;
    uint64_t seen = 0, budget = 96ull << 20;
    int managers = 0;
    manager = 0;
    for (uint64_t root : roots) {
        MEMORY_BASIC_INFORMATION r{};
        if (!root || !VirtualQuery(reinterpret_cast<const void*>(root), &r, sizeof r) || !r.AllocationBase || reinterpret_cast<uint64_t>(r.AllocationBase) == seen) continue;
        const uint64_t heap = seen = reinterpret_cast<uint64_t>(r.AllocationBase);
        for (uint64_t cur = heap; budget && VirtualQuery(reinterpret_cast<const void*>(cur), &r, sizeof r) && reinterpret_cast<uint64_t>(r.AllocationBase) == heap;) {
            const uint64_t end = reinterpret_cast<uint64_t>(r.BaseAddress) + r.RegionSize;
            if (end <= cur) break;
            while (r.State == MEM_COMMIT && r.Protect == PAGE_READWRITE && cur < end && budget) {
                const uint64_t n = std::min({end - cur, budget, uint64_t(block.size() * 8)});
                SIZE_T got = 0;
                if (ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(cur), block.data(), n, &got))
                    for (size_t i = 0; i < got / 8; i++) {
                        if ((block[i] & kTypeOf) != type) continue;
                        cars.clear();
                        if (!carsOf(cur + i * 8, dict, own, &cars)) continue;
                        managers++;
                        if (cars.size() > out->size()) *out = cars, manager = cur + i * 8;  // a left-over copy knows fewer
                    }
                cur += n, budget -= n;
            }
            cur = end;
        }
    }
    logf(fmt("vehicles: %d managers, %d vehicles, read in %d ms", managers, int(out->size()), int(GetTickCount64() - began)));
    if (!managers) return false;
    return g_carsWhy.clear(), true;
}
// The manager only knows the cars that are out in the world. All of them are items in an inventory, and the app lists those,
// from two places: the vehicles somebody has with them (branch 7: root > lot > vehicle), and the ones parked at a property
// (branch 8: root > property > garage > places > vehicle). The same walk with the same natives, which only read. A vehicle's
// number, owner and state are in the script object that hangs on its item (type 97D4E296CBEDE33A), and that tells it apart.
struct Inventory {
    struct Id { uint64_t a = 0, b = 0; };
    int inv;
    std::vector<GameCar>* out;
    int items = 0, blank = 0, hidden = 0, parked = 0;

    static uint32_t u32(const uint8_t* rec, int o) { uint32_t v; memcpy(&v, rec + o, 4); return v; }
    static Id idOf(const uint8_t* rec) { Id g; memcpy(&g, rec, 16); return g; }
    bool item(Id g, uint8_t* rec) const {
        alignas(16) uint64_t k[4] = {g.a, g.b, 0, 0};
        memset(rec, 0, 128);
        return vh::invoke<BOOL>(0x3B546F7668FF1710ull, inv, k, rec, FALSE) != FALSE;
    }
    bool child(Id g, uint32_t i, uint8_t* rec) const {
        alignas(16) uint64_t k[4] = {g.a, g.b, 0, 0};
        memset(rec, 0, 128);
        return vh::invoke<BOOL>(0xD4C7C4BB3265B7A0ull, inv, k, int(i), rec) != FALSE;
    }
    bool branch(int which, uint8_t* rec) const {
        alignas(16) uint8_t root[128] = {};
        if (!vh::invoke<BOOL>(0x1CBF7518D855D957ull, inv, which, root)) return false;
        const Id g = idOf(root);
        return (g.a | g.b) && item(g, rec);
    }
    // Whether the item is a vehicle; files it when it is one to show.
    bool take(const uint8_t* rec, bool property) {
        alignas(16) uint64_t id[4] = {};
        memcpy(id, rec, 16);
        const uint64_t data = vh::invoke<uint64_t>(0x4FC0409EFDA5E4E0ull, inv, id), type = peek<uint64_t>(data) & kTypeOf;
        if (!type || peek<uint64_t>(type + 0x10) != 0x97D4E296CBEDE33Aull) return false;
        items++;
        GameCar c{peek<uint32_t>(data + 0x14), peek<uint32_t>(data + 0x10), 0, false};
        const uint32_t state = peek<uint32_t>(data + 0x24);
        // Three belong to the story until it hands them over.
        const uint32_t need = int32_t(c.serial) == -71101699 ? 8 : int32_t(c.serial) == -37339770 ? 32 : int32_t(c.serial) == 1487539390 ? 2 : 0;
        if ((g_storyCars & need) != need || (property && (state & 0x10000 || !peek<uint8_t>(data + 0x34)))) {
            logf(fmt("vehicles: left out %08X of %08X, state %X, shown %d", c.serial, c.owner, state, int(peek<uint8_t>(data + 0x34))));
            return hidden++, true;
        }
        alignas(16) uint8_t info[64] = {};
        if (!c.serial || c.serial == 0xFFFFFFFFu || !vh::invoke<BOOL>(0x4023EC4D016F5443ull, u32(rec, 0x10), info, 0)) return blank++, true;
        c.model = vh::invoke<uint64_t>(0x745232A5EAF4CDBFull, u32(info, 4) == 1583833504u ? 1046304727u : u32(info, 0x18));
        if (!c.model) return blank++, true;
        c.current = !property && state & 0x800, c.recover = state & 0x400, c.wrecked = state & 0x4000;
        if (std::any_of(out->begin(), out->end(), [&](const GameCar& x) { return x.serial == c.serial; })) return true;
        parked += property;
        return out->push_back(c), true;
    }
    int looked = 0;
    std::string tree;  // the top of a branch that had nothing, for the log
    void walk(const uint8_t* rec, int depth) {
        const Id g = idOf(rec);
        for (uint32_t i = 0, n = std::min(u32(rec, 0x38), 512u); i < n && looked < 4000; i++) {
            alignas(16) uint8_t kid[128];
            if (!child(g, i, kid)) continue;
            looked++;
            if (tree.size() < 700) tree += fmt(" %d:%X/%X(%u)", depth, u32(kid, 0x10), u32(kid, 0x24), u32(kid, 0x38));
            if (!take(kid, true) && depth < 6 && u32(kid, 0x38)) walk(kid, depth + 1);
        }
    }
    bool read(std::string* told) {
        alignas(16) uint8_t top[128], lot[128], car[128];
        *told += fmt(" %X:", unsigned(inv));
        if (branch(7, top)) {
            for (uint32_t i = 0, n = std::min(u32(top, 0x38), 64u); i < n; i++) {
                if (!child(idOf(top), i, lot)) continue;
                const uint32_t kind = u32(lot, 0x10);
                if (kind == uint32_t(-683574843) || kind == 633866671u) continue;  // those two hold no vehicles
                for (uint32_t k = 0, m = std::min(u32(lot, 0x38), 512u); k < m; k++)
                    if (child(idOf(lot), k, car)) take(car, false);
            }
        } else *told += " no vehicles branch,";
        *told += fmt(" %d with you,", items);
        if (branch(8, top)) {
            walk(top, 0);
            // more properties hang on the inventory's own root, in one slot
            alignas(16) uint64_t root[4] = {};
            vh::invoke<void>(0xD3DDBD29249CD056ull, inv, root);
            if ((root[0] | root[1]) && item({root[0], root[1]}, top))
                for (uint32_t i = 0, n = std::min(u32(top, 0x38), 512u); i < n; i++)
                    if (child(idOf(top), i, lot) && u32(lot, 0x24) == 2013437967u) walk(lot, 1);
        } else *told += " no property branch,";
        *told += fmt(" %d at properties (%d looked at, %d hidden, %d not understood).", parked, looked, hidden, blank);
        if (!parked) logf("vehicles: properties:" + tree);
        return items > blank;
    }
};
// Everything the app lists. The manager holds the inventory it reads (+0xA0, its number first); others only when that fails.
bool appCars(std::vector<GameCar>* out) {
    std::vector<GameCar> outside;
    const bool manager = gameCars(&outside);
    out->clear();
    if (getGameVersion() != kBuild) return false;
    const int asked[] = {manager && g_manager ? peek<int32_t>(peek<uint64_t>(g_manager + 0xA8) + 8) : -1,
                         int(leadNow() == 1 ? 0xC0000003u : 0xC0000002u), int(INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(me()))};
    std::string told;
    bool garage = false;
    for (int inv : asked) {
        if (inv == -1 || inv == 0 || garage) continue;
        Inventory in{inv, out};
        garage = in.read(&told);
    }
    for (const GameCar& c : outside) {
        const auto o = std::find_if(out->begin(), out->end(), [&](const GameCar& x) { return x.serial == c.serial; });
        if (o != out->end()) o->wrecked = c.wrecked;
        else out->push_back(c);
    }
    // in the app's order: the ones you use now, impounded ones, the garage
    const auto rank = [](const GameCar& c) { return c.recover ? 1 : c.current ? 0 : 2; };
    std::stable_sort(out->begin(), out->end(), [&](const GameCar& a, const GameCar& b) { return rank(a) < rank(b); });
    const std::string line = fmt("vehicles: %d listed.%s", int(out->size()), told.c_str());
    static std::string last;
    if (line != last) {
        logf(last = line);
        for (const GameCar& c : *out) logf(fmt("vehicles: %08X of %08X, model %016llX%s%s%s", c.serial, c.owner, (unsigned long long)c.model, c.current ? ", current" : "", c.recover ? ", impounded" : "", c.wrecked ? ", wrecked" : ""));
    }
    if (garage) g_carsWhy.clear();
    return garage || manager;
}
// Brings g_owned in line with the game's list. False when that can't be read; what was driven stays known then.
bool syncOwned() {
    std::vector<GameCar> cars;
    if (leadNow() < 0 || !appCars(&cars)) return false;
    std::vector<Owned> now;
    for (const GameCar& c : cars) {
        bool car = true;  // the app leaves out boats and what flies, too
        for (uint64_t kind : {0x0ull, 0xB9874E62FB539C94ull, 0x535078529427C5E3ull, 0x6241EB3F464A92E9ull})
            if (kind ? vh::invoke<BOOL>(kind, c.model) : VEHICLE::IS_THIS_MODEL_A_BOAT(c.model)) car = false;
        if (!car || std::any_of(now.begin(), now.end(), [&](const Owned& o) { return o.serial == c.serial; })) continue;
        const auto k = std::find_if(g_owned.begin(), g_owned.end(), [&](const Owned& o) { return o.serial == c.serial; });
        Owned o = k != g_owned.end() ? *k : Owned{"", c.model, c.serial, {}};
        o.key = c.model, o.owner = c.owner, o.wrecked = c.wrecked, o.recover = c.recover;
        now.push_back(std::move(o));
    }
    for (Owned& o : now) {
        if (!o.name.empty()) continue;
        const std::string base = vehName(o.key);
        o.name = base;
        for (int i = 2; std::count_if(now.begin(), now.end(), [&](const Owned& x) { return x.name == o.name; }) > 1; i++) o.name = base + " " + std::to_string(i);
    }
    const bool same = now.size() == g_owned.size() && std::equal(now.begin(), now.end(), g_owned.begin(), [](const Owned& a, const Owned& b) { return a.serial == b.serial && a.name == b.name; });
    g_owned = std::move(now);
    if (!same) touch();
    return true;
}
// A place on the road close to you, and which way it runs.
bool roadSpot(Vector3* p, float* heading) {
    const Ped m = me();
    const Vector3 here = at(m);
    for (float ahead : {9.f, 18.f, -14.f, 30.f}) {
        alignas(16) float node[8] = {}, h[4] = {};
        const Vector3 q = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(m, vec(0, ahead, 0));
        if (!PATHFIND::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING(q, reinterpret_cast<Any>(node), reinterpret_cast<Any>(h), 1, 3.f, FALSE)) continue;
        const Vector3 n = vec(node[0], node[1], node[2]);
        const float d = dist(n, here);
        if (!std::isfinite(d) || d < 5.f || d > 60.f || std::fabs(n.z - here.z) > 8.f) continue;
        return *p = n, *heading = std::isfinite(h[0]) ? h[0] : 0.f, true;
    }
    *p = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(m, vec(3.5f, 3.f, 0.3f)), *heading = ENTITY::GET_ENTITY_HEADING(m);
    return false;
}
Vehicle ownedOut(uint32_t serial) {
    for (const Entity& e : worldList(VH_WORLD_VEHICLES)) if (exists(e) && serialOf(e) == serial) return e;
    return Vehicle{};
}
void bring(Vehicle v, const std::string& name) {
    if (v == myVehicle()) return say("You are in it");
    const Entity d = VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1);
    if (exists(d) && !dead(d)) return say("Someone is driving your " + name);
    Vector3 p;
    float h;
    const bool road = roadSpot(&p, &h);
    put(v, vec(p.x, p.y, p.z + 0.4f));
    ENTITY::SET_ENTITY_HEADING(v, h);
    WAIT(0);
    if (exists(v)) VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, FALSE, 0, FALSE);
    say(name + (road ? " is on the road by you" : " is beside you"));
}
// ScooterBros' own request. The phone app sends the vehicle service an event: which vehicle, its model, what it costs. This
// sends the same one, so the service itself brings the real vehicle, from wherever the story keeps it (read from the game's
// scripts, build 1.0.2.1: the app at 0x23c173, the service at 0x22c39e, where it charges at 0x3941c7).
// The service charges what the event says when the vehicle is there. At $0 it takes one of the day's credits instead; at $1
// it takes the dollar and leaves them.
struct Request {
    uint32_t serial, owner;      // 0: whoever you play
    uint64_t model;
    uint8_t recover, wrecked, quiet, noNote, repair, pad[3];
    int32_t price;
    uint8_t usesAll, pad2[3];
};
static_assert(sizeof(Request) == 32 && offsetof(Request, repair) == 0x14 && offsetof(Request, price) == 0x18 && offsetof(Request, usesAll) == 0x1c);
bool requestCode() {
#ifdef MARLIN_SIM
    return true;
#else
    static int ok = 0;
    if (ok) return ok > 0;
    static const uint8_t send[16] = {0x48, 0x89, 0xc8, 0x89, 0xd1, 0x48, 0x83, 0xe2, 0xf8, 0x83, 0xe1, 0x03, 0x83, 0xf9, 0x01, 0x48}, queue[16] = {0x56, 0x48, 0x81, 0xec, 0, 0x02, 0, 0, 0x48, 0x89, 0xd0, 0x89, 0xca, 0x45, 0x0f, 0xb7};
    ok = getGameVersion() == kBuild && codeIs(0x12cb0f0, send, 16) && codeIs(0x12cb120, queue, 16) ? 1 : -1;
    logf(ok > 0 ? "delivery: ready" : "delivery: off, the game's code is not the one it knows");
    return ok > 0;
#endif
}
void sendRequest(const Request& q) {
    // The native wants the event's type as an object of the script machine; of that it reads only the id and the size.
    alignas(16) static uint8_t type[0x88] = {};
    alignas(16) static uint64_t object[4] = {};
    alignas(16) uint64_t players[2] = {1, 0};
    alignas(16) Request data = q;
    *reinterpret_cast<uint32_t*>(type + 0x18) = 0x8AE82C70u, *reinterpret_cast<uint16_t*>(type + 0x70) = sizeof(Request);
    object[2] = reinterpret_cast<uint64_t>(type);
    vh::invoke<void>(0xE220C2324E227F3Cull, reinterpret_cast<Any>(&data), reinterpret_cast<Any>(object), reinterpret_cast<Any>(players));
}
struct Delivery { uint32_t serial = 0, owner = 0; uint64_t model = 0; std::string name; ULONGLONG since = 0; bool wrecked = false, recover = false; Vector3 from{}; } g_delivery;
// The dollar comes back. At $0 the service takes one of the day's credits, so there is no request that costs nothing: this
// one asks for $1 and pays it back into the account it left, once for each delivery.
struct Payback { ULONGLONG until = 0; int64_t had[2] = {-1, -1}; } g_payback;
constexpr int kPays[] = {VH_MONEY_WALLET, VH_MONEY_CHECKING};
void expectCharge() {
    g_payback.until = GetTickCount64() + 100000;
    for (int i = 0; i < 2; i++) g_payback.had[i] = moneyGet(kPays[i]);
}
void tickPayback() {
    if (!g_payback.until) return;
    if (GetTickCount64() > g_payback.until) return g_payback.until = 0, logf("delivery: no charge seen");
    for (int i = 0; i < 2; i++) {
        const int64_t now = moneyGet(kPays[i]), had = g_payback.had[i];
        if (now >= 0) g_payback.had[i] = now;
        if (had < 1 || now != had - 1) continue;
        g_payback.until = 0;
        const int which = kPays[i];
        return later([which] { logf(fmt("delivery: $1 taken from the %s, %s", which == VH_MONEY_WALLET ? "wallet" : "BuckMe account", moneyAdd(which, 1) ? "paid back" : "could not be paid back")); });
    }
}
void request(bool wrecked) {
    g_delivery.wrecked = wrecked, g_delivery.since = GetTickCount64();
    Request q{};
    q.serial = g_delivery.serial, q.owner = g_delivery.owner, q.model = g_delivery.model, q.price = 1, q.repair = 1;
    q.wrecked = wrecked, q.recover = wrecked || g_delivery.recover;
    if (!g_payback.until) expectCharge();
    sendRequest(q);
    logf(fmt("delivery: asked for %s (%08X)%s", g_delivery.name.c_str(), q.serial, wrecked ? " as a wreck" : ""));
}
// Why the service would not come now; the same things the app itself looks at.
const char* noDelivery() {
    if (!requestCode()) return "Delivery is not possible on this version of the game";
    if (leadNow() < 0) return "Go back to your own character first";
    if (PLAYER::GET_PLAYER_WANTED_LEVEL(PLAYER::PLAYER_PED_ID()) > 0) return "ScooterBros doesn't come while the police want you";
    if (const Vehicle v = myVehicle(); v.valid() && ENTITY::GET_ENTITY_SPEED(v) > 5.f) return "Slow down first";
    return nullptr;
}
void deliver(const Owned& o) {
    if (g_delivery.serial) return say(fmt("Your %s is still on its way", g_delivery.name.c_str()));
    if (const char* why = noDelivery()) return say(why);
    const Vehicle v = ownedOut(o.serial);
    if (v.valid() && v == myVehicle()) return say("You are in it");
    if (v.valid() && dist(at(v), at(me())) < 50.f) return say(fmt("Your %s is only %.0f m away", o.name.c_str(), dist(at(v), at(me()))));
    g_delivery = Delivery{o.serial, o.owner, o.key, o.name};  // whose: as the app sends it
    g_delivery.recover = o.recover;
    if (g_lastOwned != o.serial) g_lastOwned = o.serial, touch();
    request(o.wrecked || (v.valid() && !VEHICLE::IS_VEHICLE_DRIVEABLE(v, FALSE, FALSE)));
    say(fmt("ScooterBros is bringing your %s", o.name.c_str()));
}
void tickDelivery() {  // in heldMain
    static ULONGLONG next = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + 300;
    tickPayback();
    if (!g_delivery.serial) return;
    const Vehicle v = ownedOut(g_delivery.serial);
    if (v.valid() && dist(at(v), at(me())) < 60.f) {
        logf(fmt("delivery: %s is here after %.0f s", g_delivery.name.c_str(), double(now - g_delivery.since) / 1000));
        say(fmt("Your %s is here", g_delivery.name.c_str()));
        if (g_payback.until) g_payback.until = std::min(g_payback.until, now + 15000);  // the charge follows within moments
        g_delivery = Delivery{};
    } else if (now - g_delivery.since > 45000) {
        if (const float d = v.valid() ? dist(at(v), at(me())) : 1e9f; d < 300.f) {  // left at the nearest road
            say(fmt("Your %s is %.0f m from here", g_delivery.name.c_str(), d));
            return void(g_delivery = Delivery{});
        }
        if (!g_delivery.wrecked && !noDelivery()) return request(true);  // the app asks this way for a lost or wrecked one
        say(fmt("ScooterBros did not bring your %s. Try it from a road, outside missions.", g_delivery.name.c_str()));
        logf("delivery: nothing came");
        g_delivery = Delivery{};
    }
}
void callOwned(uint32_t serial) {
    syncOwned();
    if (!S.callAtOnce)
        for (const Owned& o : g_owned) if (o.serial == serial) return deliver(Owned(o));
    if (const Vehicle v = ownedOut(serial); v.valid()) return remember(v, serial), bring(v, std::find_if(g_owned.begin(), g_owned.end(), [&](const Owned& o) { return o.serial == serial; })->name);
    const auto o = std::find_if(g_owned.begin(), g_owned.end(), [&](const Owned& x) { return x.serial == serial; });
    if (o == g_owned.end()) return say("That one is not known any more");
    const Owned c = *o;
    Vector3 p;
    float h;
    roadSpot(&p, &h);
    Vehicle v;
    if (!spawnVehicle(c.key, vec(p.x, p.y, p.z + 0.4f), h, &v) || !v.valid()) return say(fmt("The game refused your %s here", c.name.c_str()));
    for (uint32_t part : c.parts) if (exists(v)) addVehiclePart(v, part);
    g_mine.push_back(v);
    say(fmt("Your %s was not out, so this is a copy with the same parts", c.name.c_str()));
}
const Owned* nextToCall() {  // the last one, or else the first in the app's order that is yours
    if (g_owned.empty()) return nullptr;
    const uint32_t you = leadNow() == 1 ? 0x072B3FF4u : 0xD058819Fu;
    auto o = std::find_if(g_owned.begin(), g_owned.end(), [&](const Owned& x) { return x.serial == g_lastOwned; });
    if (o == g_owned.end()) o = std::find_if(g_owned.begin(), g_owned.end(), [&](const Owned& x) { return x.owner == you && !x.wrecked; });
    if (o == g_owned.end()) o = std::find_if(g_owned.begin(), g_owned.end(), [&](const Owned& x) { return x.owner == you; });
    return o == g_owned.end() ? &g_owned.front() : &*o;
}
void callMine() {
    if (syncOwned() && !g_owned.empty()) return callOwned(nextToCall()->serial);
    uint32_t best = 0;
    float d = 1e9f;
    const Vector3 here = at(me());
    for (const Entity& e : worldList(VH_WORLD_VEHICLES)) {
        if (!exists(e) || e == myVehicle()) continue;
        const uint32_t s = serialOf(e);
        if (!s) continue;
        const float k = s == g_lastOwned ? -1.f : dist(at(e), here);
        if (k < d) d = k, best = s;
    }
    if (g_lastOwned && best != g_lastOwned && std::any_of(g_owned.begin(), g_owned.end(), [](const Owned& o) { return o.serial == g_lastOwned; })) best = g_lastOwned;
    if (!best) return say(g_carsWhy.empty() ? "You have no vehicles of your own yet" : g_carsWhy);
    callOwned(best);
}
