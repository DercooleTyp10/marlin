// Marlin 1.2: the rows for features.h, drive.h and shop.h. Included by marlin.cpp, inside its namespace, after the row helpers.
#pragma once

// Text typed in the menu's title bar: Enter hands it over, Esc gives up.
struct Input {
    bool on = false;
    std::string title, hint, text;
    size_t max = 24;
    std::function<void(const std::string&)> done;
} g_input;
void typeIn(std::string title, std::string hint, std::string text, size_t max, std::function<void(const std::string&)> done) {
    g_input = {true, std::move(title), std::move(hint), std::move(text), max, std::move(done)};
}
// "50000", "50.000", "$50,000", "50k", "1.5m": whole dollars, or -1.
int64_t parseMoney(const std::string& s) {
    std::string t;
    double mult = 1;
    for (char c : lower(s)) {
        if (c == 'k') mult = 1e3; else if (c == 'm') mult = 1e6;
        else if (isdigit(uint8_t(c)) || c == '.' || c == ',') t += c;
        else if (c != '$' && c != ' ') return -1;
    }
    if (mult == 1) t.erase(std::remove_if(t.begin(), t.end(), [](char c) { return !isdigit(uint8_t(c)); }), t.end());
    else std::replace(t.begin(), t.end(), ',', '.');
    if (t.empty() || !isdigit(uint8_t(t[0])) || t.size() > 12) return -1;
    const double v = atof(t.c_str()) * mult;
    return v >= 0 && v <= 999999999 ? int64_t(v + 0.5) : -1;
}
// A value read from the game at most twice a second while its row shows.
std::function<std::string()> slowly(std::function<std::string()> f) {
    return [f, text = std::string(), next = ULONGLONG(0)]() mutable {
        if (GetTickCount64() >= next) text = f(), next = GetTickCount64() + 500;
        return text;
    };
}
Row valued(Row r, std::function<std::string()> v) { r.value = std::move(v); return r; }
std::string freeName(const std::string& base, std::function<bool(const std::string&)> taken) {
    for (int i = 1;; i++) if (const std::string n = base + " " + std::to_string(i); !taken(n)) return n;
}
std::string clean(std::string s) {  // a name fit for a line of Marlin.ini
    for (char& c : s) if (c == '|' || c == '\n' || c == '\r') c = ' ';
    while (!s.empty() && s.back() == ' ') s.pop_back();
    while (!s.empty() && s.front() == ' ') s.erase(0, 1);
    return s;
}

int moneyPage() {
    auto shown = [](int which) { return slowly([which] { const int64_t v = moneyGet(which); return v < 0 ? std::string("-") : commas(v); }); };
    static const int64_t kSteps[] = {100, 500, 1000, 2500, 5000, 10000, 20000, 50000, 100000, 250000, 1000000, 5000000, 16777216};
    Row amount = valued(action("Amount", "Enter to type any amount. Left and Right step through common ones.", [] {
        typeIn("Amount", "Type an amount, such as 12500, 50k or 1.5m, then Enter.", "", 14, [](const std::string& s) {
            const int64_t v = parseMoney(s);
            if (v < 0) return say("That is not an amount up to 999,999,999");
            g_amount = v, touch();
        });
    }), [] { return commas(g_amount); });
    amount.stepped = [](int by) {
        const int64_t* e = std::end(kSteps);
        if (by > 0) { const int64_t* p = std::upper_bound(std::begin(kSteps), e, g_amount); if (p != e) g_amount = *p; }
        else { const int64_t* p = std::lower_bound(std::begin(kSteps), e, g_amount); if (p != std::begin(kSteps)) g_amount = p[-1]; }
        touch();
    };
    return addPage("Money", {
        std::move(amount),
        head("Wallet"),
        valued(job("Add to wallet", "Goes into your save. You can carry about $20,000; put more in BuckMe.", [] { if (g_amount) payIn(VH_MONEY_WALLET, "wallet", g_amount); }), shown(VH_MONEY_WALLET)),
        job("Set wallet to amount", "Exactly this much, up or down.", [] {
            const int64_t now = moneyGet(VH_MONEY_WALLET);
            if (now < 0) return say("Your wallet can't be read right now");
            payIn(VH_MONEY_WALLET, "wallet", g_amount - now);
        }),
        job("Take from wallet", "", [] { if (g_amount) payIn(VH_MONEY_WALLET, "wallet", -g_amount); }),
        head("Bank and stash"),
        valued(job("Add to BuckMe", "The bank account in the phone, for large amounts.", [] { if (g_amount) payIn(VH_MONEY_CHECKING, "BuckMe account", g_amount); }), shown(VH_MONEY_CHECKING)),
        valued(job("Add to stash", "Jason's stash at home.", [] { if (g_amount) payIn(VH_MONEY_STASH, "stash", g_amount); }), shown(VH_MONEY_STASH)),
    });
}

// A shelf of rows from a table sorted by category; EXTRA gives each row its id and action.
template <size_t N, class F> int shelf(const std::string& title, const ModelRow (&t)[N], std::vector<Row> top, F make) {
    for (size_t i = 0; i < N;) {
        const char* cat = t[i].cat;
        std::vector<Row> rows;
        for (; i < N && !strcmp(t[i].cat, cat); i++) rows.push_back(make(&t[i]));
        const int n = int(rows.size());
        top.push_back(link(cat, addPage(cat, std::move(rows)), fmt("%d in here", n)));
    }
    return addPage(title, std::move(top));
}

int charactersPage() {
    std::vector<Row> who{choice("Selecting someone", "What happens when you pick a person or animal below.", &S.personUse, {"Spawns them", "Makes you them"}, nullptr, false), head("People and animals")};
    const int people = searchable(shelf("People and animals", kPeople, std::move(who), [](const ModelRow* m) {
        Row r = job(m->name, "", [m] { pickPerson(m); });
        r.id = fmt("person/%llx", (unsigned long long)m->key);
        return r;
    }), "people");
    std::vector<Row> anims{action("Stop", "", [] { TASK::CLEAR_PED_TASKS(me(), TRUE, FALSE); }), head("Animations")};
    for (const ScenarioGroup& g : kScenarioGroups) {
        if (g.animal) continue;
        std::vector<Row> rows;
        for (int i = 0; i < g.count; i++) {
            const uint32_t h = g.items[i].hash;
            std::string n = g.items[i].name;
            for (const char* cutoff : {" average", "characters "}) if (const size_t p = n.find(cutoff); p != std::string::npos) n.erase(p, strlen(cutoff));
            n[0] = char(toupper(uint8_t(n[0])));
            Row r = action(n, "", [h] { playScenario(h); });
            r.id = fmt("animation/%08x", h);
            rows.push_back(std::move(r));
        }
        anims.push_back(link(g.title, addPage(g.title, std::move(rows))));
    }
    const int animations = searchable(addPage("Animations", std::move(anims)), "animations");
    std::vector<std::string> count, guns;
    for (int i = 1; i <= 7; i++) count.push_back(std::to_string(i));
    for (auto& g : kGuardGuns) guns.push_back(g.name);
    const int guards = addPage("Bodyguards", {
        choice("How many", "", &S.guardCount, count),
        choice("Weapon", "", &S.guardGun, guns),
        toggle("Unkillable", "For the ones you hire from now on.", &S.guardGod),
        head("Commands"),
        valued(job("Hire bodyguards", "Up to 7 at once.", spawnGuards), [] { return std::to_string(g_guards.size()); }),
        job("Recruit the nearest person", "Or whoever you aim at.", [] { say(addGuard(nearestPed()) ? "They are with you now" : "No one to recruit, or the squad is full"); }),
        action("Follow me", "", guardsFollow),
        action("Stay here", "", guardsStay),
        action("Attack who I aim at", "", guardsAttack),
        action("Dismiss", "", guardsDismiss),
    });
    return addPage("Characters", {
        link("People and animals", people, "Spawn anyone, or become them."),
        action("Remove spawned people", "", removePeople),
        job("Become the nearest person", "Or whoever you aim at.", playAsNearest),
        job("Back to my own character", "Do this before missions.", backToOwn),
        job("Wear the nearest person's clothes", "Or those of whoever you aim at.", wearNearest),
        job("Wear my own clothes", "What you had on before.", wearOwn),
        link("Outfits", OUTFITS, "Looks to swap between, kept until you close the game."),
        link("Animations", animations),
        link("Bodyguards", guards),
        job("Bring the other lead here", "Jason or Lucia, whoever you are not.", [] {
            const Ped o = PLAYER::VI_GET_SECONDARY_PLAYER_PED();
            if (!exists(o)) return say("The other lead isn't around right now");
            put(o, ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(me(), vec(0, 2.5f, 0)));
            say("Here they are");
        }),
    });
}
void rebuildOutfits() {
    auto& p = g_pages[OUTFITS];
    p.rows.clear();
    p.rows.push_back(job("Save what I wear", "Kept until you close the game.", [] {
        const uint32_t o = outfitSave(me());
        if (!o) return say("The game could not save that");
        g_looks.push_back({freeName("Outfit", [](const std::string& n) { return std::any_of(g_looks.begin(), g_looks.end(), [&](const Look& l) { return l.name == n; }); }), o});
        say(g_looks.back().name + " saved");
        rebuildOutfits();
    }));
    if (!g_looks.empty()) p.rows.push_back(head("Your outfits"));
    for (const Look& l : g_looks)
        p.rows.push_back(numbered(job(l.name, "R renames it, Delete removes it.", [l] { rememberFirstLook(); say(outfitApply(me(), l.id) ? l.name + " on" : "The game would not put that on you"); }), size_t(&l - g_looks.data())));
}
void rebuildCars() {
    auto& p = g_pages[GARAGE];
    p.rows.clear();
    p.rows.push_back(action("Save this vehicle", "With its paint, wheels and every other part.", [] { saveCar(); rebuildCars(); }));
    if (!g_cars.empty()) p.rows.push_back(head("Saved vehicles"));
    for (const Car& c : g_cars) p.rows.push_back(numbered(job(c.name, "R renames it, Delete removes it.", [c] { spawnCar(c); }), size_t(&c - g_cars.data()))), p.rows.back().pic = pictureOf(vm::native::vehicles, c.key);
}
void rebuildLoadouts() {
    auto& p = g_pages[LOADOUTS];
    p.rows.clear();
    p.rows.push_back(action("Save my weapons", "", [] {
        Loadout l{freeName("Loadout", [](const std::string& n) { return std::any_of(g_loadouts.begin(), g_loadouts.end(), [&](const Loadout& o) { return o.name == n; }); }), held()};
        if (l.guns.empty()) return say("You have no weapons to save");
        say(fmt("%s saved, %d weapons", l.name.c_str(), int(l.guns.size())));
        g_loadouts.push_back(std::move(l)), touch(), rebuildLoadouts();
    }));
    if (!g_loadouts.empty()) p.rows.push_back(head("Your loadouts"));
    for (const Loadout& l : g_loadouts) p.rows.push_back(numbered(job(l.name, fmt("%d weapons. R renames it, Delete removes it.", int(l.guns.size())), [l] { giveLoadout(l); }), size_t(&l - g_loadouts.data())));
}
void rebuildNear() {
    auto& p = g_pages[NEARBY];
    p.rows.clear();
    const Vector3 here = at(mover());
    std::vector<std::pair<float, const PlaceRow*>> v;
    for (const PlaceRow& r : kPlace) v.push_back({std::hypot(r.x - here.x, r.y - here.y), &r});
    std::partial_sort(v.begin(), v.begin() + 25, v.end());
    for (int i = 0; i < 25; i++) {
        const PlaceRow* r = v[size_t(i)].second;
        const float d = v[size_t(i)].first;
        p.rows.push_back(valued(job(r->name, r->area, [r] { goTo(vec(r->x, r->y, r->z), r->name); }), [d] { return d < 1000 ? fmt("%.0f m", d) : fmt("%.1f km", d / 1000); }));
    }
}

int objectsPage() {
    auto needProp = [] { if (prop()) return true; say("Place an object first"); return false; };
    const int all = searchable(shelf("Place an object", kObject, {}, [](const ModelRow* m) {
        Row r = job(m->name, "", [m] { spawnProp(m); });
        r.id = fmt("object/%llx", (unsigned long long)m->key);
        return r;
    }), "objects");
    auto cycle = [](int by) { if (!g_props.empty()) g_prop = (g_prop + by + int(g_props.size())) % int(g_props.size()); };
    Row which = valued(action("Selected", "Left and Right go through what you placed.", [cycle] { cycle(1); }), [] { return prop() ? prop()->name : std::string("None"); });
    which.stepped = cycle;
    static int moveAt = 1;
    static const float kMove[] = {0.05f, 0.25f, 1.f, 5.f};
    auto mover3 = [needProp](const char* label, int axis) {
        Row r = action(label, "Left and Right move it by the step.", nullptr);
        r.stepped = [needProp, axis](int by) {
            if (!needProp()) return;
            const Entity e = prop()->e;
            Vector3 p = at(e);
            const Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(me());
            const float k = kMove[moveAt] * float(by);
            if (axis == 0) p.x += f.y * k, p.y -= f.x * k;
            if (axis == 1) p.x += f.x * k, p.y += f.y * k;
            if (axis == 2) p.z += k;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e, p, FALSE, FALSE, FALSE, 0.f);
        };
        return r;
    };
    Row turn = action("Turn", "Left and Right turn it.", nullptr);
    turn.stepped = [needProp](int by) { if (needProp()) ENTITY::SET_ENTITY_HEADING(prop()->e, std::fmod(ENTITY::GET_ENTITY_HEADING(prop()->e) + 360.f - 5.f * float(by), 360.f)); };
    const int edit = addPage("Selected object", {
        std::move(which),
        action("Pick up or put down", "Carry it where you look.", [needProp] { if (g_carry.valid()) return putDown(false); if (needProp()) pickUp(prop()->e, true); }),
        choice("Carry distance", "", &S.reach, nums(kReach, "%.0f m")),
        choice("Step", "", &moveAt, nums(kMove, "%.2f m"), nullptr, false),
        mover3("Left or right", 0), mover3("Nearer or farther", 1), mover3("Up or down", 2), std::move(turn),
        action("Put on the ground", "", [needProp] { if (needProp()) OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(prop()->e, TRUE, FALSE); }),
        valued(action("Fixed in place", "Off: it can fall and be knocked over.", [needProp] {
            if (needProp()) prop()->frozen = !prop()->frozen, ENTITY::FREEZE_ENTITY_POSITION(prop()->e, prop()->frozen);
        }), [] { return prop() ? prop()->frozen ? "Yes" : "No" : "-"; }),
        action("Remove it", "", [needProp] {
            if (!needProp()) return;
            if (g_carry == prop()->e) g_carry = Entity{};
            removeEntity(prop()->e), g_props.erase(g_props.begin() + g_prop), g_prop = int(g_props.size()) - 1;
        }),
    });
    return addPage("Objects", {
        link("Place an object", all, fmt("%d of them, with their own search.", int(std::size(kObject)))),
        link("Selected object", edit, "Move, turn and remove what you placed."),
        action("Grab what I aim at", "A person or vehicle. Again to put it down.", [] {
            if (g_carry.valid()) return putDown(false);
            const Entity t = aimed();
            if (t.valid()) pickUp(t, false); else say("Aim at a person or vehicle first");
        }),
        action("Throw what I carry", "", [] { if (g_carry.valid()) putDown(true); else say("You carry nothing"); }),
        action("Remove all objects", "Everything you placed.", [] {
            const int n = int(g_props.size());
            for (const Prop& p : g_props) removeEntity(p.e);
            g_props.clear(), g_prop = -1, g_carry = Entity{};
            say(fmt("%d removed", n));
        }),
    });
}
int itemsPage() {
    static const int kCount[] = {1, 5, 10, 25, 100};
    std::vector<Row> top{choice("How many", "", &S.itemCount, {"1", "5", "10", "25", "100"}), head("Items")};
    return searchable(shelf("Items", kItem, std::move(top), [](const ModelRow* m) {
        Row r = job(m->name, "Goes into your save.", [m] { say(giveItem(me(), uint32_t(m->key), kCount[S.itemCount]) ? fmt("%s added", m->name) : fmt("The game refused %s (you may have it already)", m->name)); });
        r.id = fmt("item/%08x", uint32_t(m->key));
        return r;
    }), "items");
}
int sandboxPage() {
    return addPage("Sandbox", {
        action("Shockwave", "Throws everything around you away. Good on a hotkey.", shockwave),
        toggle("Force field", "Keeps people and vehicles 7 m away.", &S.field, nullptr, false),
        toggle("Black hole", "Where you look, 20 m ahead, when you switch it on.", &S.hole, [](bool on) {
            float d[3];
            const Vector3 p = at(mover());
            if (on && lookDir(p, d)) g_hole = vec(p.x + d[0] * 20, p.y + d[1] * 20, p.z + 6);
        }, false),
        toggle("Car cannon", "Each shot launches a car. The last 8 stay.", &S.carGun, nullptr, false),
        toggle("Meteor shower", "Explosions around you, none closer than 18 m.", &S.meteors, nullptr, false),
        toggle("Riot", "People within 60 m fight each other.", &S.riot, nullptr, false),
        toggle("Everyone runs from you", "", &S.flee, nullptr, false),
    });
}
int viewPage() {
    return addPage("Camera and overlays", {
        toggle("Free camera", "WASD, Space, Ctrl and Shift fly it, Q and E zoom. You stay where you are.", &S.freecam, nullptr, false),
        action("Bring me to the camera", "", [] {
            if (!g_camOn) return say("The free camera is off");
            const Vector3 c = g_camPos;
            S.freecam = false;
            later([c] { WAIT(50); goTo(vec(c.x, c.y, c.z), "Here you are"); });
        }),
        toggle("Info line", "Frame rate, position and time.", &S.info),
        toggle("Crosshair dot", "", &S.dot),
        toggle("Show people", "Outlines within 100 m, attackers in red.", &S.espPeds),
        toggle("Show vehicles", "Names and distance within 150 m.", &S.espCars),
        toggle("Thermal vision", "", &S.thermal, [](bool on) { vh::invoke<void>(0xC9A1158E603136A2ull, on ? TRUE : FALSE); }, false),
        toggle("Night vision", "", &S.night, [](bool on) {
            if (on) GRAPHICS::SET_TRANSITION_TIMECYCLE_MODIFIER(int(joaat("EquipmentNightVision")), 0.f); else GRAPHICS::CLEAR_TIMECYCLE_MODIFIER();
        }, false),
    });
}
int moreWeather() {
    std::vector<Row> rows;
    for (const WeatherType& w : kWeatherTypes) {
        const char* n = w.name;
        std::string l = lower(n);
        std::replace(l.begin(), l.end(), '_', ' ');
        l[0] = char(toupper(uint8_t(l[0])));
        Row r = action(l, "Stays until you set Weather to Game default.", [n, l] { S.weather = 0, g_moreWeather = n, setWeather(), touch(), say(l); });
        r.id = std::string("weather/") + n;
        rows.push_back(std::move(r));
    }
    return searchable(addPage("More weather", std::move(rows)), "weather");
}

// ---- 1.2 -----------------------------------------------------------------------------------------------------------------
int g_nudge[2] = {0, 0};
extern int g_dashMove[2];
std::vector<std::string> dashNames();
int speedPage() {
    auto nudge = [](const char* label, int* what) {
        Row r = valued(action(label, "Left and Right move it. Enter puts it back.", [what] { *what = 0, touch(); }), [what] { return fmt("%+d", *what); });
        r.stepped = [what](int by) { *what = std::clamp(*what + 3 * by, -1800, 1800), touch(); };
        return r;
    };
    return addPage("Speedometer", {
        toggle("Speedometer", "In vehicles.", &S.speedo),
        choice("Show", "Map: the small one, as in a maps app. Gauges: the dashboard of the car you are in, with revs, gear and fuel.", &S.speedShow, {"Map", "Gauges", "Both"}),
        choice("Speed unit", "Boats and aircraft show knots.", &S.mph, {"km/h", "mph"}),
        toggle("Speed limit sign", "The game has no list of limits, so this goes by the road: motorway, lanes, in town or not. Your speed turns red above it.", &S.limit),
        head("Gauges"),
        choice("Design", "Every vehicle has its own. Or one of the designs for all of them; aircraft keep theirs.", &S.dashLook, dashNames()),
        choice("Gauges place", "", &S.dashAt, {"Bottom right", "Bottom middle"}),
        choice("Gauges size", "", &S.dashSize, {"Small", "Medium", "Large", "Very large"}),
        nudge("Move gauges sideways", &g_dashMove[0]), nudge("Move gauges up or down", &g_dashMove[1]),
        head("On the map"),
        choice("Place", "", &S.speedAt, {"On the map", "Beside the map", "Bottom right"}),
        choice("Map size", "As in the game's own settings, for Beside the map.", &S.mapSize, {"Normal", "Large"}),
        choice("Size", "", &S.speedSize, {"Small", "Medium", "Large"}),
        choice("Look", "", &S.speedLook, {"Light", "Dark"}),
        nudge("Move sideways", &g_nudge[0]), nudge("Move up or down", &g_nudge[1]),
    });
}
int hotkeyOf(const std::string& id);
void openPage(int page);
bool bindable(int vk);
std::string keyName(int vk);
extern std::map<int, std::string> g_hotkeys;
extern std::string g_bindRow;
void ask(const std::string& s);
int gearboxPage() {
    auto keyRow = [](const char* label, const char* id) {
        return valued(action(label, "Enter, then press the key you want.", [id] {
            g_bindRow = id;
            ask("Press a key. Backspace removes it, Esc cancels.");
        }), [id] { const int k = hotkeyOf(id); return k ? keyName(k) : std::string("None"); });
    };
    Row mode = choice("Shifting", "Manual: you change gear. The gear and the revs show on the speedometer and the gauges.", &S.manual, {"Automatic", "Manual"}, [](int on) {
        if (!on) return;
        const std::pair<const char*, int> keys[] = {{"Gearbox/Shift up", VK_PRIOR}, {"Gearbox/Shift down", VK_NEXT}};
        for (auto& [id, vk] : keys) if (!hotkeyOf(id) && !g_hotkeys.count(vk)) g_hotkeys[vk] = id;
        S.speedo = true, touch();
    });
    return addPage("Gearbox", {
        std::move(mode),
        keyRow("Key to shift up", "Gearbox/Shift up"), keyRow("Key to shift down", "Gearbox/Shift down"), keyRow("Key for neutral", "Gearbox/Neutral"),
        choice("On a pad", "", &S.padShift, {"Off", "Right and left stick click"}),
        choice("Shift time", "How long the clutch is open while a gear changes.", &S.shiftTime, {"None", "Quick", "Slow"}),
        choice("When you stop", "In neutral, the gas pulls away in first. Holding the brake still backs up.", &S.stopGear, {"Neutral", "First gear", "Stay in gear"}),
        head("By hand"),
        action("Shift up", "", [] { shift(1); }), action("Shift down", "Below first is neutral. Refused when the engine would turn too fast.", [] { shift(-1); }),
        action("Neutral", "From any gear. Again, or shifting up, puts it back in a gear that fits the speed.", neutral),
    });
}
void rebuildOwned() {
    const bool read = syncOwned();
    auto& p = g_pages[OWNED];
    p.rows.clear();
    const Owned* last = nextToCall();
    p.rows.push_back(action("Call the last one", last ? "Your " + last->name + "." : "", [] { later(callMine); }));
    if (last) p.rows.back().pic = pictureOf(vm::native::vehicles, last->key);
    Row how = choice("How it comes", "Delivered: ScooterBros brings the real one, free: Marlin pays its $1 back, and your credits stay. At once: it is put beside you, or a copy when it isn't out in the world.", &S.callAtOnce, {"Delivered", "At once"}, [](int) { touch(); });
    p.rows.push_back(std::move(how));
    if (!g_owned.empty()) p.rows.push_back(head("Your vehicles"));
    for (const Owned& o : g_owned) {
        const uint32_t s = o.serial;
        p.rows.push_back(numbered(valued(job(o.name, std::string(o.owner == 0x072B3FF4u ? "Jason's. " : o.owner == 0xD058819Fu ? "Lucia's. " : "") + (o.wrecked ? "It is wrecked and comes repaired. " : "") + "R renames it.", [s] { callOwned(s); }), slowly([s, broken = o.wrecked, held = o.recover] {
            const Vehicle v = ownedOut(s);
            if (!v.valid()) return std::string(broken ? "Wrecked" : held ? "Impounded" : "Parked");
            const float d = dist(at(v), at(me()));
            return v == myVehicle() ? std::string("You are in it") : d < 1000 ? fmt("%.0f m", d) : fmt("%.1f km", d / 1000);
        })), size_t(&o - g_owned.data())));
        p.rows.back().pic = pictureOf(vm::native::vehicles, o.key);
    }
    if (g_owned.empty()) p.rows.push_back(text(read ? "You have no vehicles of your own yet" : "Your vehicles can't be read right now", read ? "" : "Open this page again in a moment, or drive one of them once."));
}
bool showing(int page) { return !g_stack.empty() && std::find(g_stack.begin(), g_stack.end(), page) != g_stack.end(); }
std::string onText(bool on, const std::string& other = "") { return on ? "On" : other; }

void rebuildShop() {
    auto& p = g_pages[SHOP];
    p.rows.clear(), p.noun.clear();
    p.title = g_shop.ready ? "Mod shop: " + g_shop.name : "Mod shop";
    if (!myVehicle().valid()) return p.rows.push_back(text("Get in a vehicle first"));
    if (!g_shop.ready) return p.rows.push_back(text("Reading its parts\xE2\x80\xA6"));
    if (g_shop.slots.empty()) return p.rows.push_back(text("The game has no parts for this one"));
    p.noun = "parts";
    p.rows.push_back(into("Search parts", "Tab does the same.", [] { openSearch(SHOP); }));
    p.rows.push_back(job("Full upgrade", "The best engine, brakes, gearbox, suspension and the rest. Its looks stay.", shopUpgrade));
    p.rows.push_back(job("Back to how it was", "Before the first change you made here.", shopBack));
    p.rows.push_back(head("Parts"));
    for (const char* g : {"Performance", "Body", "Paint & Wraps", "Wheels & Tires", "Lights", "Windows & Interior", "Police & Emergency", "Plates", "Advanced"}) {
        int n = 0;
        for (auto& [s, ids] : g_shop.slots) n += !strcmp(slotInfo(s)->group, g);
        if (n) p.rows.push_back(into(g, "", [g] { g_shopGroup = g, openPage(SHOPGROUP); }));
    }
}
void openShop() {
    if (g_shop.ready && g_shop.v == myVehicle()) return rebuildShop();
    g_shop = Shop{};
    if (myVehicle().valid()) later(loadShop);
    rebuildShop();
}
void rebuildShopGroup() {
    auto& p = g_pages[SHOPGROUP];
    p.rows.clear(), p.cursor = p.top = 0, p.title = g_shopGroup;
    std::vector<std::pair<const PartSlot*, size_t>> v;
    for (auto& [s, ids] : g_shop.slots) if (g_shopGroup == slotInfo(s)->group) v.push_back({slotInfo(s), ids.size()});
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first < b.first; });
    for (auto& [s, n] : v) {
        const uint32_t id = s->id;
        Row r = into(s->name, fmt("%d parts", int(n)), [id] { g_shopSlot = id, openPage(SHOPSLOT); });
        r.value = [id] { const uint32_t on = onIn(id); const char* n = on ? partName(on) : nullptr; return std::string(n ? n : on ? "Factory" : ""); };
        p.rows.push_back(std::move(r));
    }
}
Row shopRow(uint32_t slot, uint32_t part) {
    return valued(job(partName(part), "", [slot, part] { shopFit(slot, part); }), [part] { return onText(has(shopNow(), part)); });
}
void rebuildShopSlot() {
    auto& p = g_pages[SHOPSLOT];
    p.rows.clear(), p.cursor = p.top = 0;
    const uint32_t slot = g_shopSlot;
    p.title = slotInfo(slot)->name, p.noun = lower(p.title);
    p.rows.push_back(job("Take off what is on", "", [slot] { shopOff(slot); }));
    p.rows.push_back(head("Parts"));
    for (uint32_t part : g_shop.slots[slot]) {
        if (has(shopNow(), part)) p.cursor = int(p.rows.size());
        p.rows.push_back(shopRow(slot, part));
    }
}

std::string gunOn(const WmSlot* s) {
    const GunPart* on = onGun(g_gun, s->slot);
    if (!on) {
        if (s->finish || s->palette >= 0) return "";
        for (int i = 0; i < s->count; i++) if (kWmParts[s->first + i].flags & 1) return "Standard";
        return "None";
    }
    for (const GunChoice& c : choicesFor(*s)) if (c.item == on->item) return c.name;
    return "Its own";
}
std::string kindOf(const WmSlot* s, bool region) {
    const std::string k = kWmKinds[s->kind];
    const size_t bar = k.find('|');
    return region ? k.substr(0, bar) : k.substr(bar + 1);
}
Row gunSlotRow(const WmSlot* s, const std::string& label) {
    Row r = into(label, "", [s] { g_gunSlot = s, openPage(GUNSLOT); });
    const std::string on = gunOn(s);
    r.value = [on] { return on; };
    return r;
}
std::vector<const WmSlot*> gunSlots() {
    std::vector<const WmSlot*> v;
    if (const WmWeapon* w = gunInfo(g_gun.weapon)) for (int i = 0; i < w->count; i++) v.push_back(&kWmSlots[w->first + i]);
    return v;
}
void rebuildGun() {
    auto& p = g_pages[GUN];
    p.rows.clear(), p.title = "Attachments";
    if (!g_gun.weapon) return p.rows.push_back(text(g_gunWhy.empty() ? "Reading your weapon\xE2\x80\xA6" : g_gunWhy));
    p.title = gunName(g_gun.weapon);
    std::vector<std::string> regions;
    for (const WmSlot* s : gunSlots()) {
        const std::string region = kindOf(s, true);
        if (region == "Parts") p.rows.push_back(gunSlotRow(s, kindOf(s, false)));
        else if (std::find(regions.begin(), regions.end(), region) == regions.end()) regions.push_back(region);
    }
    for (const std::string& r : regions) p.rows.push_back(into(r, "Colours and finishes. The game lets each be set once per weapon.", [r] { g_gunRegion = r, openPage(GUNREGION); }));
    p.rows.push_back(head("Ready-made sets"));
    p.rows.push_back(job("Best handling", "The parts with the most of it.", [] { gunBest(1); }));
    p.rows.push_back(job("Best accuracy", "The parts with the most of it.", [] { gunBest(2); }));
    p.rows.push_back(job("Best range", "The parts with the most of it.", [] { gunBest(3); }));
    p.rows.push_back(job("Standard parts", "As the weapon comes.", [] { gunBest(0); }));
}
void openGun() {
    g_gun = Gun{}, g_gunWhy.clear();
    later(loadGun);
    rebuildGun();
    g_pages[GUN].cursor = g_pages[GUN].top = 0;
}
void rebuildGunRegion() {
    auto& p = g_pages[GUNREGION];
    p.rows.clear(), p.title = g_gunRegion;
    for (const WmSlot* s : gunSlots()) if (kindOf(s, true) == g_gunRegion) p.rows.push_back(gunSlotRow(s, kindOf(s, false)));
}
void rebuildGunSlot() {
    auto& p = g_pages[GUNSLOT];
    const WmSlot* s = g_gunSlot;
    p.rows.clear(), p.title = kindOf(s, false), p.noun = lower(p.title);
    const GunPart* now = onGun(g_gun, s->slot);
    p.cursor = p.top = 0;
    p.rows.push_back(job(s->finish || s->palette >= 0 ? "The game's own" : "Nothing", "Takes off what is on.", [s] { gunOff(s); }));
    p.rows.push_back(head(s->finish || s->palette >= 0 ? "Finishes" : "Parts"));
    for (const GunChoice& c : choicesFor(*s)) {
        const bool on = now && now->item == c.item;
        if (on) p.cursor = int(p.rows.size());
        p.rows.push_back(valued(job(c.name, c.stats, [s, c] { gunFit(s, c.item, c.name); }), [on] { return onText(on); }));
    }
}
// Called once, before the pages are made.
void changingPages() {
    g_pages[SHOP].all = [] {
        std::vector<Row> out;
        for (auto& [slot, ids] : g_shop.slots) for (uint32_t part : ids) { Row r = shopRow(slot, part); r.hint = slotInfo(slot)->name; out.push_back(std::move(r)); }
        return out;
    };
    g_pages[SHOPSLOT].all = [] { return std::vector<Row>(g_pages[SHOPSLOT].rows.begin() + 2, g_pages[SHOPSLOT].rows.end()); };
    g_pages[GUNSLOT].all = [] { return std::vector<Row>(g_pages[GUNSLOT].rows.begin() + 2, g_pages[GUNSLOT].rows.end()); };
    g_refresh = [] {  // after a job changed something these pages show
        if (showing(SHOP)) rebuildShop();
        if (!showing(GUN)) return;
        rebuildGun();
        if (showing(GUNREGION)) rebuildGunRegion();
        if (showing(GUNSLOT) && g_gunSlot) { const int c = g_pages[GUNSLOT].cursor, t = g_pages[GUNSLOT].top; rebuildGunSlot(), g_pages[GUNSLOT].cursor = c, g_pages[GUNSLOT].top = t; }
    };
}
