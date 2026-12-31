// Marlin 1.1: what the pages of pages.h do. Included by marlin.cpp, inside its namespace, before the held switches.
#pragma once

template <class F> F* hookFn(const char* n) { return reinterpret_cast<F*>(GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), n)); }
float dist(Vector3 a, Vector3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
Vector3 at(Entity e) { return ENTITY::GET_ENTITY_COORDS(e, FALSE); }
bool dead(Ped p) { return PED::IS_PED_DEAD_OR_DYING(p, TRUE) != FALSE; }
std::string commas(int64_t v) {
    std::string s = std::to_string(v < 0 ? -v : v);
    for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), ",");
    return (v < 0 ? "-$" : "$") + s;
}
std::vector<Entity> worldList(int kind) {
    std::vector<Entity> v(1024);
    const int n = worldGetAll(kind, v.data(), int(v.size()));
    v.resize(size_t(std::clamp(n, 0, int(v.size()))));
    return v;
}
// What the player aims at, if anything.
Entity aimed() {
    alignas(16) Entity t;
    if (!PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), reinterpret_cast<Any>(&t)) || !exists(t)) return Entity{};
    return t;
}

// ---- money -----------------------------------------------------------------------------------------------------
int64_t g_amount = 10000;
void payIn(int which, const char* where, int64_t amount) {
    const int64_t before = moneyGet(which);
    if (before < 0) return say(fmt("Your %s can't be read right now", where));
    if (amount == 0) return say(fmt("Your %s already holds that", where));
    if (amount < 0 && before < -amount) return say(fmt("There is only %s in your %s", commas(before).c_str(), where));
    if (!moneyAdd(which, amount))
        return say(which == VH_MONEY_CHECKING ? "The game refused it. BuckMe only takes money once the story has opened the account, up to $16,777,216 at a time."
                                              : fmt("The game refused it (your %s)", where));
    int64_t now = before;
    for (int i = 0; i < 60 && now == before; i++) WAIT(50), now = moneyGet(which);
    if (now < 0 || now == before) return say(fmt("The game took it, but your %s still shows %s. It may be full.", where, commas(before).c_str()));
    if (now != before + amount) return say(fmt("Your %s is full at %s: %s went in", where, commas(now).c_str(), commas(now - before).c_str()));
    say(fmt("Your %s: %s to %s", where, commas(before).c_str(), commas(now).c_str()));
}

// ---- the player as someone else ----------------------------------------------------------------------------------
// As ViceMenu does it, its care for saves included: the own character waits, hidden, while the player is another ped;
// the game's saves are held meanwhile, and when one is due the player is put back first, so no save holds the model.
Ped g_own, g_model;
bool g_modelBusy = false, g_holding = false;
constexpr DWORD kHoldMs = 600000;
uint64_t modelKey(Entity e) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, e); }
void rememberPeds() {  // outlives a plugin reload
    wchar_t v[80] = L"";
    if (g_own.valid()) swprintf(v, 80, L"%llx %llx %llx %llx", (unsigned long long)g_own.a, (unsigned long long)g_own.b, (unsigned long long)g_model.a, (unsigned long long)g_model.b);
    SetEnvironmentVariableW(L"MARLIN_CHANGED_MODEL", g_own.valid() ? v : nullptr);
}
void recallPeds() {
    wchar_t v[80];
    unsigned long long n[4];
    if (GetEnvironmentVariableW(L"MARLIN_CHANGED_MODEL", v, 80) && swscanf(v, L"%llx %llx %llx %llx", &n[0], &n[1], &n[2], &n[3]) == 4) {
        g_own.a = n[0], g_own.b = n[1], g_model.a = n[2], g_model.b = n[3];
    }
}
void park(Ped p, bool on) {
    ENTITY::SET_ENTITY_VISIBLE(p, !on);
    ENTITY::SET_ENTITY_COLLISION(p, !on, !on, FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(p, on);
    ENTITY::SET_ENTITY_INVINCIBLE(p, on);
}
bool switchTo(Ped p) {
    _UNNAMED::_0x0AB768C90340657C(PLAYER::GET_PLAYER_INDEX(), p, FALSE, TRUE, FALSE);
    for (int i = 0; i < 10 && me() != p; i++) WAIT(0);
    return me() == p;
}
bool gameSaving() {
    return autosaveRunning() == 1 || MISC::_GET_STATUS_OF_SAVEGAME_OPERATION(0) == 1 || MISC::_GET_STATUS_OF_SAVEGAME_OPERATION(1) == 1;
}
// The game gave the player another ped since (a load, a respawn).
bool forgetIfReplaced() {
    if (!g_own.valid() || me() == g_model) return false;
    if (exists(g_own)) park(g_own, false);
    removeEntity(g_model);
    g_own = g_model = Ped{};
    rememberPeds();
    return true;
}
struct ModelBusy {
    ModelBusy() { while (g_modelBusy) WAIT(0); g_modelBusy = true; }
    ~ModelBusy() { g_modelBusy = false; }
};
bool holdForModel() {
    if (myVehicle().valid()) return say("Get out of the vehicle first"), false;
    if (holdGameSaves(kHoldMs) == 0xFFFFFFFFu) return say("Off here: the game's saves can't be held, and one made now would keep the model"), false;
    g_holding = true;
    if (gameSaving()) return say("The game is saving: try again in a moment"), false;
    return true;
}
void nowModel(Ped was, Ped p) {
    if (!g_own.valid()) g_own = was;
    else removeEntity(was);
    g_model = p;
    rememberPeds();
}
void become(uint64_t key, const std::string& name) {
    ModelBusy busy;
    if (!holdForModel()) return;
    forgetIfReplaced();
    const Ped cur = me();
    const Vector3 p = at(cur);
    const float h = ENTITY::GET_ENTITY_HEADING(cur);
    park(cur, true);
    Ped e;
    if (!spawnPed(key, p, h, &e) || !e.valid()) return park(cur, false), say("The game refused " + name);
    if (gameSaving() || !switchTo(e)) return removeEntity(e), park(cur, false), say("Not possible right now: try again in a moment");
    nowModel(cur, e);
    say("You are now " + name);
}
bool backToOwnNow() {
    if (!g_own.valid() || forgetIfReplaced()) return say("You are your own character"), false;
    const Ped own = g_own, cur = me();
    if (!exists(own)) return g_own = Ped{}, rememberPeds(), say("Your own character is gone: load a save"), false;
    if (myVehicle().valid()) return say("Get out of the vehicle first"), false;
    put(own, at(cur));
    ENTITY::SET_ENTITY_HEADING(own, ENTITY::GET_ENTITY_HEADING(cur));
    park(cur, true), park(own, false);
    if (!switchTo(own)) return park(own, true), park(cur, false), say("The game would not switch you back yet"), false;
    removeEntity(cur);
    g_own = g_model = Ped{};
    rememberPeds();
    say("You are your own character again");
    return true;
}
void backToOwn() { ModelBusy busy; backToOwnNow(); }
// Every frame, in heldMain: lets a due save happen as the own character.
void guardSaves() {
    if (g_modelBusy) return;
    const Ped p = me();
    const bool changed = g_own.valid() && p == g_model;
    if (g_own.valid() && !changed && p.valid()) dropHeldSaves(4), forgetIfReplaced();
    if (!g_own.valid() && !g_holding) return;
    g_holding = g_own.valid();
    const uint32_t waiting = holdGameSaves(g_holding ? kHoldMs : 0);
    if (!changed || !waiting || waiting == 0xFFFFFFFFu || myVehicle().valid() || gameSaving()) return;
    ModelBusy busy;
    if (backToOwnNow()) say("The game is saving, so you are your own character again");
}
Ped nearestPed() {
    const Ped p = me();
    const Entity t = aimed();
    if (t.valid() && ENTITY::IS_ENTITY_A_PED(t) && t != p) return t;
    Ped best;
    float d = 30.f;
    const Vector3 here = at(p);
    for (const Entity& e : worldList(VH_WORLD_PEDS)) {
        if (e == p || e == g_own || !exists(e) || dead(e)) continue;
        const float k = dist(at(e), here);
        if (k < d) d = k, best = e;
    }
    return best;
}
void playAsNearest() {
    ModelBusy busy;
    const Ped t = nearestPed();
    if (!t.valid()) return say("No one near you");
    if (PED::IS_PED_IN_ANY_VEHICLE(t, FALSE, FALSE, FALSE)) return say("They are in a vehicle");
    if (!holdForModel()) return;
    forgetIfReplaced();
    const Ped cur = me();
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(t, TRUE, TRUE);
    TASK::CLEAR_PED_TASKS_IMMEDIATELY(t, FALSE, TRUE);
    if (!switchTo(t)) return say("The game would not let you be them");
    park(cur, true);
    nowModel(cur, t);
    say("You are them now");
}

// ---- clothes (kept by the game for this session) -----------------------------------------------------------------
struct Look { std::string name; uint32_t id; };
std::vector<Look> g_looks;
uint32_t g_firstLook = 0;  // what the player wore before Marlin first dressed them
Ped g_firstLookPed;
void rememberFirstLook() {
    const Ped p = me();
    if (g_firstLook && g_firstLookPed == p) return;
    if (g_firstLook) outfitRelease(g_firstLook);
    g_firstLook = outfitSave(p), g_firstLookPed = p;
}
void wearNearest() {
    const Ped t = nearestPed();
    if (!t.valid()) return say("No one near you");
    rememberFirstLook();
    const uint32_t o = outfitSave(t);
    const bool ok = o && outfitApply(me(), o);
    if (o) outfitRelease(o);
    say(ok ? "You wear what they wear" : "The game would not put that on you");
}
void wearOwn() {
    if (!g_firstLook || g_firstLookPed != me()) return say("You are wearing your own clothes");
    say(outfitApply(me(), g_firstLook) ? "Your own clothes again" : "The game would not change your clothes now");
}

// ---- people --------------------------------------------------------------------------------------------------------
std::vector<Ped> g_guards;
std::deque<Ped> g_people;  // spawned here
bool g_guardsStay = false;
ULONGLONG g_attackAt = 0;
struct GuardGun { const char* name; uint32_t key; };
const GuardGun kGuardGuns[] = {{"Pistol", 0x29EB8AE0}, {"SMG", 0x9B877501}, {"Rifle", 0x298D4E30}, {"Shotgun", 0xE33BF980}};
Entity playerGroup() {
    Entity g = PED::GET_PED_GROUP_INDEX(me());
    if (!g.valid()) {
        g = PED::CREATE_GROUP(0);
        PED::SET_PED_AS_GROUP_LEADER(me(), g, TRUE);
        PED::SET_GROUP_SEPARATION_RANGE(g, 999.f);
    }
    return g;
}
void dropGone() {
    g_guards.erase(std::remove_if(g_guards.begin(), g_guards.end(), [](Ped g) { return !exists(g) || ENTITY::IS_ENTITY_DEAD(g); }), g_guards.end());
}
constexpr size_t kMaxGuards = 7;
bool addGuard(Ped g) {
    dropGone();
    if (!exists(g) || g == me() || std::find(g_guards.begin(), g_guards.end(), g) != g_guards.end()) return false;
    if (g_guards.size() >= kMaxGuards) return false;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g, TRUE, TRUE);
    PED::SET_PED_AS_GROUP_MEMBER(g, playerGroup());
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(g, PED::GET_PED_RELATIONSHIP_GROUP_HASH(me()));
    PED::SET_PED_COMBAT_ABILITY(g, 2);
    PED::SET_PED_ACCURACY(g, 60);
    PED::SET_PED_KEEP_TASK(g, TRUE);
    giveWeapon(g, kGuardGuns[S.guardGun].key);
    if (S.guardGod) ENTITY::SET_ENTITY_INVINCIBLE(g, TRUE);
    g_guards.push_back(g);
    return true;
}
void spawnGuards() {
    dropGone();
    static const uint64_t key = vm::name64("s_m_x_aa_privatesecurityhighend_00");
    const int want = std::min(S.guardCount + 1, int(kMaxGuards - g_guards.size()));
    if (want <= 0) return say("The squad is full (7)");
    int made = 0;
    for (int i = 0; i < want; i++) {
        Ped g;
        const Vector3 p = ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(i % 2 ? 1.5f : -1.5f, -2.f - float(i / 2) * 1.5f, 0));
        if (spawnPed(key, p, ENTITY::GET_ENTITY_HEADING(me()), &g) && addGuard(g)) made++;
    }
    say(made ? fmt("%d in the squad", int(g_guards.size())) : "The game refused the bodyguards here");
}
void tickGuards() {
    static ULONGLONG next = 0;
    static std::vector<Ped> running;
    const ULONGLONG now = GetTickCount64();
    if (g_guards.empty() || now < next) return;
    next = now + 500;
    dropGone();
    const Ped p = me();
    if (now < g_attackAt + 15000 || g_guardsStay || PED::IS_PED_IN_ANY_VEHICLE(p, FALSE, FALSE, FALSE)) return running.clear();
    const Vector3 here = at(p);
    for (const Ped& g : g_guards) {  // the game's own follow walks, and late: the ones left behind run
        const auto r = std::find(running.begin(), running.end(), g);
        const float d = dist(at(g), here);
        if (PED::IS_PED_IN_COMBAT(g, Entity{})) { if (r != running.end()) running.erase(r); }
        else if (d > 8.f && r == running.end()) TASK::TASK_GO_TO_ENTITY(g, p, -1, 3.f, 3.f), running.push_back(g);
        else if (d < 4.f && r != running.end()) TASK::CLEAR_PED_TASKS(g, TRUE, FALSE), PED::SET_PED_AS_GROUP_MEMBER(g, playerGroup()), running.erase(r);
    }
}
void guardsFollow() {
    dropGone();
    g_guardsStay = false, g_attackAt = 0;
    for (const Ped& g : g_guards) TASK::CLEAR_PED_TASKS(g, TRUE, FALSE), PED::SET_PED_AS_GROUP_MEMBER(g, playerGroup());
    say(g_guards.empty() ? "You have no bodyguards" : "Following you");
}
void guardsStay() {
    dropGone();
    g_guardsStay = true;
    for (const Ped& g : g_guards) TASK::TASK_STAND_STILL(g, -1);
    say(g_guards.empty() ? "You have no bodyguards" : "Staying here");
}
void guardsAttack() {
    dropGone();
    const Entity t = aimed();
    if (!t.valid() || !ENTITY::IS_ENTITY_A_PED(t)) return say("Aim at someone first");
    g_attackAt = GetTickCount64();
    for (const Ped& g : g_guards) if (g != t) TASK::TASK_COMBAT_PED(g, t, 0, 16, 0, 0);
    say("Attacking");
}
void guardsDismiss() {
    for (const Ped& g : g_guards) if (exists(g)) PED::REMOVE_PED_FROM_GROUP(g), removeEntity(g);
    g_guards.clear(), g_guardsStay = false;
    say("Squad dismissed");
}
void pickPerson(const ModelRow* m) {
    if (S.personUse) return become(m->key, m->name);
    while (g_people.size() >= 40) {  // the game stops a script at 120
        alignas(16) Entity t = g_people.front();
        if (exists(t)) removeEntity(t);
        g_people.pop_front();
    }
    Ped e;
    const Ped p = me();
    if (!spawnPed(m->key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p, vec(0, 3, 0)), ENTITY::GET_ENTITY_HEADING(p) + 180.f, &e) || !e.valid())
        return say(fmt("The game refused %s", m->name));
    g_people.push_back(e);
    say(fmt("%s spawned", m->name));
}
void removePeople() {
    int n = 0;
    for (const Ped& p : g_people) if (exists(p) && p != me() && p != g_own) removeEntity(p), n++;
    g_people.clear();
    say(fmt("%d removed", n));
}
void playScenario(uint32_t hash) {
    const Ped p = me();
    if (myVehicle().valid()) return say("Get out of the vehicle first");
    TASK::CLEAR_PED_TASKS(p, TRUE, FALSE);
    TASK::TASK_START_SCENARIO_IN_PLACE_HASH(p, hash, -1, TRUE, 0, ENTITY::GET_ENTITY_HEADING(p), FALSE);
}

// ---- vehicles ------------------------------------------------------------------------------------------------------
struct Car { std::string name; uint64_t key; std::vector<uint32_t> parts; };
std::vector<Car> g_cars;
void saveCar() {
    Vehicle v;
    if (!needVehicle(&v)) return;
    Car c;
    c.key = modelKey(v), c.name = "Vehicle";
    for (const VehRow& r : kVeh) if (r.key == c.key) c.name = r.name;
    c.parts.resize(1024);
    const int n = getVehicleParts(v, c.parts.data(), int(c.parts.size()));
    c.parts.resize(size_t(std::clamp(n, 0, 1024)));
    std::string base = c.name;
    for (int i = 2; std::any_of(g_cars.begin(), g_cars.end(), [&](const Car& o) { return o.name == c.name; }); i++) c.name = base + " " + std::to_string(i);
    g_cars.push_back(c);
    touch();
    say(fmt("%s saved with %d parts", c.name.c_str(), int(c.parts.size())));
}
void spawnCar(const Car& c) {
    bool big = false;
    for (const VehRow& r : kVeh) if (r.key == c.key) big = bigVehicle(r.cat);
    const Vehicle v = spawnAny(c.key, c.name.c_str(), big);
    for (uint32_t p : c.parts) if (exists(v)) addVehiclePart(v, p);
}
struct Colour { const char* name; uint32_t rgb; };
const Colour kColours[] = {{"Black", 0x0A0A0A}, {"Graphite", 0x3A3D42}, {"Silver", 0xA8ACB3}, {"White", 0xF2F2F0}, {"Red", 0xB01217}, {"Dark red", 0x5E0E14},
                           {"Orange", 0xE0641B}, {"Gold", 0xB58A3A}, {"Yellow", 0xF2C81E}, {"Lime", 0x9BC72E}, {"Green", 0x1F7A3A}, {"Dark green", 0x173A27},
                           {"Teal", 0x1E8C8A}, {"Light blue", 0x6FB4DE}, {"Blue", 0x1B4FA8}, {"Navy", 0x14233F}, {"Purple", 0x5B2A86}, {"Pink", 0xE56FA5}, {"Brown", 0x4E3422}, {"Beige", 0xCDBE9F}};
bool paint(int slot, uint32_t rgb) {
    Vehicle v;
    if (!needVehicle(&v)) return false;
    uint32_t part = 0, got = 0;
    float d = 0;
    if (!vehiclePaintNearest(v, slot, rgb, &part, &got, &d)) return say("The game refused that paint"), false;
    return true;
}
void boost(float forward, float up) {
    Vehicle v;
    if (!needVehicle(&v)) return;
    const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(v);
    if (up > 0) {
        const float s = ENTITY::GET_ENTITY_SPEED(v);
        ENTITY::SET_ENTITY_VELOCITY(v, vec(f.x * s, f.y * s, up));
    } else VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, ENTITY::GET_ENTITY_SPEED(v) + forward, FALSE);
}
const float kDrive[] = {12.f, 20.f, 30.f, 45.f};
void autoDrive(int how) {  // 0 stop, 1 the waypoint, 2 around
    if (!how) return TASK::CLEAR_PED_TASKS(me(), TRUE, FALSE), say("You have the wheel");
    Vehicle v;
    if (!needVehicle(&v)) return;
    const float s = kDrive[S.driveSpeed];
    if (how == 1) {
        if (!HUD::IS_WAYPOINT_ACTIVE()) return say("No waypoint set");
        TASK::TASK_VEHICLE_DRIVE_TO_COORD(me(), v, MAP::_GET_WAYPOINT_COORDS(), s, 0, 0, 786603, 10.f, -1.f);
    } else TASK::TASK_VEHICLE_DRIVE_WANDER(me(), v, s, 786603, FALSE);
    TASK::SET_DRIVE_TASK_CRUISE_SPEED(me(), s);
    say(how == 1 ? "Driving to the waypoint" : "Driving around");
}

// ---- weapons -------------------------------------------------------------------------------------------------------
struct Loadout { std::string name; std::vector<uint32_t> guns; };
std::vector<Loadout> g_loadouts;
std::vector<uint32_t> held() {
    std::vector<uint32_t> out;
    for (const WeaponGroup& g : kWeapons)
        for (int i = 0; i < g.count; i++) if (WEAPON::HAS_PED_GOT_WEAPON(me(), g.weapons[i].key, 0, FALSE)) out.push_back(g.weapons[i].key);
    return out;
}
void refillAmmo() {
    const Ped p = me();
    int n = 0;
    for (uint32_t w : held()) {
        const uint32_t type = WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(p, w);
        if (!type) continue;
        alignas(16) int max[4] = {};
        vh::invoke<uint64_t>(0x85DF36CC23E9EDD3ull, p, &max[0], w);  // GET_MAX_AMMO
        if (max[0] > 0) WEAPON::SET_PED_AMMO_BY_TYPE(p, type, max[0], 0), n++;
    }
    WEAPON::_REFILL_AMMO_IN_CURRENT_PED_WEAPON(p);
    say(n ? "Ammo refilled" : "Nothing to refill");
}
void giveLoadout(const Loadout& l) {
    int n = 0;
    for (uint32_t w : l.guns) {
        if (!WEAPON::HAS_PED_GOT_WEAPON(me(), w, 0, FALSE)) giveWeapon(me(), w), WAIT(0);
        n += WEAPON::HAS_PED_GOT_WEAPON(me(), w, 0, FALSE) != FALSE;
    }
    say(fmt("%s: %d of %d weapons", l.name.c_str(), n, int(l.guns.size())));
}
void push(Entity e, float x, float y, float z) {  // scaled by mass: the same number moves a person and a truck
    ENTITY::APPLY_FORCE_TO_ENTITY(e, 1, vec(x, y, z), vec(0, 0, 0), 0, FALSE, TRUE, TRUE, FALSE, TRUE);
}
enum { GUN_NORMAL, GUN_PUSH, GUN_FLOAT, GUN_FREEZE, GUN_FIRE, GUN_DELETE, GUN_GOTO };
void shotAt(int mode, Entity t) {
    if (!exists(t) || t == me() || t == myVehicle() || t == g_own) return;
    float d[3];
    switch (mode) {
    case GUN_PUSH: if (lookDir(at(mover()), d)) push(t, d[0] * 45, d[1] * 45, 12 + d[2] * 45); break;
    case GUN_FLOAT: push(t, 0, 0, 14); break;
    case GUN_FREEZE: ENTITY::FREEZE_ENTITY_POSITION(t, TRUE); break;
    case GUN_FIRE: FIRE::START_ENTITY_FIRE(t, 1.f, 0, 0); break;
    case GUN_DELETE: removeEntity(t); break;
    case GUN_GOTO: { const Vector3 p = at(t); put(mover(), vec(p.x, p.y, p.z + 2)); break; }
    }
}

// ---- objects -------------------------------------------------------------------------------------------------------
struct Prop { Entity e; std::string name; bool frozen = true; };
std::vector<Prop> g_props;
int g_prop = -1;
Entity g_carry;          // follows the view until put down
bool g_carryWasOurs = false;
const float kReach[] = {3.f, 5.f, 8.f, 15.f, 30.f};
Prop* prop() {
    if (g_prop < 0 || g_prop >= int(g_props.size()) || !exists(g_props[size_t(g_prop)].e)) return nullptr;
    return &g_props[size_t(g_prop)];
}
void putDown(bool hurl) {
    if (!exists(g_carry)) return void(g_carry = Entity{});
    float d[3];
    ENTITY::SET_ENTITY_COLLISION(g_carry, TRUE, TRUE, FALSE);
    const bool keep = g_carryWasOurs && !hurl && prop() && prop()->frozen;
    ENTITY::FREEZE_ENTITY_POSITION(g_carry, keep);
    if (hurl && lookDir(at(mover()), d)) ENTITY::SET_ENTITY_VELOCITY(g_carry, vec(d[0] * 40, d[1] * 40, d[2] * 40 + 4));
    g_carry = Entity{};
}
void pickUp(Entity e, bool ours) {
    if (!exists(e) || e == me() || e == myVehicle()) return;
    putDown(false);
    g_carry = e, g_carryWasOurs = ours;
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE);
    ENTITY::SET_ENTITY_COLLISION(e, FALSE, FALSE, FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
}
void tickCarry() {
    if (!g_carry.valid()) return;
    if (!exists(g_carry)) return void(g_carry = Entity{});
    const Vector3 p = at(mover());
    float d[3];
    if (!lookDir(p, d)) return;
    const float k = kReach[S.reach];
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g_carry, vec(p.x + d[0] * k, p.y + d[1] * k, p.z + 0.4f + d[2] * k), FALSE, FALSE, FALSE, 0.f);
}
void spawnProp(const ModelRow* m) {
    g_props.erase(std::remove_if(g_props.begin(), g_props.end(), [](const Prop& p) { return !exists(p.e); }), g_props.end());
    if (g_props.size() >= 150) return say("150 objects are out already: remove some first");
    Entity e;
    const Entity from = mover();
    if (!spawnObject(m->key, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(from, vec(0, 3.f, 0)), &e) || !e.valid()) return say(fmt("The game refused %s", m->name));
    ENTITY::FREEZE_ENTITY_POSITION(e, TRUE);
    ENTITY::SET_ENTITY_HEADING(e, ENTITY::GET_ENTITY_HEADING(from));
    OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(e, TRUE, FALSE);
    g_props.push_back({e, m->name, true});
    g_prop = int(g_props.size()) - 1;
    say(fmt("%s placed. Objects > Selected object moves it.", m->name));
}

// ---- things going on around you ------------------------------------------------------------------------------------
struct Near { Entity e; Vector3 p; float d; bool ped; };
std::vector<Near> around(Vector3 c, float r) {
    std::vector<Near> out;
    const Ped p = me();
    const Vehicle mine = myVehicle(), last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
    for (int kind : {VH_WORLD_PEDS, VH_WORLD_VEHICLES})
        for (const Entity& e : worldList(kind)) {
            if (e == p || e == g_own || e == mine || e == last || std::find(g_guards.begin(), g_guards.end(), e) != g_guards.end() || !exists(e)) continue;
            const Vector3 q = at(e);
            const float d = dist(q, c);
            if (d <= r) out.push_back({e, q, d, kind == VH_WORLD_PEDS});
            if (out.size() >= 60) return out;
        }
    return out;
}
void pushAway(const Near& n, Vector3 c, float r, float k, float up) {
    float x = n.p.x - c.x, y = n.p.y - c.y;
    const float l = std::max(0.05f, std::sqrt(x * x + y * y));
    k *= 1.f - 0.5f * std::min(1.f, n.d / r);
    push(n.e, x / l * k, y / l * k, k * up);
}
void shockwave() {
    const Vector3 c = at(me());
    for (const Near& n : around(c, 18.f)) pushAway(n, c, 18.f, 40.f, 0.35f);
}
Vector3 g_hole;
std::deque<Vehicle> g_launched;
bool g_launching = false;
void launchCar() {
    static const char* const kCats[] = {"Sports", "Super", "Muscle", "Coupes & Sedans"};
    std::vector<const VehRow*> pick;
    for (const VehRow& r : kVeh) for (const char* c : kCats) if (!strcmp(r.cat, c)) pick.push_back(&r);
    const Ped p = me();
    float d[3];
    Vehicle v;
    const Vector3 from = at(p);
    if (pick.empty() || !lookDir(from, d)) return;
    if (spawnVehicle(pick[size_t(rand()) % pick.size()]->key, vec(from.x + d[0] * 7, from.y + d[1] * 7, from.z + 1.2f + d[2] * 7), ENTITY::GET_ENTITY_HEADING(p), &v) && v.valid()) {
        ENTITY::SET_ENTITY_VELOCITY(v, vec(d[0] * 60, d[1] * 60, d[2] * 60 + 3));
        g_launched.push_back(v);
    }
    while (g_launched.size() > 8) removeEntity(g_launched.front()), g_launched.pop_front();
}
void tickSandbox(Ped p) {
    static ULONGLONG field = 0, meteor = 0, hole = 0, riot = 0, shot = 0;
    static std::vector<Ped> rioters;
    const ULONGLONG now = GetTickCount64();
    const Vector3 c = at(p);
    if (S.field && now >= field) {
        field = now + 100;
        for (const Near& n : around(c, 7.f)) pushAway(n, c, 7.f, 12.f, 0.15f);
    }
    if (S.meteors && now >= meteor) {
        meteor = now + 350 + ULONGLONG(rand() % 500);
        const float a = float(rand() % 628) / 100.f, r = 18.f + float(rand() % 45);
        FIRE::ADD_EXPLOSION(vec(c.x + r * std::cos(a), c.y + r * std::sin(a), c.z), 2, 1.f, TRUE, FALSE, 0.6f);
    }
    if (S.hole && now >= hole) {
        hole = now + 100;
        for (const Near& n : around(g_hole, 45.f)) {
            const float l = std::max(1.f, n.d), k = n.d < 3.f ? 2.f : 9.f;
            push(n.e, (g_hole.x - n.p.x) / l * k, (g_hole.y - n.p.y) / l * k, (g_hole.z - n.p.z) / l * k + 1.5f);
        }
    }
    if (S.carGun && now >= shot && !g_launching && PED::IS_PED_SHOOTING(p)) {
        shot = now + 400, g_launching = true;
        later([] { launchCar(); g_launching = false; });
        if (g_jobs.size() >= 8) g_launching = false;
    }
    if (S.riot && now >= riot) {
        riot = now + 2000;
        std::vector<Ped> crowd;
        for (const Near& n : around(c, 60.f)) if (n.ped && !dead(n.e) && crowd.size() < 24) crowd.push_back(n.e);
        for (size_t i = 0; crowd.size() > 1 && i < crowd.size(); i++) {
            const Ped q = crowd[i], t = crowd[(i + 1 + size_t(rand()) % (crowd.size() - 1)) % crowd.size()];
            if (std::find(rioters.begin(), rioters.end(), q) == rioters.end()) PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(q, TRUE), rioters.push_back(q);
            if (q != t && !PED::IS_PED_IN_COMBAT(q, t)) TASK::TASK_COMBAT_PED(q, t, 0, 0, 0, 0);
        }
    }
    if (!S.riot && !rioters.empty()) {
        for (const Ped& q : rioters) if (exists(q) && !dead(q)) TASK::CLEAR_PED_TASKS(q, TRUE, FALSE), PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(q, FALSE);
        rioters.clear();
    }
}
void revealMap() {
    ULONGLONG slice = GetTickCount64();
    int n = 0;
    for (float y = -8700.f; y <= 9600.f; y += 25.f)
        for (float x = -10500.f; x <= 3800.f; x += 25.f) {
            HUD::SET_MINIMAP_FOW_REVEAL_COORDINATE(vec(x, y, 0), 0x36548962u);
            if ((++n & 63) == 0 && GetTickCount64() - slice >= 4) WAIT(0), slice = GetTickCount64();
        }
    MAP::_SET_MINIMAP_FOW_SHOULD_UPDATE(TRUE, 0x36548962u);
    say("Map revealed");
}

// ---- free camera ---------------------------------------------------------------------------------------------------
int g_cam = -1;
bool g_camOn = false;
Vector3 g_camPos, g_camLast;
float g_camYaw = 0, g_camPitch = 0, g_camFov = 50, g_unit = 57.29578f;  // the game's camera angles times this: degrees
Ped g_camPed;
std::atomic<bool> g_camKeys{false};
float half(float a) { while (a > 180) a -= 360; while (a < -180) a += 360; return a; }
void stopCam() {
    if (!g_camOn) return;
    g_camOn = false, g_camKeys = false;
    if (g_cam >= 0) CAM::SET_CAM_ACTIVE(g_cam, FALSE), CAM::DESTROY_CAM(g_cam, FALSE);
    g_cam = -1;
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    STREAMING::CLEAR_FOCUS();
    if (exists(g_camPed) && !S.noclip) ENTITY::FREEZE_ENTITY_POSITION(g_camPed, FALSE);
}
bool startCam(Ped p) {
    const Vector3 r = CAM::GET_GAMEPLAY_CAM_ROT(2);
    float d[3];
    if (lookDir(at(p), d)) {  // degrees or radians: whichever agrees with where the camera really looks
        auto agree = [&](float k) { const float y = r.z * k; return -std::sin(y) * d[0] + std::cos(y) * d[1]; };
        g_unit = agree(0.01745329f) >= agree(1.f) ? 1.f : 57.29578f;
    }
    g_camPos = CAM::GET_GAMEPLAY_CAM_COORD(), g_camLast = r, g_camYaw = r.z * g_unit, g_camPitch = r.x * g_unit, g_camFov = 50;
    g_cam = CAM::CREATE_CAMERA(joaat("DEFAULT_SCRIPTED_CAMERA"), FALSE);
    if (g_cam < 0) return false;
    CAM::SET_CAM_ACTIVE(g_cam, TRUE);
    CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
    g_camPed = p, g_camOn = true, g_camKeys = true;
    return true;
}
void tickCam(Ped p) {
    if (S.freecam && g_camOn && p != g_camPed) S.freecam = false;
    if (!S.freecam) return stopCam();
    if (!g_camOn && !startCam(p)) return S.freecam = false, say("The game gave no camera here");
    blockGameInput(VH_BLOCK_KEYBOARD);
    ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
    const float dt = std::clamp(MISC::GET_FRAME_TIME(), 0.f, 0.1f);
    const Vector3 r = CAM::GET_GAMEPLAY_CAM_ROT(2);
    g_camYaw = half(g_camYaw + half((r.z - g_camLast.z) * g_unit));
    g_camPitch = std::clamp(g_camPitch + (r.x - g_camLast.x) * g_unit, -89.f, 89.f);
    g_camLast = r;
    float f, s, u;
    moveInput(&f, &s, &u);
    if (keyDown('Q')) g_camFov = std::max(10.f, g_camFov - 40.f * dt);
    if (keyDown('E')) g_camFov = std::min(110.f, g_camFov + 40.f * dt);
    const float k = 0.01745329f, y = g_camYaw * k, x = g_camPitch * k, v = kFlySpeeds[S.flySpeed] * (keyDown(VK_SHIFT) ? 3.f : 1.f) * dt;
    g_camPos.x += (-std::sin(y) * std::cos(x) * f + std::cos(y) * s) * v;
    g_camPos.y += (std::cos(y) * std::cos(x) * f + std::sin(y) * s) * v;
    g_camPos.z += (std::sin(x) * f + u) * v;
    CAM::SET_CAM_COORD(g_cam, g_camPos, FALSE);
    CAM::SET_CAM_ROT(g_cam, vec(g_camPitch / g_unit, 0, g_camYaw / g_unit), 2, FALSE);
    CAM::SET_CAM_FOV(g_cam, g_camFov);
    STREAMING::SET_FOCUS_POS_AND_VEL(g_camPos, vec(0, 0, 0));
}
