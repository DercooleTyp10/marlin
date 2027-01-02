// Marlin: a small, quiet story-mode menu for GTA VI on ViceHook 0.28.1 or newer.
//
// Three scripts, so that nothing slow or broken can freeze the menu:
//   uiMain    input and drawing, every frame
//   heldMain  switches that must be re-applied while on
//   jobMain   actions that wait (spawning, giving weapons, teleporting), one after another
// Keys are read by a thread of its own: a tap during a stutter is queued, not lost.
//
// How the game is driven (which natives, in what order) follows ViceMenu (ViceHook, MIT, Ethan Aldrich).
#include <windows.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "natives.h"
#include "nativepictures.h"
#include "spawnlist.h"
#include "weaponlist.h"
#include "data.h"
#include "parts.h"
#include "hash64.h"
#include "dash_cars.h"
#include "scenariolist.h"
#include "weatherlist.h"

namespace {

constexpr const char* kVersion = "1.9";
HMODULE g_module;
enum : WORD { XINPUT_UP = 1, XINPUT_DOWN = 2, XINPUT_LEFT = 4, XINPUT_RIGHT = 8, XINPUT_RB = 0x200, XINPUT_A = 0x1000, XINPUT_B = 0x2000 };
std::string g_status;          // shown in the menu's hint box for a moment
ULONGLONG g_statusUntil = 0;
bool g_open = false;

// ---- helpers ---------------------------------------------------------------------------------------------------
std::string fmt(const char* f, ...) {
    char b[512];
    va_list a;
    va_start(a, f);
    vsnprintf(b, sizeof b, f, a);
    va_end(a);
    return b;
}
void logf(const std::string& s) { logLine(("Marlin: " + s).c_str()); }
// In the menu while it is open, as a corner message while it isn't.
void say(const std::string& s) {
    logf(s);
    if (g_open) g_status = s, g_statusUntil = GetTickCount64() + 2600;
    else showNotification(s.c_str());
}
uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; s++) h += uint8_t(tolower(uint8_t(*s))), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11, h += h << 15;
    return h;
}
Vector3 vec(float x, float y, float z) {
    Vector3 v;
    v.x = x, v.y = y, v.z = z;
    return v;
}
std::string lower(std::string s) {
    for (char& c : s) c = char(tolower(uint8_t(c)));
    return s;
}

Ped me() { return PLAYER::PLAYER_PED_ID(); }
Vehicle myVehicle() { return PED::GET_VEHICLE_PED_IS_USING(me(), FALSE); }
Entity mover() {
    Vehicle v = myVehicle();
    return v.valid() ? v : me();
}
bool exists(Entity e) { return e.valid() && ENTITY::DOES_ENTITY_EXIST(e); }
void put(Entity e, Vector3 p) { ENTITY::SET_ENTITY_COORDS(e, p, FALSE, FALSE, FALSE, FALSE, -1.0f); }
void removeEntity(Entity e) {
    if (!exists(e)) return;
    alignas(16) Entity t = e;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(t, TRUE, TRUE);
    ENTITY::DELETE_ENTITY(reinterpret_cast<Any>(&t));
}

// ---- state -----------------------------------------------------------------------------------------------------
const float kSpeeds[] = {1.f, 1.25f, 1.5f, 2.f, 2.5f, 3.f};
const float kPower[] = {1.f, 2.f, 5.f, 10.f, 25.f, 50.f};
const float kDensity[] = {1.f, 0.f, 0.25f, 0.5f, 0.75f, 1.5f, 2.f};
const float kSlow[] = {1.f, 0.75f, 0.5f, 0.25f};
const float kFlySpeeds[] = {8.f, 20.f, 45.f, 100.f};
struct Weather { const char* label; const char* type; };
const Weather kWeather[] = {{"Game default", nullptr}, {"Sunny", "sunny"}, {"Clear", "am_clear"}, {"Mixed", "am_mixed"},
                            {"Fog", "fog"}, {"Heavy fog", "am_fog"}, {"Heavy rain", "am_heavyrain"},
                            {"Thunderstorm", "am_thunder_storm"}, {"Tropical storm", "am_tropical_storm"}, {"Hurricane", "hurricane"}};
struct Accent { const char* name; uint32_t rgb; };
const Accent kAccents[] = {{"Sea", 0x6CB9CE}, {"Sand", 0xDDB67D}, {"Sage", 0x93BF93}, {"Coral", 0xE58F7B}, {"Grey", 0xB9BEC5}};

struct State {
    bool god, neverWanted, copsIgnore, invisible, stamina, focus, noRagdoll, superJump;
    int run;
    bool noclip;
    int flySpeed = 1;
    bool ammo, oneShot, explosive;
    bool vehGod, seatbelt, vehFly;
    int power;
    bool enter = true, replace = true, noTrackers = true;
    int weather, hour = 12, traffic, peds, slow, gravity;
    bool freezeClock;
    int personUse, guardCount = 1, guardGun, regen, gun, itemCount, reach = 1, driveSpeed = 1;
    bool guardGod, everyoneIgnores, field, hole, carGun, meteors, riot, flee, noCops;
    bool freecam, speedo = true, info, dot, espPeds, espCars, thermal, night;
    int mph, rain, wind;
    bool limit = true;
    int stopGear = 0;  // when the car stands, on Manual: neutral, first, or as it was
    int speedAt, speedLook, mapSize, speedSize = 1;  // the speedometer
    int speedShow = 2, dashAt, dashLook, dashSize = 1;  // the gauges
    int callAtOnce;
    int manual, shiftTime = 1, padShift;             // the gearbox
    int accent, side, scale = 2;
    bool pictures = true, remember = true;
} S;

std::vector<std::string> g_favs;
struct Spot { std::string name; float x, y, z; };
std::vector<Spot> g_spots;
std::map<int, std::string> g_hotkeys;  // virtual key -> row id
int g_menuKey = 0;                     // 0: automatic
bool g_dirty = false;                  // settings to write
ULONGLONG g_dirtyAt = 0;
std::string g_plate;                   // for vehicles spawned here
const char* g_moreWeather = nullptr;   // one of World > More weather, over the Weather row
void touch() { g_dirty = true, g_dirtyAt = GetTickCount64(); }

// ---- the job queue ---------------------------------------------------------------------------------------------
std::deque<std::function<void()>> g_jobs;
bool g_busy = false;
void later(std::function<void()> f) {
    if (g_jobs.size() < 8) g_jobs.push_back(std::move(f));
}

// ---- player ----------------------------------------------------------------------------------------------------
void heal() {
    Ped p = me();
    ENTITY::SET_ENTITY_HEALTH(p, ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE), Entity{}, FALSE, FALSE);
    for (int i = 0; i < 6; i++) {
        const float max = PED::VI_GET_PED_VITAL_MAX(p, i);
        if (max > 0) PED::VI_SET_PED_VITAL(p, max, i);
    }
    say("Healed");
}
int g_oldMaxWanted = -1;
void neverWanted(bool on) {
    Ped p = me();
    if (on) {
        const int m = PLAYER::GET_MAX_WANTED_LEVEL();
        if (m > 0) g_oldMaxWanted = m;
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p);
    } else {
        PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(p, FALSE);
        PLAYER::SET_MAX_WANTED_LEVEL(g_oldMaxWanted > 0 ? g_oldMaxWanted : 5);
    }
}
void undoPed(Ped p) {  // what the switches did to a ped, taken back: on switching off, and when you become someone else
    if (!exists(p)) return;
    if (S.god) ENTITY::SET_ENTITY_INVINCIBLE(p, FALSE), ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, TRUE);
    if (S.invisible) ENTITY::SET_ENTITY_VISIBLE(p, TRUE);
    if (S.noRagdoll) PED::SET_PED_CAN_RAGDOLL(p, TRUE);
    if (S.ammo) WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, FALSE);
    if (S.seatbelt) PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(p, 0);
    if (S.copsIgnore) PLAYER::SET_POLICE_IGNORE_PLAYER(p, FALSE);
    if (S.everyoneIgnores) PLAYER::SET_EVERYONE_IGNORE_PLAYER(p, FALSE);
    if (S.run) PED::SET_PED_MOVE_RATE_OVERRIDE(p, 1.f);
}
void undoVehicle(Vehicle v) {
    if (!exists(v)) return;
    if (S.vehGod) {
        ENTITY::SET_ENTITY_INVINCIBLE(v, FALSE);
        VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(v, TRUE);
        VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(v, TRUE);
    }
    if (S.vehFly) VEHICLE::SET_VEHICLE_GRAVITY(v, TRUE);
    if (S.power) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.f);
}

// ---- noclip ----------------------------------------------------------------------------------------------------
using KeyFn = SHORT(WINAPI*)(int);
KeyFn g_raw = nullptr;                    // below ViceHook's hook, which hides the keys Marlin keeps from the game
std::atomic<bool> g_all{false};           // typing: every key is the menu's
bool keyDown(int vk) {
    DWORD pid = 0;
    if (g_all) return false;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId() && (g_raw ? g_raw(vk) : GetAsyncKeyState(vk)) < 0;
}
Entity g_clipped;
ULONGLONG g_fallUntil = 0;  // no fall damage until landed, after noclip ends in the air
Ped g_fallPed;
void release(Entity e) {
    if (!exists(e)) return;
    ENTITY::FREEZE_ENTITY_POSITION(e, FALSE);
    ENTITY::SET_ENTITY_COLLISION(e, TRUE, TRUE, FALSE);
}
void endFallGuard() {
    if (!g_fallUntil) return;
    g_fallUntil = 0;
    if (!S.god && exists(g_fallPed)) ENTITY::SET_ENTITY_INVINCIBLE(g_fallPed, FALSE), ENTITY::SET_ENTITY_CAN_BE_DAMAGED(g_fallPed, TRUE);
}
// What the keys and the left stick ask for: forward, right, up, each -1 to 1.
void moveInput(float* f, float* r, float* u) {
    *f = float(keyDown('W')) - float(keyDown('S'));
    *r = float(keyDown('D')) - float(keyDown('A'));
    *u = float(keyDown(VK_SPACE)) - float(keyDown(VK_CONTROL));
    VhPad pad{};
    if (getPadState(&pad)) {
        auto axis = [](SHORT v) { return std::abs(int(v)) < 8000 ? 0.f : v / 32767.f; };
        *f += axis(pad.thumbLY), *r += axis(pad.thumbLX);
        *u += (pad.rightTrigger - pad.leftTrigger) / 255.f;
    }
    *f = std::clamp(*f, -1.f, 1.f), *r = std::clamp(*r, -1.f, 1.f), *u = std::clamp(*u, -1.f, 1.f);
}
// Camera to ENTITY is where the player looks, whatever unit the game keeps camera angles in.
bool lookDir(Vector3 at, float* d) {
    const Vector3 c = CAM::GET_GAMEPLAY_CAM_COORD();
    d[0] = at.x - c.x, d[1] = at.y - c.y, d[2] = at.z - c.z;
    const float n = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (!(n > 0.01f)) return false;
    for (int i = 0; i < 3; i++) d[i] /= n;
    return true;
}
void tickNoclip() {
    const Entity e = S.noclip ? mover() : Entity{};
    if (g_clipped.valid() && e != g_clipped) {  // off, or in or out of a vehicle
        release(g_clipped);
        if (!S.noclip) g_fallUntil = GetTickCount64() + 15000, g_fallPed = me();
        g_clipped = Entity{};
    }
    if (!e.valid()) return;
    endFallGuard();
    g_clipped = e;
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    ENTITY::SET_ENTITY_COLLISION(e, FALSE, FALSE, FALSE);
    float f, r, u, d[3];
    moveInput(&f, &r, &u);
    if (f == 0 && r == 0 && u == 0) return;
    const Vector3 p = ENTITY::GET_ENTITY_COORDS(e, FALSE);
    if (!lookDir(p, d)) return;
    const float flat = std::max(0.05f, std::sqrt(d[0] * d[0] + d[1] * d[1]));
    const float k = kFlySpeeds[S.flySpeed] * (keyDown(VK_SHIFT) ? 3.f : 1.f) * std::clamp(MISC::GET_FRAME_TIME(), 0.f, 0.1f);
    put(e, vec(p.x + (d[0] * f + d[1] / flat * r) * k, p.y + (d[1] * f - d[0] / flat * r) * k, p.z + (d[2] * f + u) * k));
}
void tickFallGuard(Ped p) {
    if (!g_fallUntil) return;
    static ULONGLONG calmSince = 0;
    const ULONGLONG now = GetTickCount64();
    const bool calm = !PED::IS_PED_FALLING(p) && ENTITY::GET_ENTITY_SPEED(p) < 2.f;
    calmSince = calm ? (calmSince ? calmSince : now) : 0;
    if (now > g_fallUntil || p != g_fallPed || (calmSince && now - calmSince > 1200)) return calmSince = 0, endFallGuard();
    ENTITY::SET_ENTITY_INVINCIBLE(p, TRUE);
}

// ---- vehicles --------------------------------------------------------------------------------------------------
bool needVehicle(Vehicle* v) {
    *v = myVehicle();
    if (!v->valid()) say("Get in a vehicle first");
    return v->valid();
}
void repair() {
    Vehicle v;
    if (!needVehicle(&v)) return;
    VEHICLE::SET_VEHICLE_FIXED(v);
    VEHICLE::SET_VEHICLE_ENGINE_HEALTH(v, 1000.f);
    VEHICLE::SET_VEHICLE_BODY_HEALTH(v, 1000.f);
    VEHICLE::SET_VEHICLE_PETROL_TANK_HEALTH(v, 1000.f);
    VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.f);
    for (int t = 0; t < 8; t++) VEHICLE::SET_VEHICLE_TYRE_FIXED(v, t);
    say("Repaired and cleaned");
}
std::deque<Vehicle> g_mine;  // vehicles spawned here, oldest first
bool bigVehicle(const std::string& c) { return c == "Planes" || c == "Helicopters" || c == "Boats" || c == "Industrial & Utility" || c == "Trailers & Trains"; }
void untrack(const Vehicle& v, bool tell);
Vehicle spawnAny(uint64_t key, const char* name, bool big) {
    const Vehicle was = myVehicle();
    const Entity from = was.valid() ? was : me();
    const float speed = was.valid() ? ENTITY::GET_ENTITY_SPEED(was) : 0.f, h = ENTITY::GET_ENTITY_HEADING(from);
    const Vehicle old = S.replace && !g_mine.empty() ? g_mine.back() : Vehicle{};
    // The game stops a script at 98 vehicles of its own: older ones are handed back to it.
    while (g_mine.size() > 12) {
        alignas(16) Entity t = g_mine.front();
        if (exists(t) && t != was) ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&t));
        g_mine.pop_front();
    }
    Vehicle v;
    if (!spawnVehicle(key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(from, vec(0, big ? 14.f : 6.f, 0.5f)), h, &v) || !v.valid())
        return say(fmt("The game refused the %s here", name)), Vehicle{};
    if (!g_plate.empty()) vehiclePlateSet(v, g_plate.c_str());  // only works before the plate is first drawn
    if (S.enter) {
        PED::SET_PED_INTO_VEHICLE(me(), v, -1);
        VEHICLE::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE);
        if (speed > 3.f && !big) VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, speed, FALSE);
    }
    if (old.valid()) {
        WAIT(0);
        if (old != myVehicle()) removeEntity(old), g_mine.erase(std::remove(g_mine.begin(), g_mine.end(), old), g_mine.end());
    }
    g_mine.push_back(v);
    if (S.noTrackers) untrack(v, false);
    say(fmt("%s spawned", name));
    return v;
}
void spawnVeh(const VehRow* r) { spawnAny(r->key, r->name, bigVehicle(r->cat)); }
void removeMine() {
    int n = 0;
    const Vehicle here = myVehicle();
    std::deque<Vehicle> keep;
    for (const Vehicle& v : g_mine) {
        if (v == here) keep.push_back(v);
        else if (exists(v)) removeEntity(v), n++;
    }
    g_mine = keep;
    say(fmt("%d removed", n));
}
void look(int slot, int option) {
    Vehicle v;
    if (needVehicle(&v)) _UNNAMED::_0xF8D9720AB9633C40(v, int(kLooks[slot].ids[option]));
}

// ---- weapons ---------------------------------------------------------------------------------------------------
void giveGroup(size_t from, size_t to, bool every) {
    int got = 0, all = 0;
    for (size_t g = from; g < to; g++) {
        if (every && !kWeapons[g].every) continue;
        for (int i = 0; i < kWeapons[g].count; i++) all++, got += giveWeapon(me(), kWeapons[g].weapons[i].key) != FALSE;
    }
    say(got == all ? fmt("%d weapons given", got) : fmt("%d of %d weapons given", got, all));
}
void shotAt(int mode, Entity t);
void tickShots(Ped p) {
    if ((!S.oneShot && !S.explosive && !S.gun) || !PED::IS_PED_SHOOTING(p)) return;
    alignas(16) Entity t;
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&t)) || !exists(t)) return;
    if (S.oneShot && ENTITY::IS_ENTITY_A_PED(t)) ENTITY::SET_ENTITY_HEALTH(t, 0, p, FALSE, FALSE);
    if (S.explosive) FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(t, FALSE), 2, 1.f, TRUE, FALSE, 0.5f);
    if (S.gun) shotAt(S.gun, t);
}

// ---- teleport (job script) -------------------------------------------------------------------------------------
std::vector<Vector3> g_back;
bool groundZ(Vector3 at, float* z, bool* fault) {
    alignas(16) float normal[4] = {};
    alignas(16) float found = std::numeric_limits<float>::quiet_NaN();
    at.z = 1000.f;
    const bool ok = MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(at, reinterpret_cast<Any>(&found), reinterpret_cast<Any>(normal)) != FALSE;
    *fault = !ok && std::isnan(found);
    if (ok) *z = found;
    return ok && !std::isnan(found);
}
bool waterZ(Vector3 at, float* z) {
    alignas(16) uint64_t b[2] = {};
    const bool ok = WATER::GET_WATER_HEIGHT_NO_WAVES(at, reinterpret_cast<Any>(b)) != FALSE;
    memcpy(z, b, 4);
    return ok;
}
// Holds E at P until the ground there has been loaded for half a second. FALSE when it never was.
bool holdUntilLoaded(Entity e, Vector3 p, DWORD ms) {
    const ULONGLONG until = GetTickCount64() + ms;
    ULONGLONG since = 0;
    while (GetTickCount64() < until && exists(e)) {
        STREAMING::REQUEST_COLLISION_AT_COORD(p);
        put(e, p);
        const ULONGLONG now = GetTickCount64();
        since = ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(e) ? (since ? since : now) : 0;
        if (since && now - since >= 500) return true;
        WAIT(0);
    }
    return false;
}
void goTo(Vector3 d, std::string name, bool remember = true) {
    const Entity e = mover();
    if (!exists(e)) return;
    if (remember) {
        g_back.push_back(ENTITY::GET_ENTITY_COORDS(e, FALSE));
        if (g_back.size() > 20) g_back.erase(g_back.begin());
    }
    float z = d.z;
    bool found = d.z != 0.f;
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    if (!found) {  // only a map position: wait above it, then ask for the ground
        const Vector3 high = vec(d.x, d.y, 150.f);
        if (holdUntilLoaded(e, high, 8000)) {
            bool fault = false;
            found = groundZ(d, &z, &fault);
        }
        float w;
        if (waterZ(high, &w) && (!found || w > z)) z = w, found = true;
    }
    if (found) {
        const Vector3 at = vec(d.x, d.y, z + 1.f);
        put(e, at);
        holdUntilLoaded(e, at, 5000);  // so nobody falls through a street that isn't there yet
    }
    if (!S.noclip) ENTITY::FREEZE_ENTITY_POSITION(e, FALSE);
    if (!found) g_fallUntil = GetTickCount64() + 15000, g_fallPed = me();
    say(found ? name : "No ground found there: you are above it");
}

#include "features.h"
#include "drive.h"
#include "shop.h"

// ---- held switches ---------------------------------------------------------------------------------------------
void setWeather() {
    const char* w = S.weather ? kWeather[S.weather].type : g_moreWeather;
    if (w) MISC::SET_WEATHER_TYPE(joaat(w), TRUE, TRUE, TRUE, 0.f, TRUE, FALSE);
    else MISC::CLEAR_WEATHER_TYPE_PERSIST();
}
Ped g_ped;
Vehicle g_veh;
bool g_slowed = false;
void tickStanding();
void heldMain() {
    ULONGLONG slowAt = 0, weatherAt = 0;
    bool jumped = false;
    for (;; WAIT(0)) {
        guardSaves();
        const Ped p = me();
        if (!exists(p)) continue;
        if (p != g_ped) {
            undoPed(g_ped), endFallGuard();
            if (g_own.valid() && g_ped == g_own && exists(g_own)) park(g_own, true);  // it waits, hidden: undoing Invisible must not show it
            g_ped = p, slowAt = 0;
        }
        const Vehicle v = myVehicle();
        if (v != g_veh) undoVehicle(g_veh), g_veh = v, slowAt = 0;
        tickBox(v), tickLimit(v), tickOwned(v), tickDelivery(), tickStanding();
        tickNoclip();
        tickFallGuard(p);
        tickCam(p);
        tickCarry();
        tickGuards();
        tickSandbox(p);
        if (S.flee) PLAYER::SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(p);
        if (S.run) PED::SET_PED_MOVE_RATE_OVERRIDE(p, kSpeeds[S.run]);
        if (S.neverWanted) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(p), PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(p, TRUE);
        if (S.superJump) {
            const bool j = PED::IS_PED_JUMPING(p) != FALSE;
            if (j && !jumped) {
                const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(p);
                ENTITY::SET_ENTITY_VELOCITY(p, vec(f.x * 8.f, f.y * 8.f, 16.f));
            }
            jumped = j;
        }
        tickShots(p);
        if (S.traffic) {
            VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.traffic]);
            VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.traffic]);
            VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.traffic]);
        }
        if (S.peds) {
            PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.peds]);
            PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME(kDensity[S.peds]);
        }
        if (S.slow) MISC::SET_TIME_SCALE(kSlow[S.slow]), g_slowed = true;
        else if (g_slowed) MISC::SET_TIME_SCALE(1.f), g_slowed = false;
        if (v.valid()) {
            if (S.power) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, kPower[S.power]);
            if (S.vehFly && !S.noclip) {
                float f, r, u, d[3];
                moveInput(&f, &r, &u);
                VEHICLE::SET_VEHICLE_GRAVITY(v, FALSE);
                if (lookDir(ENTITY::GET_ENTITY_COORDS(v, FALSE), d)) {
                    const float k = f > 0 ? 45.f * f : 15.f * f;
                    ENTITY::SET_ENTITY_VELOCITY(v, vec(d[0] * k, d[1] * k, d[2] * k + u * 12.f));
                }
            }
        }
        const ULONGLONG now = GetTickCount64();
        if ((S.weather || g_moreWeather) && now - weatherAt > 5000) weatherAt = now, setWeather();
        if (now - slowAt < 500) continue;  // the game's own scripts set these back now and then
        slowAt = now;
        if (S.god) ENTITY::SET_ENTITY_INVINCIBLE(p, TRUE), ENTITY::SET_ENTITY_CAN_BE_DAMAGED(p, FALSE);
        if (S.neverWanted) PLAYER::SET_MAX_WANTED_LEVEL(0);
        if (S.copsIgnore) PLAYER::SET_POLICE_IGNORE_PLAYER(p, TRUE);
        if (S.everyoneIgnores) PLAYER::SET_EVERYONE_IGNORE_PLAYER(p, TRUE);
        if (S.noCops) PED::SET_CREATE_RANDOM_COPS(FALSE);
        if (S.regen && !dead(p)) {
            const int h = ENTITY::GET_ENTITY_HEALTH(p), max = ENTITY::GET_ENTITY_MAX_HEALTH(p, FALSE);
            if (h > 0 && h < max) ENTITY::SET_ENTITY_HEALTH(p, std::min(max, h + (S.regen == 1 ? 2 : 10)), Entity{}, FALSE, FALSE);
        }
        if (S.invisible) ENTITY::SET_ENTITY_VISIBLE(p, FALSE);
        if (S.stamina) PED::_RESTORE_PED_STAMINA(p, 100.f);
        if (S.focus && PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(p, 0) < 100.f) PLAYER::VI_CHARGE_SPECIAL_ABILITY(p, 0, 100.f, TRUE, FALSE);
        if (S.noRagdoll) PED::SET_PED_CAN_RAGDOLL(p, FALSE);
        if (S.ammo) WEAPON::SET_PED_INFINITE_AMMO_CLIP(p, TRUE);
        if (S.seatbelt) PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(p, 1);
        if (v.valid() && S.vehGod) {
            ENTITY::SET_ENTITY_INVINCIBLE(v, TRUE);
            VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(v, FALSE);
            VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(v, FALSE);
        }
    }
}
void jobMain() {
    for (;; WAIT(0)) {
        if (g_jobs.empty()) continue;
        auto job = std::move(g_jobs.front());
        g_jobs.pop_front();
        g_busy = true;
        if (exists(me())) job();
        g_busy = false;
    }
}

// ---- the menu's rows -------------------------------------------------------------------------------------------
enum Kind { ACTION, TOGGLE, CHOICE, LINK, TEXT, SECTION };  // SECTION: names what comes below it; the cursor passes it by
struct Row {
    Kind kind = ACTION;
    std::string id, label, hint;
    bool* on = nullptr;
    int* at = nullptr;
    std::vector<std::string> opts;
    std::function<void()> act;           // ACTION
    std::function<void(bool)> toggled;   // TOGGLE: before the switch changes when turning off, after when turning on
    std::function<void(int)> picked;     // CHOICE
    std::function<void(int)> stepped;    // ACTION: Left (-1) and Right (1)
    std::function<std::string()> value;  // ACTION: shown on the right
    bool keep = true;                    // saved between sessions
    int page = -1;                       // LINK: the page, or act opens one
    uint64_t pic = 0;                    // a picture of the game's own
    char picKind = 'v';
    int item = -1;                       // in a list of your own: which one it is
};
struct Page {
    std::string title;
    std::vector<Row> rows;
    int cursor = 0, top = 0;
    std::string noun;                    // "vehicles": this page and those under it have a search of their own
    std::function<std::vector<Row>()> all;  // what that search looks through, for pages that change
};
std::deque<Page> g_pages;
enum { MAIN, SEARCH, FAVS, SPOTS, GARAGE, LOADOUTS, OUTFITS, NEARBY, OWNED, SHOP, SHOPGROUP, SHOPSLOT, GUN, GUNREGION, GUNSLOT, FIXED };
std::vector<int> g_stack;
std::string g_query;

Row action(std::string label, std::string hint, std::function<void()> f) {
    Row r;
    r.label = std::move(label), r.hint = std::move(hint), r.act = std::move(f);
    return r;
}
Row job(std::string label, std::string hint, std::function<void()> f) {
    return action(std::move(label), std::move(hint), [f] { later(f); });
}
Row toggle(std::string label, std::string hint, bool* on, std::function<void(bool)> f = nullptr, bool keep = true) {
    Row r;
    r.kind = TOGGLE, r.label = std::move(label), r.hint = std::move(hint), r.on = on, r.toggled = std::move(f), r.keep = keep;
    return r;
}
Row choice(std::string label, std::string hint, int* at, std::vector<std::string> o, std::function<void(int)> f = nullptr, bool keep = true) {
    Row r;
    r.kind = CHOICE, r.label = std::move(label), r.hint = std::move(hint), r.at = at, r.opts = std::move(o), r.picked = std::move(f), r.keep = keep;
    return r;
}
Row link(std::string label, int page, std::string hint = "") {
    Row r;
    r.kind = LINK, r.label = std::move(label), r.hint = std::move(hint), r.page = page;
    return r;
}
Row into(std::string label, std::string hint, std::function<void()> f) {  // a link that sets something up first
    Row r = link(std::move(label), -1, std::move(hint));
    r.act = std::move(f);
    return r;
}
Row text(std::string label, std::string hint = "") {
    Row r;
    r.kind = TEXT, r.label = std::move(label), r.hint = std::move(hint);
    return r;
}
Row head(std::string label) {
    Row r;
    r.kind = SECTION, r.label = std::move(label);
    return r;
}
Row numbered(Row r, size_t i) { return r.item = int(i), r; }
int addPage(std::string title, std::vector<Row> rows, const std::string& scope = "") {
    for (Row& r : rows)
        if (r.id.empty() && r.kind != LINK && r.kind != TEXT && r.kind != SECTION) r.id = (scope.empty() ? title : scope) + "/" + r.label;
    Page p;
    p.title = std::move(title), p.rows = std::move(rows);
    g_pages.push_back(std::move(p));
    return int(g_pages.size()) - 1;
}
void openSearch(int scope);
// Gives a page, and all the pages under it, a search of their own.
int searchable(int page, const std::string& noun) {
    g_pages[page].noun = noun;
    auto& rows = g_pages[page].rows;
    rows.insert(rows.begin(), into("Search " + noun, "Tab does the same.", [page] { openSearch(page); }));
    return page;
}
template <size_t N> std::vector<std::string> nums(const float (&a)[N], const char* f, const char* first = nullptr) {
    std::vector<std::string> o;
    for (float v : a) o.push_back(o.empty() && first ? first : fmt(f, v));
    return o;
}
template <size_t N, class F> uint64_t pictureOf(const vm::native::Binding (&rows)[N], F id) {
    for (const auto& b : rows)
        if (b.row == uint64_t(id)) return b.texture;
    return 0;
}

#include "pages.h"
#include "standing.h"

int vehiclePages() {
    std::vector<Row> top;
    for (size_t i = 0; i < std::size(kVeh);) {
        std::vector<Row> rows;
        const char* cat = kVeh[i].cat;
        for (; i < std::size(kVeh) && !strcmp(kVeh[i].cat, cat); i++) {
            const VehRow* v = &kVeh[i];
            Row r = job(v->name, "", [v] { spawnVeh(v); });
            r.id = std::string("vehicle/") + v->model + fmt("/%llx", (unsigned long long)v->key);
            r.pic = pictureOf(vm::native::vehicles, v->key);
            rows.push_back(std::move(r));
        }
        top.push_back(link(cat, addPage(cat, std::move(rows))));
    }
    return searchable(addPage("Spawn vehicle", std::move(top)), "vehicles");
}
int weaponPages() {
    std::vector<Row> top;
    for (size_t g = 0; g < std::size(kWeapons); g++) {
        std::vector<Row> rows{job("All of these", "", [g] { giveGroup(g, g + 1, false); })};
        for (int i = 0; i < kWeapons[g].count; i++) {
            const GiveWeapon* w = &kWeapons[g].weapons[i];
            Row r = job(w->name, "", [w] {
                say(giveWeapon(me(), w->key) ? fmt("%s given", w->name) : fmt("The game refused the %s", w->name));
            });
            r.id = fmt("weapon/%08x", w->key);
            r.pic = pictureOf(vm::native::inventory, w->key), r.picKind = 'i';
            rows.push_back(std::move(r));
        }
        top.push_back(link(kWeapons[g].title, addPage(kWeapons[g].title, std::move(rows), std::string("Weapons ") + kWeapons[g].title)));
    }
    return searchable(addPage("Give weapon", std::move(top)), "weapons");
}
int placePages() {
    std::vector<Row> top;
    const size_t n = std::size(kPlace);
    for (size_t i = 0; i < n;) {
        const char* cat = kPlace[i].cat;
        std::vector<Row> areas;
        size_t all = i;
        while (all < n && !strcmp(kPlace[all].cat, cat)) all++;
        const bool split = all - i > 30;  // a short category is one list, a long one a list an area
        std::vector<Row> rows;
        for (; i < all; i++) {
            const PlaceRow* p = &kPlace[i];
            Row r = job(p->name, p->area, [p] { goTo(vec(p->x, p->y, p->z), p->name); });
            r.id = std::string("place/") + p->name + fmt("/%.0f/%.0f", p->x, p->y);
            rows.push_back(std::move(r));
            if (split && (i + 1 == all || strcmp(kPlace[i + 1].area, p->area))) {
                areas.push_back(link(p->area, addPage(p->area, std::move(rows)), fmt("%d places", int(rows.size()))));
                rows.clear();
            }
        }
        top.push_back(link(cat, addPage(cat, split ? std::move(areas) : std::move(rows))));
    }
    return searchable(addPage("Places", std::move(top)), "places");
}
int looksPage() {
    std::vector<Row> rows;
    std::vector<std::string> colours;
    for (auto& c : kColours) colours.push_back(c.name);
    static int body = 0, second = 0;
    rows.push_back(choice("Body colour", "Applied as you change it.", &body, colours, [](int i) { paint(1, kColours[i].rgb); }, false));
    rows.push_back(choice("Second colour", "Applied as you change it.", &second, colours, [](int i) { paint(2, kColours[i].rgb); }, false));
    rows.push_back(action("Body colour by code", "A hex code such as FF8800. The game uses its nearest paint.", [] {
        typeIn("Body colour", "Six hex digits, such as FF8800, then Enter.", "", 7, [](const std::string& t) {
            const std::string h = !t.empty() && t[0] == '#' ? t.substr(1) : t;
            if (h.size() != 6 || h.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return say("That is not a colour code");
            if (paint(1, uint32_t(strtoul(h.c_str(), nullptr, 16)))) say("Painted");
        });
    }));
    static int at[std::size(kLooks)];
    for (size_t i = 0; i < std::size(kLooks); i++) {
        const LookSlot& s = kLooks[i];
        if (!s.names) continue;
        auto named = [&s](int k) { return s.names[k] && *s.names[k] ? std::string(s.names[k]) : fmt("No. %d", k + 1); };
        std::string title = s.title;
        if (title == "Paint 1" || title == "Paint 2") continue;  // the two rows above have more colours
        if (s.count <= 30) {
            std::vector<std::string> o;
            for (int k = 0; k < s.count; k++) o.push_back(named(k));
            rows.push_back(choice(title, "Applied as you change it.", &at[i], std::move(o), [i](int k) { look(int(i), k); }, false));
            continue;
        }
        std::map<std::string, std::vector<Row>> by;
        for (int k = 0; k < s.count; k++) {
            const std::string name = named(k);
            const uint8_t c = uint8_t(name[0]);
            Row r = action(name, "", [i, k] { look(int(i), k); });
            r.id = "rim/" + name;
            r.pic = pictureOf(vm::native::rims, s.ids[k]), r.picKind = 'i';
            by[isdigit(c) ? "0-9" : std::string(1, char(toupper(c)))].push_back(std::move(r));
        }
        std::vector<Row> letters;
        for (auto& [l, rs] : by) letters.push_back(link(l, addPage(title + " " + l, std::move(rs))));
        rows.push_back(link(title, searchable(addPage(title, std::move(letters)), lower(title))));
    }
    return addPage("Paint and wheels", std::move(rows));
}

int menuKey() {
    if (g_menuKey) return g_menuKey;
    return GetModuleHandleW(L"Kerosene.asi") ? VK_F1 : VK_F4;  // Kerosene opens on F4 under VODKA
}
std::string keyName(int vk) {
    if (vk >= VK_F1 && vk <= VK_F24) return fmt("F%d", vk - VK_F1 + 1);
    UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_DELETE || vk == VK_INSERT || vk == VK_DIVIDE) sc |= 0x100;
    wchar_t w[64] = L"";
    char u[128] = "";
    if (GetKeyNameTextW(LONG(sc << 16), w, 64) > 0) WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof u, nullptr, nullptr);
    return u[0] ? u : fmt("key %d", vk);
}
bool g_bindMenu = false;           // the next key opens the menu from now on
std::string g_bindRow;             // the next key is this row's hotkey
void ask(const std::string& s) { g_status = s, g_statusUntil = GetTickCount64() + 60000; }
const Row* findRow(const std::string& id) {
    for (size_t i = FIXED; i < g_pages.size(); i++)
        for (const Row& r : g_pages[i].rows)
            if (r.id == id) return &r;
    return nullptr;
}
bool isFav(const std::string& id) { return !id.empty() && std::find(g_favs.begin(), g_favs.end(), id) != g_favs.end(); }
int hotkeyOf(const std::string& id) {
    for (auto& [k, r] : g_hotkeys)
        if (!id.empty() && r == id) return k;
    return 0;
}

void rebuildFavs() {
    auto& p = g_pages[FAVS];
    p.rows.clear();
    for (auto& id : g_favs)
        if (const Row* r = findRow(id)) p.rows.push_back(*r);
    if (p.rows.empty()) p.rows.push_back(text("Nothing here yet", "Press Y on any row to keep it here."));
}
void rebuildSpots() {
    auto& p = g_pages[SPOTS];
    p.rows.clear();
    p.rows.push_back(action("Save where I am", "", [] {
        const Vector3 at = ENTITY::GET_ENTITY_COORDS(mover(), FALSE);
        int n = 1;
        auto taken = [](const std::string& s) { return std::any_of(g_spots.begin(), g_spots.end(), [&](const Spot& o) { return o.name == s; }); };
        while (taken(fmt("Spot %d", n))) n++;
        g_spots.push_back({fmt("Spot %d", n), at.x, at.y, at.z});
        touch();
        say(fmt("Saved as Spot %d", n));
        rebuildSpots();
    }));
    if (!g_spots.empty()) p.rows.push_back(head("Your spots"));
    for (const Spot& s : g_spots)
        p.rows.push_back(numbered(job(s.name, "R renames it, Delete removes it.", [s] { goTo(vec(s.x, s.y, s.z), s.name); }), size_t(&s - g_spots.data())));
}
// Two kinds of search. The main one finds options and pages. Each long list (vehicles, places, items, parts...) has its
// own, which finds only what is in that list.
struct Entry { std::string label, all; Row row; int rank; };
int g_scope = MAIN;
bool listKind(const std::string& id) {
    static const char* const kinds[] = {"vehicle/", "weapon/", "place/", "person/", "object/", "item/", "animation/", "weather/", "rim/"};
    return std::any_of(std::begin(kinds), std::end(kinds), [&](const char* k) { return !id.compare(0, strlen(k), k); });
}
void under(int page, const std::string& where, std::vector<Entry>& out, bool top = true) {
    const Page& p = g_pages[page];
    for (const Row& r : p.rows) {
        if (r.kind == LINK && r.page >= FIXED && (top || g_pages[r.page].noun.empty())) under(r.page, where.empty() || top ? r.label : where + ", " + r.label, out, false);
        if (r.id.empty() || !listKind(r.id)) continue;
        Entry e{lower(r.label), "", r, 0};
        if (e.row.hint.empty()) e.row.hint = where;
        e.all = e.label + " " + lower(where + " " + r.hint);
        out.push_back(std::move(e));
    }
}
bool g_indexStale = false;  // a page came or went: the index is made again
const std::vector<Entry>& indexOf(int scope) {
    static std::map<int, std::vector<Entry>> kept;
    if (g_indexStale) kept.clear(), g_indexStale = false;
    static std::vector<Entry> passing;  // of a page that changes
    if (g_pages[scope].all) {
        passing.clear();
        for (Row& r : g_pages[scope].all()) passing.push_back({lower(r.label), lower(r.label + " " + r.hint), r, 0});
        return passing;
    }
    auto it = kept.find(scope);
    if (it != kept.end()) return it->second;
    std::vector<Entry>& out = kept[scope];
    if (scope != MAIN) return under(scope, "", out), out;
    std::vector<int> pages{MAIN};  // every page of options, and the way into every list
    std::vector<std::string> path{""};
    for (size_t i = 0; i < pages.size(); i++)
        for (const Row& r : g_pages[pages[i]].rows) {
            if (r.kind == TEXT || r.kind == SECTION || listKind(r.id) || (r.kind == LINK && (r.page == SEARCH || (r.page < 0 && !r.label.compare(0, 7, "Search "))))) continue;
            Entry e{lower(r.label), "", r, r.kind == LINK ? 1 : 0};
            e.all = e.label + " " + lower(r.hint + " " + path[i]);
            if (!path[i].empty()) e.row.hint += (r.hint.empty() ? "" : " ") + ("In " + path[i] + ".");
            out.push_back(std::move(e));
            if (r.kind != LINK || r.page < FIXED || !g_pages[r.page].noun.empty() || std::find(pages.begin(), pages.end(), r.page) != pages.end()) continue;
            pages.push_back(r.page), path.push_back(path[i].empty() ? r.label : path[i] + " > " + r.label);
        }
    return out;
}
void rebuildSearch() {
    static std::vector<Entry> now;  // of the search that is open
    static int of = -1;
    auto& p = g_pages[SEARCH];
    p.rows.clear(), p.cursor = p.top = 0;
    const std::string noun = g_pages[g_scope].noun;
    p.title = noun.empty() ? "Search options" : "Search " + noun;
    std::vector<std::string> words;
    std::string w;
    for (char c : lower(g_query) + " ")
        if (c == ' ') { if (!w.empty()) words.push_back(w); w.clear(); }
        else w += c;
    if (words.empty()) {
        of = -1;
        return p.rows.push_back(noun.empty() ? text("Type to search", "Options and pages. Vehicles, places, items and other long lists have a search of their own inside.")
                                             : text("Type to search", "Only " + noun + ". Search in the main menu finds options."));
    }
    if (of != g_scope) now = indexOf(g_scope), of = g_scope;
    struct Hit { int score; size_t length; const Row* row; };
    std::vector<Hit> hits;
    const std::string whole = lower(g_query);
    auto starts = [](const std::string& s, const std::string& x) {  // X begins one of S's words
        for (size_t f = s.find(x); f != std::string::npos; f = s.find(x, f + 1)) if (!f || !isalnum(uint8_t(s[f - 1]))) return true;
        return false;
    };
    for (const Entry& e : now) {
        if (!std::all_of(words.begin(), words.end(), [&](const std::string& x) { return e.all.find(x) != std::string::npos; })) continue;
        const bool inLabel = std::all_of(words.begin(), words.end(), [&](const std::string& x) { return e.label.find(x) != std::string::npos; });
        const bool begin = std::all_of(words.begin(), words.end(), [&](const std::string& x) { return starts(e.label, x); });
        const int score = e.label == whole ? 0 : !e.label.compare(0, whole.size(), whole) ? 2 : begin ? 4 : inLabel ? 6 : std::all_of(words.begin(), words.end(), [&](const std::string& x) { return starts(e.all, x); }) ? 8 : 10;
        hits.push_back({score + e.rank, e.label.size(), &e.row});
    }
    std::stable_sort(hits.begin(), hits.end(), [](auto& a, auto& b) { return a.score != b.score ? a.score < b.score : g_scope != MAIN && a.length < b.length; });
    // With good matches there, the ones that only mention the word somewhere are left out.
    if (!hits.empty() && hits[0].score < 8) while (hits.back().score >= 10) hits.pop_back();
    if (hits.size() > 40) hits.resize(40);
    for (auto& h : hits) p.rows.push_back(*h.row);
    if (noun.empty() && whole.size() > 1) {  // what the lists hold: one row each, that goes on searching there
        for (int i = FIXED; i < int(g_pages.size()); i++) {
            const std::string& n = g_pages[size_t(i)].noun;
            if (n.empty()) continue;
            int found = 0;
            for (const Entry& e : indexOf(i)) found += std::all_of(words.begin(), words.end(), [&](const std::string& x) { return starts(e.label, x); });
            if (!found) continue;
            Row r = into("In " + n, "Searches only the " + n + ".", [i] { g_scope = i, rebuildSearch(); });
            r.value = [found] { return fmt("%d found", found); };
            p.rows.push_back(std::move(r));
        }
    }
    if (p.rows.empty()) p.rows.push_back(text("Nothing found", noun.empty() ? "" : "Only " + noun + ". Search in the main menu finds options."));
}

void openPage(int page) {
    if (page == SEARCH) g_query.clear(), rebuildSearch();
    if (page == OWNED) rebuildOwned();
    if (page == SHOP) openShop();
    if (page == SHOPGROUP) rebuildShopGroup();
    if (page == SHOPSLOT) rebuildShopSlot();
    if (page == GUN) openGun();
    if (page == GUNREGION) rebuildGunRegion();
    if (page == GUNSLOT) rebuildGunSlot();
    if (page == FAVS) rebuildFavs();
    if (page == SPOTS) rebuildSpots();
    if (page == GARAGE) rebuildCars();
    if (page == LOADOUTS) rebuildLoadouts();
    if (page == OUTFITS) rebuildOutfits();
    if (page == NEARBY) rebuildNear();
    g_stack.push_back(page);
}
void openSearch(int scope) {
    g_scope = scope;
    if (g_stack.back() == SEARCH) g_query.clear(), rebuildSearch();
    else openPage(SEARCH);
}
int scopeHere() {  // the nearest list above that has its own search, or the main one
    for (size_t i = g_stack.size(); i-- > 0;) if (!g_pages[g_stack[i]].noun.empty()) return g_stack[i];
    return MAIN;
}
void resetAll();

void build() {
    for (const char* t : {"Marlin", "Search", "Favourites", "Saved spots", "Garage", "Loadouts", "Outfits", "Nearest places", "My vehicles", "Mod shop", "", "", "Attachments", "", ""}) addPage(t, {});
    std::vector<std::string> hours, stars{"1", "2", "3", "4", "5"}, accents, weather;
    for (int h = 0; h < 24; h++) hours.push_back(fmt("%02d:00", h));
    for (auto& a : kAccents) accents.push_back(a.name);
    for (auto& w : kWeather) weather.push_back(w.label);
    static int stars_ = 0;
    changingPages();
    const int money = moneyPage(), reputation = standingPage();
    const int player = addPage("Player", {
        toggle("God mode", "", &S.god, [](bool on) { if (!on) ENTITY::SET_ENTITY_INVINCIBLE(me(), FALSE), ENTITY::SET_ENTITY_CAN_BE_DAMAGED(me(), TRUE); }),
        action("Heal", "Health and all needs to full.", heal),
        link("Money", money, "Any amount, wallet and bank."),
        link("Reputation", reputation, "Jason's and Lucia's profile, from Professional to Irredeemable, and their relationship."),
        head("Police and people"),
        toggle("Never wanted", "", &S.neverWanted, neverWanted),
        action("Clear wanted level", "", [] { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me()); say("Wanted level cleared"); }),
        choice("Set wanted level", "Enter applies it.", &stars_, stars, nullptr, false),
        toggle("Police ignore you", "", &S.copsIgnore, [](bool on) { if (!on) PLAYER::SET_POLICE_IGNORE_PLAYER(me(), FALSE); }),
        toggle("Everyone ignores you", "", &S.everyoneIgnores, [](bool on) { if (!on) PLAYER::SET_EVERYONE_IGNORE_PLAYER(me(), FALSE); }),
        head("Body and movement"),
        choice("Health regeneration", "The game gives none back by itself.", &S.regen, {"Normal", "Slow", "Fast"}),
        toggle("Noclip", "WASD to move, Space and Ctrl for up and down, Shift is faster.", &S.noclip, nullptr, false),
        choice("Noclip speed", "The free camera flies at it too.", &S.flySpeed, nums(kFlySpeeds, "%.0f m/s")),
        choice("Run speed", "", &S.run, nums(kSpeeds, "x%.2f", "Normal"), [](int i) { if (!i) PED::SET_PED_MOVE_RATE_OVERRIDE(me(), 1.f); }),
        toggle("Super jump", "", &S.superJump),
        toggle("Unlimited stamina", "", &S.stamina),
        toggle("Unlimited focus", "", &S.focus),
        toggle("No ragdoll", "", &S.noRagdoll, [](bool on) { if (!on) PED::SET_PED_CAN_RAGDOLL(me(), TRUE); }),
        toggle("Invisible", "", &S.invisible, [](bool on) { if (!on) ENTITY::SET_ENTITY_VISIBLE(me(), TRUE); }),
    });
    for (Row& r : g_pages[player].rows)
        if (r.at == &stars_) r.act = [] {
            PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me());
            if (S.neverWanted) return say("Never wanted is on");
            PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me(), stars_ + 1);
            say(fmt("Wanted level %d", stars_ + 1));
        };
    const int speedo = speedPage();
    const int spawn = vehiclePages(), looks = looksPage();
    const int drive = addPage("Auto drive", {
        job("To the waypoint", "The game drives for you.", [] { autoDrive(1); }),
        job("Around", "Wherever the road goes.", [] { autoDrive(2); }),
        job("Take over", "", [] { autoDrive(0); }),
        choice("Drive at", "", &S.driveSpeed, {"45 km/h", "70 km/h", "110 km/h", "160 km/h"}),
    });
    auto withCar = [](std::function<void(Vehicle)> f) { return [f] { Vehicle v; if (needVehicle(&v)) f(v); }; };
    const int extras = addPage("Doors, lights and more", {
        valued(action("License plate", "Up to 8 letters and digits, for vehicles you spawn from now on. Empty: the game's own.", [] {
            typeIn("License plate", "Up to 8 letters and digits, then Enter.", g_plate, 8, [](const std::string& t) {
                std::string p;
                for (char c : t) if (isalnum(uint8_t(c)) || c == ' ') p += char(toupper(uint8_t(c)));
                g_plate = clean(p), touch();
            });
        }), [] { return g_plate.empty() ? std::string("Default") : g_plate; }),
        action("Open all doors", "", withCar([](Vehicle v) { for (int d = 0; d < 6; d++) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, d, FALSE, FALSE); })),
        action("Close all doors", "", withCar([](Vehicle v) { VEHICLE::SET_VEHICLE_DOORS_SHUT(v, FALSE); })),
        action("Lock doors", "", withCar([](Vehicle v) { VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 2), say("Locked"); })),
        action("Unlock doors", "", withCar([](Vehicle v) { VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1), say("Unlocked"); })),
        action("Siren on", "On vehicles that have one.", withCar([](Vehicle v) { VEHICLE::_0x1B9107B9A2DDFF65(v, TRUE), VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(v, FALSE); })),
        action("Siren off", "", withCar([](Vehicle v) { VEHICLE::_0x1B9107B9A2DDFF65(v, FALSE); })),
        action("Next radio track", "", [] { AUDIO::SKIP_RADIO_FORWARD(); }),
        action("Blow it up", "The vehicle you are in.", withCar([](Vehicle v) { VEHICLE::EXPLODE_VEHICLE(v, TRUE, FALSE, Entity{}); })),
        action("Remove this vehicle", "The one you are in.", withCar([](Vehicle v) { removeEntity(v); })),
    });
    const int vehicle = addPage("Vehicle", {
        link("Spawn vehicle", spawn),
        toggle("Drive it right away", "Puts you in the driver's seat of what you spawn.", &S.enter),
        toggle("Replace the last one", "A new vehicle takes the place of the last one you spawned.", &S.replace),
        toggle("No trackers", "What you spawn comes without one, so nobody can follow it.", &S.noTrackers),
        action("Remove spawned vehicles", "All but the one you are in.", removeMine),
        head("The one you are in"),
        action("Repair and clean", "", repair),
        action("Remove the tracker", "", [] { Vehicle v; if (needVehicle(&v)) untrack(v, true); }),
        toggle("Indestructible", "Whatever you drive, for as long as you are in it.", &S.vehGod, [](bool on) { if (!on) {
            Vehicle v = myVehicle();
            if (v.valid()) ENTITY::SET_ENTITY_INVINCIBLE(v, FALSE), VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(v, TRUE), VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(v, TRUE);
        } }),
        choice("Engine power", "", &S.power, nums(kPower, "x%.0f", "Normal"), [](int i) {
            Vehicle v = myVehicle();
            if (!i && v.valid()) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.f);
        }),
        toggle("Seatbelt", "You can't be thrown off or out.", &S.seatbelt, [](bool on) { if (!on) PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(me(), 0); }),
        toggle("Fly", "W flies where you look, S backs up, Space and Ctrl go up and down.", &S.vehFly, [](bool on) {
            Vehicle v = myVehicle();
            if (!on && v.valid()) VEHICLE::SET_VEHICLE_GRAVITY(v, TRUE);
        }, false),
        action("Boost", "A push forward. Good on a hotkey.", [] { boost(15.f, 0); }),
        action("Jump", "Hops over what is in the way. Good on a hotkey.", [] { boost(0, 9.f); }),
        action("Flip upright", "", [] {
            Vehicle v;
            if (needVehicle(&v)) ENTITY::SET_ENTITY_ROTATION(v, vec(0, 0, ENTITY::GET_ENTITY_ROTATION(v, 2).z), 2, TRUE);
        }),
        action("Enter nearest vehicle", "Within 50 m.", [] {
            Vehicle v = VEHICLE::GET_CLOSEST_VEHICLE(ENTITY::GET_ENTITY_COORDS(me(), FALSE), 50.f, 0, 70);
            if (v.valid()) PED::SET_PED_INTO_VEHICLE(me(), v, -1);
            else say("No vehicle within 50 m");
        }),
        link("Paint and wheels", looks),
        link("Mod shop", SHOP, "Every part the game has for the vehicle you are in."),
        head("Your vehicles"),
        link("Garage", GARAGE, "Vehicles you saved, with every part."),
        action("Call my vehicle", "ScooterBros brings the one you had last. No phone needed. Good on a hotkey.", [] { later(callMine); }),
        link("My vehicles", OWNED, "All that ScooterBros has. Pick which one comes to you."),
        head("Driving"),
        link("Gearbox", gearboxPage()),
        link("Speedometer", speedo, "The gauges of each car, and the small one on the map."),
        link("Auto drive", drive),
        link("Doors, lights and more", extras),
    });
    const int give = weaponPages(), items = itemsPage();
    const int weapons = addPage("Weapons", {
        job("Give all weapons", "Everything but tools and sports gear.", [] { giveGroup(0, std::size(kWeapons), true); }),
        link("Give weapon", give),
        link("Attachments", GUN, "Parts and finishes for the weapon in your hands."),
        action("Refill ammo", "", refillAmmo),
        link("Loadouts", LOADOUTS, "Sets of weapons you saved."),
        link("Items", items, "Food, tools, collectibles and more."),
        head("Shooting"),
        toggle("Infinite ammo", "No reloading either.", &S.ammo, [](bool on) { if (!on) WEAPON::SET_PED_INFINITE_AMMO_CLIP(me(), FALSE); }),
        toggle("One-shot kills", "", &S.oneShot),
        toggle("Explosive bullets", "", &S.explosive),
        choice("Shots also", "What a shot does to what you aim at.", &S.gun, {"Nothing more", "Push", "Lift", "Freeze", "Set on fire", "Delete", "Take you there"}, nullptr, false),
    });
    const int places = placePages();
    const int teleport = addPage("Teleport", {
        job("To the waypoint", "Set one on the map first.", [] {
            if (!HUD::IS_WAYPOINT_ACTIVE()) return say("No waypoint set");
            Vector3 w = MAP::_GET_WAYPOINT_COORDS();
            w.z = 0;
            goTo(w, "At the waypoint");
        }),
        job("Back to where I was", "Undoes the last teleport.", [] {
            if (g_back.empty()) return say("Nowhere to go back to");
            const Vector3 b = g_back.back();
            g_back.pop_back();
            goTo(b, "Back", false);
        }),
        link("Saved spots", SPOTS),
        action("To coordinates", "", [] {
            const Vector3 p = at(mover());
            typeIn("To coordinates", fmt("X Y, or X Y Z, then Enter. You are at %.0f %.0f %.0f.", p.x, p.y, p.z), "", 32, [](const std::string& t) {
                Vector3 to;
                std::string c = t;
                std::replace(c.begin(), c.end(), ',', ' ');
                if (sscanf(c.c_str(), "%f %f %f", &to.x, &to.y, &to.z) < 2 || std::fabs(to.x) > 20000 || std::fabs(to.y) > 20000) return say("Type two or three numbers");
                later([to] { goTo(to, "There you are"); });
            });
        }),
        job("To the other lead", "Jason or Lucia, whoever you are not.", [] {
            const Ped o = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
            const Vector3 p = exists(o) ? at(o) : vec(0, 0, -999);
            if (p.z < -100 || p.z > 3000) return say("The other lead isn't around right now");
            goTo(ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(o, vec(0, -2.5f, 0)), "There they are");
        }),
        link("Nearest places", NEARBY),
        link("Places", places, fmt("%d places. Search finds them by name.", int(std::size(kPlace)))),
    });
    const int more = moreWeather();
    const int world = addPage("World", {
        choice("Time", "", &S.hour, hours, [](int h) { CLOCK::SET_CLOCK_TIME(h, 0, 0, FALSE); }, false),
        toggle("Freeze time of day", "", &S.freezeClock, [](bool on) { CLOCK::PAUSE_CLOCK(on, FALSE); }, false),
        head("Weather"),
        choice("Weather", "Stays until you choose Game default.", &S.weather, weather, [](int) { g_moreWeather = nullptr; setWeather(); }),
        link("More weather", more),
        choice("Rain", "", &S.rain, {"As it is", "None", "Light", "Heavy"}, [](int i) { static const float k[] = {-1.f, 0.f, 0.35f, 1.f}; MISC::SET_RAIN(k[i]); }, false),
        choice("Wind", "", &S.wind, {"As it is", "None", "Breeze", "Strong"}, [](int i) { static const float k[] = {-1.f, 0.f, 5.f, 12.f}; MISC::SET_WIND_SPEED(k[i]); }, false),
        action("Lightning", "", [] { MISC::FORCE_LIGHTNING_FLASH(); }),
        head("Streets and rules"),
        choice("Game speed", "", &S.slow, nums(kSlow, "x%.2f", "Normal"), nullptr, false),
        choice("Traffic", "", &S.traffic, nums(kDensity, "x%.2f", "Normal")),
        choice("Pedestrians", "", &S.peds, nums(kDensity, "x%.2f", "Normal")),
        choice("Gravity", "", &S.gravity, {"Normal", "Low", "Very low", "None"}, [](int i) { MISC::SET_GRAVITY_LEVEL(i); }, false),
        toggle("No random police", "", &S.noCops, [](bool on) { if (!on) PED::SET_CREATE_RANDOM_COPS(TRUE); }),
        action("Reveal the map", "Clears the fog for good: it can't be undone. Press twice.", [] {
            static ULONGLONG asked = 0;
            const ULONGLONG now = GetTickCount64();
            if (now - asked > 4000) return asked = now, say("Press again to clear the fog from the whole map for good");
            asked = 0, later(revealMap);
        }),
        action("Clear the area", "50 m around you.", [] { MISC::CLEAR_AREA(ENTITY::GET_ENTITY_COORDS(me(), FALSE), 50.f, 0); say("Area cleared"); }),
    });
    const int characters = charactersPage(), objects = objectsPage(), sandbox = sandboxPage(), view = viewPage();
    const int controls = addPage("Controls", {
        text("Move", "Arrow keys or numpad 8 and 2. On a pad, the d-pad."),
        text("Change a value", "Left and Right, or numpad 4 and 6."),
        text("Select", "Enter or numpad 5. On a pad, A."),
        text("Back", "Backspace or numpad 0. Esc closes the menu. On a pad, B."),
        text("Search", "Tab. Inside vehicles, places, items and other lists it searches only that list; elsewhere the options."),
        text("Favourite", "Y keeps the selected row under Favourites."),
        text("Hotkey", "H, then a key: that key works the row while the menu is closed. H, then Backspace takes it away."),
        text("Your own lists", "R renames and Delete removes a saved spot, vehicle, loadout or outfit."),
        text("Open on a pad", "RB and d-pad Left together."),
    });
    const int settings = addPage("Settings", {
        action("Menu key", "Enter, then press the key you want.", [] { g_bindMenu = true; ask("Press a key. Esc cancels."); }),
        choice("Accent", "", &S.accent, accents),
        choice("Side", "", &S.side, {"Left", "Right"}),
        choice("Size", "", &S.scale, {"80%", "90%", "100%", "115%", "130%"}),
        toggle("Pictures", "Shows the vehicle or weapon beside the menu.", &S.pictures),
        toggle("Remember switches", "Starts the game with what you left on.", &S.remember),
        action("Turn everything off", "Every switch back to normal.", resetAll),
        link("Controls", controls),
    });
    g_pages[MAIN].rows = {into("Search", "Finds options and pages. Tab opens it too. Long lists have their own search inside.", [] { openSearch(MAIN); }), link("Favourites", FAVS, "Press Y on any row to add it."),
                          link("Player", player), link("Characters", characters), link("Vehicle", vehicle), link("Weapons", weapons),
                          link("Teleport", teleport), link("World", world), link("Objects", objects), link("Sandbox", sandbox),
                          link("Camera and overlays", view), link("Settings", settings)};
}

#include "addons.h"

// ---- using a row -----------------------------------------------------------------------------------------------
void flip(const Row& r, bool on) {
    if (*r.on == on) return;
    *r.on = on;
    if (r.toggled) r.toggled(on);
    if (r.keep) touch();
}
void step(const Row& r, int by) {
    if (r.kind == TOGGLE) return flip(r, by > 0);
    if (r.stepped) return r.stepped(by);
    if (r.kind != CHOICE) return;
    const int n = int(r.opts.size());
    *r.at = ((*r.at + by) % n + n) % n;
    if (r.picked) r.picked(*r.at);
    if (r.keep) touch();
}
void use(Row r) {  // a copy: an action may rebuild the page its row is on
    switch (r.kind) {
    case ACTION: if (r.act) r.act(); break;
    case TOGGLE: flip(r, !*r.on); break;
    case CHOICE: if (r.act) r.act(); else if (r.picked) r.picked(*r.at); else step(r, 1); break;
    case LINK: if (r.act) r.act(); else openPage(r.page); break;
    case TEXT: case SECTION: break;
    }
}
void resetAll() {
    for (size_t i = FIXED; i < g_pages.size(); i++)
        for (Row& r : g_pages[i].rows) {
            if (r.kind == TOGGLE && r.on != &S.enter && r.on != &S.replace && r.on != &S.noTrackers && r.on != &S.pictures && r.on != &S.remember && r.on != &S.guardGod && r.on != &S.limit) flip(r, false);
            for (int* c : {&S.run, &S.power, &S.weather, &S.slow, &S.traffic, &S.peds, &S.gravity, &S.regen, &S.gun, &S.rain, &S.wind, &S.manual})
                if (r.kind == CHOICE && r.at == c && *c) { *c = 0; if (r.picked) r.picked(0); }
        }
    if (g_moreWeather) g_moreWeather = nullptr, setWeather();
    touch();
    say("Everything is off");
}

// ---- settings file ---------------------------------------------------------------------------------------------
std::wstring iniPath() {
    wchar_t p[MAX_PATH * 2] = L"";
    GetModuleFileNameW(g_module, p, DWORD(std::size(p)));
    std::wstring s = p;
    return s.substr(0, s.find_last_of(L"\\/") + 1) + L"Marlin.ini";
}
void save() {
    std::string t = "; Marlin's settings. Safe to edit while the game is closed.\n";
    t += fmt("menu_key=%d\n", g_menuKey);
    for (size_t i = FIXED; i < g_pages.size(); i++)
        for (const Row& r : g_pages[i].rows) {
            if (!r.keep) continue;
            if (r.kind == TOGGLE) t += "set=" + r.id + "|" + (*r.on ? "1" : "0") + "\n";
            if (r.kind == CHOICE) t += "set=" + r.id + "|" + std::to_string(*r.at) + "\n";
        }
    for (auto& f : g_favs) t += "favourite=" + f + "\n";
    for (auto& [k, id] : g_hotkeys) t += "hotkey=" + std::to_string(k) + "|" + id + "\n";
    t += fmt("amount=%lld\n", (long long)g_amount);
    if (!g_plate.empty()) t += "plate=" + g_plate + "\n";
    if (g_moreWeather) t += std::string("weather=") + g_moreWeather + "\n";
    auto list = [](const std::vector<uint32_t>& v) { std::string o; for (uint32_t x : v) o += fmt("%s%x", o.empty() ? "" : ",", x); return o; };
    for (auto& c : g_cars) t += "car=" + c.name + fmt("|%llx|", (unsigned long long)c.key) + list(c.parts) + "\n";
    for (auto& o : g_owned) t += "owned=" + o.name + fmt("|%llx|%x|", (unsigned long long)o.key, o.serial) + list(o.parts) + "\n";
    if (g_lastOwned) t += fmt("last_owned=%x\n", g_lastOwned);
    t += fmt("call_at_once=%d\n", S.callAtOnce);
    t += fmt("speedometer=%d|%d\ngauges=%d|%d\n", g_nudge[0], g_nudge[1], g_dashMove[0], g_dashMove[1]);
    for (auto& l : g_loadouts) t += "loadout=" + l.name + "|" + list(l.guns) + "\n";
    for (auto& s : g_spots) t += "spot=" + s.name + fmt("|%.2f|%.2f|%.2f\n", s.x, s.y, s.z);
    const std::wstring path = iniPath(), tmp = path + L".tmp";
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    const bool ok = f && fwrite(t.data(), 1, t.size(), f) == t.size();
    if (f && fclose(f) == 0 && ok) MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
    else logf("Marlin.ini could not be written");
}
void load() {
    FILE* f = _wfopen(iniPath().c_str(), L"rb");
    if (!f) return;
    std::string t;
    char b[4096];
    for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) t.append(b, n);
    fclose(f);
    std::map<std::string, int> set;
    std::string more;
    auto hexes = [](const std::string& s) {
        std::vector<uint32_t> o;
        for (const char* p = s.c_str(); *p;) {
            char* e;
            const unsigned long x = strtoul(p, &e, 16);
            if (e == p) break;
            if (x) o.push_back(uint32_t(x));
            p = *e == ',' ? e + 1 : e;
        }
        return o;
    };
    for (size_t a = 0; a < t.size();) {
        size_t e = std::min(t.find('\n', a), t.size());
        std::string l = t.substr(a, e - a);
        a = e + 1;
        if (!l.empty() && l.back() == '\r') l.pop_back();
        const size_t q = l.find('=');
        if (l.empty() || l[0] == ';' || q == std::string::npos) continue;
        const std::string k = l.substr(0, q), v = l.substr(q + 1);
        const size_t bar = v.rfind('|');
        if (k == "menu_key") g_menuKey = std::clamp(atoi(v.c_str()), 0, 254);
        else if (k == "set" && bar != std::string::npos) set[v.substr(0, bar)] = atoi(v.c_str() + bar + 1);
        else if (k == "favourite") g_favs.push_back(v);
        else if (k == "hotkey" && v.find('|') != std::string::npos) {
            const int vk = atoi(v.c_str());
            if (vk > 7 && vk < 255) g_hotkeys[vk] = v.substr(v.find('|') + 1);
        } else if (k == "amount") g_amount = std::clamp<int64_t>(atoll(v.c_str()), 0, 999999999);
        else if (k == "plate") g_plate = clean(v).substr(0, 8);
        else if (k == "weather") more = v;
        else if (k == "car" && v.find('|') < bar) {
            const size_t first = v.find('|');
            g_cars.push_back({v.substr(0, first), strtoull(v.c_str() + first + 1, nullptr, 16), hexes(v.substr(bar + 1))});
        } else if (k == "owned" && v.find('|') < bar) {
            Owned o;
            o.name = v.substr(0, v.find('|')), o.parts = hexes(v.substr(bar + 1));
            unsigned long long key = 0;
            if (sscanf(v.c_str() + o.name.size(), "|%llx|%x", &key, &o.serial) == 2 && key && o.serial) o.key = key, g_owned.push_back(std::move(o));
        } else if (k == "last_owned") g_lastOwned = uint32_t(strtoul(v.c_str(), nullptr, 16));
        else if (k == "call_at_once") S.callAtOnce = atoi(v.c_str()) != 0;
        else if (k == "gauges") sscanf(v.c_str(), "%d|%d", &g_dashMove[0], &g_dashMove[1]);
        else if (k == "speedometer") sscanf(v.c_str(), "%d|%d", &g_nudge[0], &g_nudge[1]);
        else if (k == "loadout" && bar != std::string::npos) g_loadouts.push_back({v.substr(0, bar), hexes(v.substr(bar + 1))});
        else if (k == "spot" && v.find('|') != std::string::npos) {
            Spot s;
            s.name = v.substr(0, v.find('|'));
            if (sscanf(v.c_str() + s.name.size(), "|%f|%f|%f", &s.x, &s.y, &s.z) == 3) g_spots.push_back(s);
        }
    }
    if (const auto u = set.find("Camera and overlays/Speed unit"); u != set.end()) set.insert({"Speedometer/Speed unit", u->second});  // where it was in 1.1
    const auto rem = set.find("Settings/Remember switches");
    const bool remember = rem == set.end() || rem->second;
    if (remember) for (auto& w : kWeatherTypes) if (more == w.name) g_moreWeather = w.name;
    for (size_t i = FIXED; i < g_pages.size(); i++)
        for (Row& r : g_pages[i].rows) {
            const auto it = r.keep ? set.find(r.id) : set.end();
            if (it == set.end()) continue;
            // Preferences always come back; what changes the game only with Remember switches on.
            const bool pref = !r.id.compare(0, 9, "Settings/") || r.on == &S.enter || r.on == &S.replace || r.on == &S.noTrackers || r.at == &S.flySpeed || r.on == &S.guardGod || r.at == &S.guardCount || r.at == &S.guardGun ||
                              r.at == &S.itemCount || r.at == &S.reach || r.at == &S.driveSpeed || r.at == &S.mph || r.on == &S.speedo || r.on == &S.limit || r.at == &S.stopGear || r.at == &S.speedAt || r.at == &S.speedLook || r.at == &S.mapSize ||
                              r.at == &S.speedShow || r.at == &S.dashAt || r.at == &S.dashLook || r.at == &S.dashSize || r.at == &S.speedSize || r.at == &S.shiftTime || r.at == &S.padShift;
            if (!pref && !remember) continue;
            if (r.kind == TOGGLE) { *r.on = it->second != 0; if (*r.on && r.toggled) r.toggled(true); }
            if (r.kind == CHOICE && it->second >= 0 && it->second < int(r.opts.size())) *r.at = it->second;
        }
}

// ---- keys ------------------------------------------------------------------------------------------------------
// ViceHook looks at the keyboard once a frame, so a tap shorter than a stutter is lost. This thread looks every few
// milliseconds and queues presses. It asks Windows below ViceHook's own hook, which hides the keys the menu blocks.
std::atomic<bool> g_stop{false};
std::atomic<bool> g_watch[256], g_held[256], g_ours[256];
std::mutex g_keyLock;
std::deque<int> g_keys;
HANDLE g_thread = nullptr;
void pushKey(int vk) {
    std::lock_guard<std::mutex> l(g_keyLock);
    if (g_keys.size() < 128) g_keys.push_back(vk);
}
bool gameInFront() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}
DWORD WINAPI keyThread(void*) {
    bool seen[256] = {}, was[256] = {};
    while (!g_stop) {
        const bool front = gameInFront(), all = g_all;
        for (int vk = 8; vk < 255; vk++) {
            if (vk >= VK_GAMEPAD_A && vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT) continue;
            if (!front || (!all && !g_watch[vk])) { seen[vk] = false; g_held[vk] = false; continue; }
            const bool down = g_raw(vk) < 0;
            // Hidden from the game by someone else (ViceHook's console, another menu's text box): not meant for us.
            const bool taken = down && !was[vk] && !g_ours[vk] && !all && !g_camKeys && GetAsyncKeyState(vk) >= 0;
            if (seen[vk] && down && !was[vk] && !taken) pushKey(vk);
            was[vk] = down, seen[vk] = true, g_held[vk] = down;
        }
        Sleep(4);
    }
    return 0;
}
void onKey(DWORD vk, WORD, BYTE, BOOL, BOOL, BOOL was, BOOL up) {  // without the thread: ViceHook's own key reports
    if (vk < 8 || vk > 254 || (vk >= VK_GAMEPAD_A && vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT)) return;
    if (!up && !was) pushKey(int(vk));
    g_held[vk] = !up;
}
void startKeys() {
#ifndef MARLIN_SIM
    if (HMODULE u = LoadLibraryW(L"win32u.dll")) g_raw = reinterpret_cast<KeyFn>(GetProcAddress(u, "NtUserGetAsyncKeyState"));
    if (g_raw) g_thread = CreateThread(nullptr, 0, keyThread, nullptr, 0, nullptr);
#endif
    if (!g_thread) keyboardHandlerRegister(onKey);
    logf(g_thread ? "keys: own thread" : "keys: through ViceHook");
}

enum Nav { NONE, UP, DOWN, LEFT, RIGHT, OK, BACK };
Nav navOf(int vk, bool typing) {
    switch (vk) {
    case VK_UP: return UP;
    case VK_DOWN: return DOWN;
    case VK_LEFT: return LEFT;
    case VK_RIGHT: return RIGHT;
    case VK_RETURN: return OK;
    case VK_BACK: return typing ? NONE : BACK;
    }
    if (typing) return NONE;
    switch (vk) {
    case VK_NUMPAD8: return UP;
    case VK_NUMPAD2: return DOWN;
    case VK_NUMPAD4: return LEFT;
    case VK_NUMPAD6: return RIGHT;
    case VK_NUMPAD5: case VK_CLEAR: return OK;
    case VK_NUMPAD0: return BACK;
    }
    return NONE;
}
const int kMenuKeys[] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_BACK, VK_NUMPAD8, VK_NUMPAD2, VK_NUMPAD4, VK_NUMPAD6,
                         VK_NUMPAD5, VK_CLEAR, VK_NUMPAD0, VK_ESCAPE, VK_TAB, VK_DELETE, 'Y', 'H', 'R'};
bool ownList(int p) { return p == SPOTS || p == GARAGE || p == LOADOUTS || p == OUTFITS || p == OWNED; }
bool onSearch() { return !g_stack.empty() && g_stack.back() == SEARCH; }
Page& page() { return g_pages[g_stack.back()]; }

void closeMenu() { g_open = false, g_input.on = false, g_bindMenu = false, g_bindRow.clear(), g_statusUntil = 0; }
void openMenu() {
    if (g_stack.empty()) g_stack.push_back(MAIN);
    if (g_stack.back() == SEARCH && g_stack.size() > 1) g_stack.pop_back();  // a search starts afresh
    if (g_stack.back() == FAVS) rebuildFavs();
    if (g_stack.back() == NEARBY) rebuildNear();
    g_open = true;
}
void move(int by) {
    Page& p = page();
    const int n = int(p.rows.size());
    if (!n) return;
    int tries = n;
    do p.cursor = ((p.cursor + by) % n + n) % n; while (p.rows[size_t(p.cursor)].kind == SECTION && --tries);
}
void nav(Nav n) {
    Page& p = page();
    Row* r = p.rows.empty() ? nullptr : &p.rows[std::clamp(p.cursor, 0, int(p.rows.size()) - 1)];
    if (n != NONE && !g_busy) g_statusUntil = 0;
    switch (n) {
    case UP: move(-1); break;
    case DOWN: move(1); break;
    case LEFT: if (r) step(*r, -1); break;
    case RIGHT: if (r) step(*r, 1); break;
    case OK: if (r) use(*r); break;
    case BACK: if (g_stack.size() > 1) g_stack.pop_back(); else closeMenu(); break;
    case NONE: break;
    }
}
bool bindable(int vk) {
    for (int k : kMenuKeys)
        if (k == vk && k != 'Y' && k != 'H' && k != 'R') return false;
    return vk != getHookKey(VH_KEY_CONSOLE) && vk != getHookKey(VH_KEY_RELOAD) && vk != VK_SHIFT && vk != VK_CONTROL && vk != VK_MENU &&
           vk != VK_LSHIFT && vk != VK_RSHIFT && vk != VK_LCONTROL && vk != VK_RCONTROL && vk != VK_LMENU && vk != VK_RMENU &&
           !(vk >= VK_F5 && vk <= VK_F10);  // VODKA's own
}
void bindKey(int vk) {
    if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || (vk >= VK_LSHIFT && vk <= VK_RMENU)) return;
    const std::string id = g_bindRow;
    const bool menu = g_bindMenu;
    g_bindMenu = false, g_bindRow.clear();
    if (vk == VK_ESCAPE) { g_statusUntil = 0; return; }
    if (!menu && vk == VK_BACK) {
        if (const int old = hotkeyOf(id)) g_hotkeys.erase(old), touch();
        return say("Hotkey removed");
    }
    if (!bindable(vk) || (!menu && vk == menuKey())) return say(keyName(vk) + " is already in use");
    if (menu) g_menuKey = vk, g_hotkeys.erase(vk), say("Menu key: " + keyName(vk));
    else {
        if (const int old = hotkeyOf(id)) g_hotkeys.erase(old);
        g_hotkeys[vk] = id;
        say("Hotkey: " + keyName(vk));
    }
    touch();
}
void hotkey(const std::string& id) {
    const Row* r = findRow(id);
    if (!r) return;
    use(*r);
    if (r->kind == TOGGLE) say(r->label + (*r->on ? " on" : " off"));
}
void inputKey(int vk) {
    if (vk == VK_ESCAPE || vk == menuKey()) return void(g_input.on = false);
    if (vk == VK_RETURN) {
        const Input i = g_input;
        g_input.on = false;
        return i.done(i.text);
    }
    if (vk == VK_BACK) {
        while (!g_input.text.empty() && (uint8_t(g_input.text.back()) & 0xC0) == 0x80) g_input.text.pop_back();
        if (!g_input.text.empty()) g_input.text.pop_back();
        return;
    }
    char t[16] = "";
    if (keyToText(DWORD(vk), t, sizeof t) > 0 && uint8_t(t[0]) >= 32 && g_input.text.size() + strlen(t) <= g_input.max) g_input.text += t;
}
template <class T> std::string* nameIn(std::vector<T>& v, int i) { return i >= 0 && i < int(v.size()) ? &v[size_t(i)].name : nullptr; }
std::string* listName(int page, int i) {
    return page == SPOTS ? nameIn(g_spots, i) : page == GARAGE ? nameIn(g_cars, i) : page == LOADOUTS ? nameIn(g_loadouts, i) : page == OWNED ? nameIn(g_owned, i) : nameIn(g_looks, i);
}
void rebuildList(int page) {
    if (page == SPOTS) rebuildSpots();
    if (page == GARAGE) rebuildCars();
    if (page == LOADOUTS) rebuildLoadouts();
    if (page == OUTFITS) rebuildOutfits();
    if (page == OWNED) rebuildOwned();
}
void keyPressed(int vk) {
    if (g_open && (g_bindMenu || !g_bindRow.empty())) return bindKey(vk);
    if (g_open && g_input.on) return inputKey(vk);
    if (vk == menuKey()) return g_open ? closeMenu() : openMenu();
    if (!g_open) {
        const auto h = g_hotkeys.find(vk);
        if (h != g_hotkeys.end()) hotkey(std::string(h->second));
        return;
    }
    if (vk == getHookKey(VH_KEY_CONSOLE) || vk == VK_ESCAPE) return closeMenu();
    const bool typing = onSearch();
    if (const Nav n = navOf(vk, typing)) return nav(n);
    if (typing) {
        if (vk == VK_TAB) return g_query.clear(), rebuildSearch();
        if (vk == VK_BACK) {
            if (g_query.empty()) return nav(BACK);
            do g_query.pop_back(); while (!g_query.empty() && (uint8_t(g_query.back()) & 0xC0) == 0xC0);
            return rebuildSearch();
        }
        char t[16] = "";
        const int len = keyToText(DWORD(vk), t, sizeof t);
        if (len > 0 && uint8_t(t[0]) >= 32 && g_query.size() < 40) g_query += t, rebuildSearch();
        return;
    }
    if (vk == VK_TAB) return openSearch(scopeHere());
    Page& p = page();
    if (p.rows.empty()) return;
    const Row r = p.rows[p.cursor];
    if (vk == 'Y' && !r.id.empty() && !ownList(g_stack.back())) {
        if (isFav(r.id)) g_favs.erase(std::remove(g_favs.begin(), g_favs.end(), r.id), g_favs.end());
        else g_favs.push_back(r.id);
        touch();
        say(isFav(r.id) ? "Added to Favourites" : "Removed from Favourites");
        if (g_stack.back() == FAVS) rebuildFavs();
    } else if (vk == 'H' && !r.id.empty() && !ownList(g_stack.back())) {
        g_bindRow = r.id;
        ask("Press a key for " + r.label + ". Backspace removes it, Esc cancels.");
    } else if (const int list = g_stack.back(), i = r.item; ownList(list) && listName(list, i)) {
        if (vk == VK_DELETE) {
            const std::string was = *listName(list, i);
            if (list == SPOTS) g_spots.erase(g_spots.begin() + i);
            if (list == GARAGE) g_cars.erase(g_cars.begin() + i);
            if (list == LOADOUTS) g_loadouts.erase(g_loadouts.begin() + i);
            if (list == OWNED) g_owned.erase(g_owned.begin() + i);
            if (list == OUTFITS) outfitRelease(g_looks[size_t(i)].id), g_looks.erase(g_looks.begin() + i);
            touch(), rebuildList(list), say(was + " removed");
        } else if (vk == 'R')
            typeIn("Rename", "Type a name, then Enter.", *listName(list, i), 28, [list, i](const std::string& t) {
                const std::string n = clean(t);
                if (n.empty() || !listName(list, i)) return;
                *listName(list, i) = n;
                touch(), rebuildList(list);
            });
    }
}

// Held directions repeat: after a pause, then faster the longer they are held.
struct Repeat {
    int what = 0;
    ULONGLONG since = 0, next = 0;
    bool due(int now_, ULONGLONG now) {
        if (now_ != what) { what = now_, since = now, next = now + 330; return false; }
        if (!what || now < next) return false;
        next = now + (now - since > 2200 ? 28 : now - since > 1000 ? 50 : 85);
        return true;
    }
} g_repKey, g_repPad;

WORD g_padWas = 0;
bool g_padHold = false;    // the d-pad, A and B stay ours until let go, also after the menu closed
bool g_keyHold = false;    // the same for the menu's keys
void pollInput() {
    const ULONGLONG now = GetTickCount64();
    std::deque<int> keys;
    {
        std::lock_guard<std::mutex> l(g_keyLock);
        keys.swap(g_keys);
    }
    for (int vk : keys) keyPressed(vk);
    if (g_open && !g_input.on) {
        int held = 0;
        for (int vk : kMenuKeys) {
            const Nav n = navOf(vk, onSearch());
            if (g_held[vk] && n >= UP && n <= RIGHT) held = vk;
        }
        const Page& p = page();
        const bool k = !p.rows.empty() && (p.rows[p.cursor].kind == CHOICE || p.rows[p.cursor].stepped);
        const Nav n = navOf(held, onSearch());
        if (g_repKey.due(held, now) && (n == UP || n == DOWN || k)) nav(n);
    }
    VhPad pad{};
    getPadState(&pad);
    const WORD b = pad.buttons, press = b & ~g_padWas;
    const WORD dir = WORD(GetModuleHandleW(L"Kerosene.asi") ? XINPUT_DOWN : XINPUT_LEFT);
    if (S.manual && S.padShift && !g_open) {  // the sticks' own buttons
        if (press & 0x80) g_shiftAsk++;
        if (press & 0x40) g_shiftAsk--;
    }
    if ((b & XINPUT_RB) && (press & dir)) g_open ? closeMenu() : openMenu();
    else if (g_open && g_input.on) { if (press & XINPUT_B) g_input.on = false; }
    else if (g_open) {
        const std::pair<int, Nav> map[] = {{XINPUT_UP, UP}, {XINPUT_DOWN, DOWN}, {XINPUT_LEFT, LEFT}, {XINPUT_RIGHT, RIGHT}, {XINPUT_A, OK}, {XINPUT_B, BACK}};
        int held = 0;
        Nav hn = NONE;
        for (auto& [bit, n] : map) {
            if (g_open && (press & bit)) nav(n);
            if (n <= RIGHT && (b & bit)) held = bit, hn = n;
        }
        if (g_open && g_repPad.due(held, now)) {
            const Page& p = page();
            const bool k = !p.rows.empty() && (p.rows[p.cursor].kind == CHOICE || p.rows[p.cursor].stepped);
            if (hn == UP || hn == DOWN || k) nav(hn);
        }
    }
    g_padWas = b;
    // What the game must not see.
    constexpr WORD navBits = XINPUT_UP | XINPUT_DOWN | XINPUT_LEFT | XINPUT_RIGHT | XINPUT_A | XINPUT_B;
    g_padHold = g_open || (g_padHold && (b & navBits));
    if (g_padHold) blockGameInput(VH_BLOCK_PAD_NAV);
    const bool typing = g_open && (onSearch() || g_input.on || g_bindMenu || !g_bindRow.empty());
    g_all = typing;
    bool any = false;
    for (int vk : kMenuKeys) any |= g_held[vk];
    g_keyHold = g_open || (g_keyHold && any);
    if (typing) blockGameInput(VH_BLOCK_KEYBOARD);
    bool ours[256] = {}, watch[256] = {};
    if (g_keyHold) for (int vk : kMenuKeys) ours[vk] = watch[vk] = vk != 'R' || (!g_stack.empty() && ownList(g_stack.back()));
    watch[menuKey()] = true;
    // Every key while the menu is open: what is typed right after choosing Amount, in the same stutter, must not be lost.
    if (g_open) for (int vk = 8; vk < 255; vk++) watch[vk] = true;
    for (auto& h : g_hotkeys) watch[h.first] = true;
    if (const int c = getHookKey(VH_KEY_CONSOLE); c > 0 && c < 256 && g_open) watch[c] = true;
    for (int vk = 0; vk < 256; vk++) {
        if (ours[vk]) blockGameKey(vk);
        g_ours[vk] = ours[vk], g_watch[vk] = watch[vk];
    }
}

// ---- drawing ---------------------------------------------------------------------------------------------------
#include "stall.h"
float g_w = 1920, g_h = 1080, g_k = 1, g_alpha = 0;
int g_font = 0;
void screenSize() {
    static ULONGLONG next = 0;
    if (GetTickCount64() < next) return;
    next = GetTickCount64() + 1000;
    struct Best { LONG w = 0, h = 0; } best;
    EnumWindows([](HWND hw, LPARAM l) -> BOOL {
        DWORD pid = 0;
        RECT r;
        GetWindowThreadProcessId(hw, &pid);
        if (pid != GetCurrentProcessId() || !IsWindowVisible(hw) || GetWindow(hw, GW_OWNER) || !GetClientRect(hw, &r)) return TRUE;
        Best& b = *reinterpret_cast<Best*>(l);
        if (int64_t(r.right) * r.bottom > int64_t(b.w) * b.h) b.w = r.right, b.h = r.bottom;
        return TRUE;
    }, reinterpret_cast<LPARAM>(&best));
    if (best.w > 200 && best.h > 200) g_w = float(best.w), g_h = float(best.h);
}
uint32_t rgba(uint32_t rgb, float a) { return rgb << 8 | uint32_t(std::clamp(a * g_alpha, 0.f, 1.f) * 255.f + 0.5f); }
// Everything below is in pixels of a 1080p screen, times the size setting.
void box(float x, float y, float w, float h, uint32_t c, float r = 0) {
    stall::note(x * g_k / g_w, y * g_k / g_h, w * g_k / g_w, h * g_k / g_h);
    if (r > 0) drawGradient(x * g_k / g_w, y * g_k / g_h, w * g_k / g_w, h * g_k / g_h, c, c, 0, r * g_k / g_h, 0);
    else drawRect(x * g_k / g_w, y * g_k / g_h, w * g_k / g_w, h * g_k / g_h, c);
}
float width(const std::string& s, float size, int font) { return getTextWidthFont(s.c_str(), size * g_k / g_h, font) * g_w / g_k; }
void write(const std::string& s, float x, float y, float size, uint32_t c, int align = 0, int font = 0) {
    const float about = 0.8f * size * float(s.size());  // wide enough for any text
    stall::note((x - (align == 2 ? about : align == 1 ? about / 2 : 0)) * g_k / g_w, y * g_k / g_h, about * g_k / g_w, size * 1.4f * g_k / g_h);
    drawTextFont(s.c_str(), x * g_k / g_w, y * g_k / g_h, size * g_k / g_h, c, align, font);
}
std::string cut(const std::string& s, float size, int font, float room) {
    if (width(s, size, font) <= room) return s;
    std::string t = s;
    while (!t.empty() && width(t + "\xE2\x80\xA6", size, font) > room) {
        while (!t.empty() && (uint8_t(t.back()) & 0xC0) == 0x80) t.pop_back();
        if (!t.empty()) t.pop_back();
    }
    while (!t.empty() && t.back() == ' ') t.pop_back();
    return t + "\xE2\x80\xA6";
}
std::vector<std::string> wrap(const std::string& s, float size, int font, float room) {
    std::vector<std::string> out;
    std::string line, word;
    for (char c : s + " ") {
        if (c != ' ') { word += c; continue; }
        const std::string t = line.empty() ? word : line + " " + word;
        if (!line.empty() && width(t, size, font) > room) out.push_back(line), line = word;
        else line = t;
        word.clear();
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

constexpr float W = 372, PAD = 18, HEAD = 56, ROW = 36, GAP = 8;
constexpr int SHOWN = 12;
constexpr uint32_t BG = 0x15171B, FG = 0xECEEF1, DIM = 0x9CA3AD;

void drawPicture(const Row& r, float x, float y) {
    static std::map<uint64_t, bool> missing;
    static uint64_t want = 0;
    static ULONGLONG since = 0;
    if (!S.pictures || !r.pic || missing.count(r.pic)) return;
    if (r.pic != want) want = r.pic, since = GetTickCount64();
    if (GetTickCount64() - since < 120) return;  // not for every row scrolled past
    const int id = createTexture(fmt("game-preview:%c/%016llx", r.picKind, (unsigned long long)r.pic).c_str());
    if (id == -1) missing[r.pic] = true;
    int w = 0, h = 0;
    if (id < 0) return;
    if (!getImageInfo(id, &w, &h, nullptr, nullptr) || w <= 0 || h <= 0) w = 16, h = 9;  // known once it was drawn
    const float iw = 300, ih = std::min(iw * h / w, 240.f), dw = ih * w / h;
    box(x, y, iw + 16, ih + 16, rgba(BG, 0.94f), 10);
    drawImage(id, (x + 8 + (iw - dw) / 2) * g_k / g_w, (y + 8) * g_k / g_h, dw * g_k / g_w, ih * g_k / g_h, g_alpha);
}

void draw() {
    static ULONGLONG last = 0;
    static float bar = 0;
    static int barPage = -1;
    static float hintH = 0;
    const ULONGLONG now = GetTickCount64();
    const float dt = std::min(0.1f, last ? (now - last) / 1000.f : 0.f);
    last = now;
    g_alpha = std::clamp(g_alpha + (g_open ? dt : -dt) / 0.09f, 0.f, 1.f);
    if (g_alpha <= 0 || g_stack.empty()) return;
    screenSize();
    const float kScale[] = {0.8f, 0.9f, 1.f, 1.15f, 1.3f};
    g_k = g_h / 1080.f * kScale[S.scale];
    const uint32_t accent = kAccents[S.accent].rgb;
    Page& p = page();
    const int n = int(p.rows.size());
    p.cursor = std::clamp(p.cursor, 0, std::max(0, n - 1));
    if (n && p.rows[size_t(p.cursor)].kind == SECTION) p.cursor += p.cursor + 1 < n ? 1 : -1;  // the list was made anew
    const int highest = p.cursor && p.rows[size_t(p.cursor - 1)].kind == SECTION ? p.cursor - 1 : p.cursor;  // a heading shows with its first row
    p.top = std::clamp(p.top, std::max(0, p.cursor - SHOWN + 1), highest);
    p.top = std::clamp(p.top, 0, std::max(0, n - SHOWN));
    const int shown = std::min(n, SHOWN);
    const Row* cur = n ? &p.rows[p.cursor] : nullptr;

    // The hint under the rows: a message, else the row's own.
    std::string hint = now < g_statusUntil ? g_status : cur ? cur->hint : "";
    const bool note = now < g_statusUntil;
    if (!note && cur)
        if (const int k = hotkeyOf(cur->id)) hint += (hint.empty() ? "" : " ") + ("Hotkey: " + keyName(k) + ".");
    if (!note && cur && g_stack.back() >= FIXED && cur->id == "Settings/Menu key") hint = "Now " + keyName(menuKey()) + ". " + hint;
    if (g_input.on) hint = g_input.hint;
    if (g_busy && !note && !g_input.on) hint = "Working\xE2\x80\xA6";
    const auto lines = hint.empty() ? std::vector<std::string>{} : wrap(hint, 14, g_font, W - 2 * PAD);
    hintH = lines.empty() ? 0.f : 18.f + 19.f * lines.size();

    const float x = S.side ? g_w / g_k - W - 36 : 36, y = 36;
    const float rows = y + HEAD, body = HEAD + shown * ROW + GAP;
    constexpr float FOOT = 21;  // which version this is
    box(x, y, W, body + hintH + FOOT, rgba(BG, 0.94f), 10);
    std::string versions = fmt("Marlin %s", kVersion);
    for (const auto& [id, v] : g_addonVersions) versions += "  \xC2\xB7  " + v;
    write(cut(versions, 11, g_font, W - 2 * PAD), x + W - PAD, y + body + hintH + 1, 11, rgba(DIM, 0.75f), 2, g_font);

    // Title
    if (onSearch() || g_input.on) {
        const std::string typed = g_input.on ? g_input.text : g_query, none = g_input.on ? g_input.title : p.title;
        const std::string q = cut(typed.empty() ? none : typed, 19, 0, W - 2 * PAD - 60);
        write(q, x + PAD, y + 15, 19, rgba(typed.empty() ? DIM : FG, 1));
        if (now / 500 % 2 == 0) box(x + PAD + (typed.empty() ? -4 : width(q, 19, 0) + 2), y + 18, 1.5f, 20, rgba(accent, 1));
    } else write(cut(p.title, 19, 0, W - 2 * PAD - 60), x + PAD, y + 15, 19, rgba(FG, 1));
    if (n > SHOWN) {
        int of = 0, nth = 0;
        for (int i = 0; i < n; i++) if (p.rows[size_t(i)].kind != SECTION) of++, nth += i <= p.cursor;
        write(fmt("%d / %d", nth, of), x + W - PAD, y + 20, 13.5f, rgba(DIM, 1), 2, g_font);
    }
    box(x + PAD, y + HEAD - 7, W - 2 * PAD, 1, rgba(0xFFFFFF, 0.08f));

    // The selected row's highlight glides to where it belongs
    const float target = float(p.cursor - p.top);
    if (barPage != g_stack.back()) barPage = g_stack.back(), bar = target;
    bar += (target - bar) * std::min(1.f, dt * 28.f);
    if (std::fabs(target - bar) < 0.01f || std::fabs(target - bar) > 3) bar = target;
    if (n) {
        box(x + 8, rows + bar * ROW + 1, W - 16, ROW - 2, rgba(0xFFFFFF, 0.085f), 6);
        box(x + 8, rows + bar * ROW + 10, 3, ROW - 20, rgba(accent, 1), 1.5f);
    }
    for (int i = 0; i < shown; i++) {
        const Row& r = p.rows[p.top + i];
        const bool sel = p.top + i == p.cursor;
        const float ry = rows + i * ROW, ty = ry + (ROW - 16 * 1.33f) / 2, right = x + W - PAD - 2;
        float room = W - 2 * PAD - 4;
        if (r.kind == SECTION) {
            const float hw = width(r.label, 13, 0);
            write(r.label, x + PAD + 2, ry + 14, 13, rgba(accent, 0.9f));
            box(x + PAD + 2 + hw + 10, ry + 23, W - 2 * PAD - hw - 12, 1, rgba(0xFFFFFF, 0.12f));
            continue;
        }
        if (r.kind == TOGGLE) {
            const bool on = *r.on;
            box(right - 30, ry + 10, 30, 16, on ? rgba(accent, 1) : rgba(0xFFFFFF, 0.16f), 8);
            box(on ? right - 14 : right - 28, ry + 12, 12, 12, on ? rgba(BG, 1) : rgba(0xC9CED6, 1), 6);
            room -= 44;
        } else if (r.kind == CHOICE) {
            const std::string v = cut(r.opts[*r.at], 15, g_font, 170);
            const std::string full = sel ? "\xE2\x80\xB9  " + v + "  \xE2\x80\xBA" : v;
            write(full, right, ry + (ROW - 15 * 1.33f) / 2, 15, rgba(sel ? accent : DIM, 1), 2, g_font);
            room -= width(full, 15, g_font) + 14;
        } else if (r.value) {
            const std::string v = cut(r.value(), 15, g_font, 170), full = sel && r.stepped ? "\xE2\x80\xB9  " + v + "  \xE2\x80\xBA" : v;
            write(full, right, ry + (ROW - 15 * 1.33f) / 2, 15, rgba(sel ? accent : DIM, 1), 2, g_font);
            room -= width(full, 15, g_font) + 14;
        } else if (r.stepped && sel) {
            write("\xE2\x80\xB9  \xE2\x80\xBA", right, ty - 1, 17, rgba(accent, 1), 2, g_font);
            room -= 34;
        } else if (r.kind == LINK) {
            write("\xE2\x80\xBA", right, ty - 1, 17, rgba(sel ? accent : DIM, sel ? 1 : 0.7f), 2, g_font);
            room -= 18;
        }
        if (g_stack.back() != FAVS && isFav(r.id)) {
            room -= 14;
            const std::string l = cut(r.label, 16, g_font, room);
            write(l, x + PAD + 2, ty, 16, rgba(FG, sel ? 1 : 0.86f), 0, g_font);
            box(x + PAD + 2 + width(l, 16, g_font) + 8, ry + ROW / 2 - 2, 5, 5, rgba(accent, 1), 2.5f);
        } else write(cut(r.label, 16, g_font, room), x + PAD + 2, ty, 16, rgba(r.kind == TEXT ? DIM : FG, sel || r.kind == TEXT ? 1 : 0.86f), 0, g_font);
    }
    if (n > SHOWN) {
        const float h = shown * ROW - 8, t = std::max(24.f, h * SHOWN / n);
        box(x + W - 5, rows + 4 + (h - t) * p.top / (n - SHOWN), 2, t, rgba(0xFFFFFF, 0.22f), 1);
    }
    if (hintH > 0) {
        box(x + PAD, y + body, W - 2 * PAD, 1, rgba(0xFFFFFF, 0.08f));
        for (size_t i = 0; i < lines.size(); i++) write(lines[i], x + PAD + 2, y + body + 9 + 19 * i, 14, rgba(note ? FG : DIM, 1), 0, g_font);
    }
    if (cur && cur->id.size() > 15 && cur->id.compare(cur->id.size() - 15, 15, "Call my vehicle") == 0) {  // the one that would come
        static ULONGLONG next = 0;
        static uint64_t pic = 0;
        if (now >= next) { next = now + 3000, syncOwned(); const Owned* o = nextToCall(); pic = o ? pictureOf(vm::native::vehicles, o->key) : 0; }
        Row r = *cur;
        r.pic = pic;
        drawPicture(r, S.side ? x - 316 - 10 : x + W + 10, y);
    } else if (cur) drawPicture(*cur, S.side ? x - 316 - 10 : x + W + 10, y);
}

// ---- overlays: over the game, menu open or not -----------------------------------------------------------------
bool onScreen(Vector3 w, float* x, float* y) {
    alignas(16) float a[4] = {}, b[4] = {};
    if (!GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD(w, reinterpret_cast<Any>(a), reinterpret_cast<Any>(b))) return false;
    *x = a[0] * g_w / g_k, *y = b[0] * g_h / g_k;
    return a[0] >= 0 && a[0] <= 1 && b[0] >= 0 && b[0] <= 1;
}
void outlined(const std::string& s, float x, float y, float size, uint32_t rgb, int align) {
    write(s, x + 1, y + 1, size, rgba(0, 0.7f), align, 0);
    write(s, x, y, size, rgba(rgb, 0.95f), align, 0);
}
// The speed, on the game's own map: a small plate in its lower left corner, as navigation apps have it.
void drawSpeedo(Vehicle v, float w) {
    static const float kSize[] = {0.85f, 1.f, 1.2f};
    static float x = 0;
    const bool light = S.speedLook == 0;
    const uint32_t plate = light ? 0xFFFFFF : 0x1B1E24, ink = light ? 0x1D2024 : 0xF2F4F6, soft = light ? 0x5F6670 : 0x9CA3AD;
    const float k = kSize[S.speedSize], h = 46 * k;
    const float speed = ENTITY::GET_ENTITY_SPEED(v) * (S.mph ? 2.23694f : 3.6f);
    const int limit = S.limit ? S.mph ? kLimits[g_limit].mph : kLimits[g_limit].kmh : 0;
    const bool gears = S.manual && !g_gearText.empty(), over = limit && speed > float(limit) * 1.05f + 1;
    const float sign = limit ? 42 * k : 0, num = 58 * k, gear = gears ? 34 * k : 0, pw = sign + num + gear + 6 * k;
    // The map's edges are the game's: 32 px from the left, 28 from the bottom, and 334 or 448 wide with its size setting.
    const float y = 1052 - 11 - h + float(g_nudge[1]);
    x = (S.speedAt == 0 ? 32 + 11 : S.speedAt == 1 ? (S.mapSize ? 448.f : 334.f) + 24 : w - 43 - pw) + float(g_nudge[0]);
    box(x - 1.5f, y - 1, pw + 3, h + 3.5f, rgba(0, 0.22f), h / 2 + 1);
    box(x, y, pw, h, rgba(plate, 0.97f), h / 2);
    float at = x + 4 * k;
    if (limit) {
        const float d = 38 * k, cy = y + h / 2, t = 4.6f * k;
        box(at, cy - d / 2, d, d, rgba(0xDB2F27, 1), d / 2);
        box(at + t, cy - d / 2 + t, d - 2 * t, d - 2 * t, rgba(0xFFFFFF, 1), d / 2 - t);
        const std::string s = std::to_string(limit);
        const float size = (s.size() > 2 ? 14.5f : 18.5f) * k;
        write(s, at + d / 2, cy - size * 0.68f, size, rgba(0x1D2024, 1), 1, 0);
        at += d + 2 * k;
    }
    const float c = at + num / 2;
    write(fmt("%.0f", speed), c, y + 1.5f * k, 23 * k, rgba(over ? 0xDB2F27 : ink, 1), 1, 0);
    write(S.mph ? "mph" : "km/h", c, y + 27.5f * k, 10.5f * k, rgba(soft, 1), 1, 0);
    if (gears) {
        const float gx = at + num, gw = 22 * k;
        box(gx - 2 * k, y + 10 * k, 1, h - 20 * k, rgba(ink, 0.16f));
        const bool no = GetTickCount64() - g_refusedAt < 350, high = g_revs > 0.93f;
        write(g_gearText, gx + 4 * k + gw / 2, y + 1.5f * k, 23 * k, rgba(no || high ? 0xDB2F27 : ink, 1), 1, 0);
        box(gx + 4 * k, y + 33 * k, gw, 3 * k, rgba(ink, 0.16f), 1.5f * k);
        box(gx + 4 * k, y + 33 * k, std::max(3 * k, gw * std::min(1.f, g_revs)), 3 * k, rgba(high ? 0xDB2F27 : soft, 1), 1.5f * k);
    }
}
#include "gauges.h"
// The button that pauses: what is drawn in that very frame would stay on the screen, so nothing is drawn right after it.
bool pausing() {
    static ULONGLONG until = 0;
    VhPad pad{};
    getPadState(&pad);
    const bool pressed = (GetAsyncKeyState(VK_ESCAPE) & 0x8000) || pad.buttons & 0x30 || PAD::IS_CONTROL_PRESSED(0, joaat("INPUT_FRONTEND_PAUSE")) || PAD::IS_CONTROL_PRESSED(0, joaat("INPUT_MAP"));
    if (pressed && !g_open) until = GetTickCount64() + 250;
    return GetTickCount64() < until;
}
void overlays() {
    if (!S.speedo && !S.info && !S.dot && !S.espPeds && !S.espCars) return;
    if (pausing()) return;
    const float keep = g_alpha;
    const Ped p = me();
    if (!exists(p)) return;
    screenSize();
    g_alpha = 1, g_k = g_h / 1080.f;
    const uint32_t accent = kAccents[S.accent].rgb;
    const float w = g_w / g_k, h = 1080;
    const ULONGLONG now = GetTickCount64();
    const Vector3 here = g_camOn ? g_camPos : at(p);
    struct Seen { Entity e; std::string name; bool ped, angry; };
    static std::vector<Seen> seen;
    static ULONGLONG next = 0;
    if ((S.espPeds || S.espCars) && now >= next) {  // who is there: four times a second; where: every frame
        next = now + 250;
        seen.clear();
        std::vector<std::pair<float, Entity>> v;
        for (int kind : {VH_WORLD_PEDS, VH_WORLD_VEHICLES}) {
            if (!(kind == VH_WORLD_PEDS ? S.espPeds : S.espCars)) continue;
            v.clear();
            for (const Entity& e : worldList(kind)) {
                if (e == p || e == g_own || e == myVehicle() || !exists(e)) continue;
                const float d = dist(at(e), here);
                if (d < (kind == VH_WORLD_PEDS ? 100 : 150)) v.push_back({d, e});
            }
            std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first < b.first; });
            for (size_t i = 0; i < v.size() && i < 24; i++) {
                const Entity e = v[i].second;
                Seen s{e, "", kind == VH_WORLD_PEDS, false};
                if (s.ped) {
                    if (dead(e) || PED::IS_PED_IN_ANY_VEHICLE(e, FALSE, FALSE, FALSE)) continue;
                    s.angry = PED::IS_PED_IN_COMBAT(e, p) != FALSE;
                } else {
                    const uint64_t key = modelKey(e);
                    for (const VehRow& r : kVeh) if (r.key == key) s.name = r.name;
                }
                seen.push_back(std::move(s));
            }
        }
    }
    if (S.espPeds || S.espCars)
        for (const Seen& s : seen) {
            if (!exists(s.e)) continue;
            Vector3 q = at(s.e);
            float x, y, x2, y2;
            const std::string d = fmt("%.0f m", dist(q, here));
            if (!s.ped) {
                q.z += 1.2f;
                if (onScreen(q, &x, &y)) outlined(s.name.empty() ? d : s.name + "  " + d, x, y - 8, 13, 0xECEEF1, 1);
                continue;
            }
            const uint32_t c = s.angry ? 0xF0685A : accent;
            if (!onScreen(vec(q.x, q.y, q.z + 0.95f), &x, &y) || !onScreen(vec(q.x, q.y, q.z - 1.f), &x2, &y2)) continue;
            const float bh = std::fabs(y2 - y), bw = bh * 0.42f, l = (x + x2) / 2 - bw / 2, t = std::min(y, y2);
            for (auto& [a, b, cc, e] : {std::array<float, 4>{l, t, bw, 1.5f}, {l, t + bh, bw, 1.5f}, {l, t, 1.5f, bh}, {l + bw, t, 1.5f, bh}}) box(a, b, cc, e, rgba(c, 0.8f));
            outlined(d, l + bw / 2, t + bh + 2, 12, c, 1);
        }
    if (S.dot) box(w / 2 - 2.5f, h / 2 - 2.5f, 5, 5, rgba(0, 0.5f), 2.5f), box(w / 2 - 1.5f, h / 2 - 1.5f, 3, 3, rgba(0xFFFFFF, 0.95f), 1.5f);
    if (const Vehicle v = myVehicle(); S.speedo && v.valid()) {
        if (S.speedShow) drawGauges(v, w);
        if (S.speedShow != 1 || !g_ride.gauges) drawSpeedo(v, w);
    } else g_ride = Ride{};
    if (S.info) {
        static int frames = 0, fps = 0;
        static ULONGLONG since = 0;
        if (frames++, now - since >= 500) fps = int(frames * 1000 / std::max<ULONGLONG>(1, now - since)), frames = 0, since = now;
        const std::string t = fmt("%d fps    %.0f  %.0f  %.0f    %02d:%02d", fps, here.x, here.y, here.z, CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES());
        const float tw = width(t, 14, 0) + 24;
        box(w / 2 - tw / 2, 12, tw, 28, rgba(BG, 0.8f), 8);
        write(t, w / 2, 16.5f, 14, rgba(FG, 1), 1, 0);
    }
    g_alpha = keep;
}

// ---- scripts ---------------------------------------------------------------------------------------------------
void uiMain() {
    build();
    while (!exists(me())) WAIT(250);  // in the world: natives are safe, and saved switches can be put back
    recallPeds();
    load();
    g_font = createFont("Segoe UI", 400, FALSE);
    if (g_font < 0) g_font = 0;
    eventSubscribe(g_module, "menu_item_text", onAddonText, nullptr);
    startKeys();
    stall::start();
    say(fmt("Marlin %s: %s opens the menu", kVersion, keyName(menuKey()).c_str()));
    for (;; WAIT(0)) {
        tickAddons();
        pollInput();
        overlays();
        draw();
        stall::frame();
        if (g_dirty && GetTickCount64() - g_dirtyAt > 1500) g_dirty = false, save();
    }
}
// A plugin reload (Insert): stop the thread before its code goes, write what is unsaved, leave the game as it was.
void onUnload() {
    g_stop = true;
    stall::end();
    dashEnd();
    if (g_thread) WaitForSingleObject(g_thread, 1000), CloseHandle(g_thread);
    if (g_dirty) save();
    S.noclip = false;
    if (g_clipped.valid()) release(g_clipped);
    endFallGuard();
    S.manual = 0, S.speedo = false, giveBoxBack();
    undoVehicle(g_veh);
    undoPed(g_ped);
    if (S.neverWanted) neverWanted(false);
    if (g_slowed) MISC::SET_TIME_SCALE(1.f);
    if (S.freezeClock) CLOCK::PAUSE_CLOCK(FALSE, FALSE);
    stopCam(), putDown(false);
    if (S.thermal) vh::invoke<void>(0xC9A1158E603136A2ull, FALSE);
    if (S.night) GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
    if (S.noCops) PED::SET_CREATE_RANDOM_COPS(TRUE);
    rememberPeds();
    if (S.weather || g_moreWeather) MISC::CLEAR_WEATHER_TYPE_PERSIST();
    if (S.gravity) MISC::SET_GRAVITY_LEVEL(0);
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = module;
        DisableThreadLibraryCalls(module);
        scriptRegister(module, uiMain);
        scriptRegisterAdditionalThread(module, heldMain);
        scriptRegisterAdditionalThread(module, jobMain);
        unloadHandlerRegister(module, onUnload);
    } else if (reason == DLL_PROCESS_DETACH) {
        scriptUnregister(module);
    }
    return TRUE;
}
