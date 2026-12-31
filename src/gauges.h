// The gauges in the game: which car, what its engine does, and drawing them. The painting is in dash.h, the designs in dash_cars.h.
// Included by marlin.cpp, inside its namespace, in front of the overlays.
#pragma once

int g_dashMove[2] = {0, 0};
const float kDashSizes[] = {0.72f, 0.86f, 1.f, 1.25f};
std::vector<std::string> dashNames() {
    std::vector<std::string> v{"The car's own"};
    for (const dash::Look& l : dash::kLooks) v.push_back(l.name);
    return v;
}

// ---- the engine, only read ---------------------------------------------------------------------------------------------
struct Motor {
    bool ok = false;
    float revs = 0, red = 0;   // thousands a minute
    int gears = 0;
    std::string gear;
};
Motor motorOf(Vehicle v) {
    Motor m;
    if (!v.valid() || !boxCode()) return m;
    const uint32_t ecs = ecsOf(v);
    if (!ecs || component(0x575280, ecs)) return m;
    uint8_t *trans = component(0x5056860, ecs), *drive = component(0x50572a0, ecs), *engine = nullptr, t[0x100], e[0x80];
    if (!sane(trans) || !sane(drive) || !memRead(trans + 0x10, t, sizeof t) || !memRead(drive + 0xf0, &engine, 8) || !sane(engine) || !memRead(engine, e, sizeof e)) return m;
    const float rpm = at<float>(e, 0x34) * 9.5492966f, red = at<float>(e, 0x70) * 9.5492966f;
    if (!std::isfinite(rpm) || !std::isfinite(red) || rpm < 0 || rpm > 40000 || red < 1000 || red > 25000) return m;
    const int cur = at<int>(t, 0xc4), count = at<int>(t, 0xd4), first = at<int>(t, 0xe8), reverse = at<int>(t, 0xe4);
    m.ok = true, m.revs = rpm / 1000, m.red = red / 1000;
    if (count > 0 && count <= 16 && first >= 0 && first < count) {
        m.gears = count - first;
        m.gear = cur == reverse && reverse >= 0 ? "R" : cur < first ? "N" : std::to_string(std::min(9, cur - first + 1));
    }
    return m;
}

// The headlights: 0 off, 1 low beam, 2 high beam. The game keeps named switches for each vehicle; this asks two of them, with
// its own function.
int beamsOf(Vehicle v) {
#ifdef MARLIN_SIM
    return getenv("BEAMS") ? atoi(getenv("BEAMS")) : 0;
#else
    static int ok = 0;
    if (!ok) {
        static const uint8_t get[16] = {0x89, 0xc8, 0x25, 0, 0, 0x3e, 0, 0x3d, 0, 0, 4, 0, 0x75, 0x3a, 0x81, 0xe1}, ask[16] = {0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x89, 0xce, 0x89, 0xd1, 0xe8, 0xd1, 1, 0, 0, 0x83};
        ok = boxCode() && codeIs(0x4e9dbe0, get, 16) && codeIs(0x6bd00, ask, 16) ? 1 : -1;
        logf(ok > 0 ? "headlights: ready" : "headlights: off, the game's code is not the one it knows");
    }
    if (ok < 0 || !v.valid()) return 0;
    const uint32_t ecs = ecsOf(v);
    uint8_t* c = ecs ? component(0x4e9dbe0, ecs) : nullptr;
    if (!sane(c)) return 0;
    const auto on = [&](uint32_t name) { return reinterpret_cast<bool (*)(uint8_t*, uint32_t)>(reinterpret_cast<uint8_t*>(getGameBase()) + 0x6bd00)(c, name); };
    return on(0xE3A0BAC9) ? 2 : on(0xC6A2C4F2) ? 1 : 0;
#endif
}

// ---- painting, on a thread of its own: some 50 ms that no frame should wait for ----------------------------------------------
struct Workshop {
    std::mutex lock;
    HANDLE thread = nullptr;
    std::atomic<bool> stop{false};
    dash::Car order;
    int asked = 0, done = 0;
    std::shared_ptr<dash::Face> face;
    int texture = -1;
} g_dash;
DWORD WINAPI dashThread(void*) {
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &in, nullptr) != Gdiplus::Ok) return 0;
    {
        dash::Fonts fonts;
        int textures[2] = {-1, -1}, turn = 0;
        while (!g_dash.stop) {
            dash::Car car;
            int job = 0;
            {
                std::lock_guard<std::mutex> l(g_dash.lock);
                if (g_dash.asked != g_dash.done) job = g_dash.asked, car = g_dash.order;
            }
            if (!job) { Sleep(20); continue; }
            auto face = std::make_shared<dash::Face>(dash::Painter(car, fonts).paint());
            int& tex = textures[turn ^= 1];
            if (tex < 0) tex = createTextureFromPixels(face->pixels.data(), face->w, face->h);
            else setTexturePixels(tex, face->pixels.data(), face->w, face->h);
            face->pixels = {};
            std::lock_guard<std::mutex> l(g_dash.lock);
            g_dash.done = job, g_dash.face = face, g_dash.texture = tex;
        }
    }
    Gdiplus::GdiplusShutdown(token);
    return 0;
}
void dashEnd() {
    g_dash.stop = true;
    if (g_dash.thread) WaitForSingleObject(g_dash.thread, 3000), CloseHandle(g_dash.thread), g_dash.thread = nullptr;
}

// ---- drawing ------------------------------------------------------------------------------------------------------------
struct DashOut : dash::Out {
    float x, y, k, a;  // where, in the overlay's units; how large; how solid
    int texture;
    void poly(const float* q, int n, uint32_t c) override {
        float p[128];
        for (int i = 0; i < n && i < 64; i++) p[2 * i] = (x + q[2 * i] * k) * g_k / g_w, p[2 * i + 1] = (y + q[2 * i + 1] * k) * g_k / g_h;
        drawPoly(p, std::min(n, 64), (c & 0xFFFFFF00u) | uint32_t(float(c & 255) * a + .5f));
    }
    void part(const dash::Part& p, float px, float py, float w, float h, float o) override {
        drawImagePart(texture, p.sx, p.sy, p.sw, p.sh, (x + px * k) * g_k / g_w, (y + py * k) * g_k / g_h, w * k * g_k / g_w, h * k * g_k / g_h, o * a);
    }
};
// What is known of the vehicle you are in; asked for anew when it changes.
struct Ride {
    Vehicle v;
    bool gauges = false, air = false, boat = false;
    const dash::CarRow* row = nullptr;
    dash::LookId look = dash::CITY;
    std::string name;
    float top = 50;  // m/s
    ULONGLONG since = 0, slow = 0;
    float fuel = -1, health = 1;
    bool night = false;
    Motor first;     // the engine as it was found
    float speed = 0, revs = 0;
    std::string order;
    float shown = 0;
    ULONGLONG ready = 0, moved = 0;
    bool rest = false;
} g_ride;
void meet(Vehicle v) {
    Ride r;
    r.v = v, r.since = GetTickCount64();
    const uint64_t key = modelKey(v);
    const auto is = [&](uint64_t native) { return (vh::invoke<uint64_t>(native, key) & 0xFF) != 0; };
    r.air = is(0x6241EB3F464A92E9ull) || is(0x535078529427C5E3ull);
    r.boat = VEHICLE::IS_THIS_MODEL_A_BOAT(key) || is(0xB9874E62FB539C94ull);
    r.gauges = !is(0x3E120E8B03F73707ull) && !is(0xD7CA5AE9D45F5198ull);  // trains and bicycles have none
    std::string kind;
    const char* model = "";
    for (const VehRow& c : kVeh) if (c.key == key) { r.name = c.name, kind = c.cat, model = c.model; break; }
    for (const dash::CarRow& c : dash::kCars) if (!strcmp(c.model, model)) r.row = &c;
    r.look = r.row ? r.row->look : r.air ? dash::AVIATOR : r.boat ? dash::MARINE : dash::lookOfKind(kind);
    if (r.air) r.look = dash::AVIATOR;
    if (const size_t p = r.name.find(" ("); p != std::string::npos) r.name.resize(p);
    if (r.row && r.row->badge) r.name = r.row->badge;
    const float top = VEHICLE::GET_VEHICLE_ESTIMATED_MAX_SPEED(v);
    r.top = std::isfinite(top) && top > 3 && top < 400 ? top : r.air ? 120.f : 55.f;
    g_ride = r;
}
bool gaugesFit() { return g_ride.gauges && S.speedShow != 0; }
void drawGauges(Vehicle v, float w) {
    static ULONGLONG last = 0;
    const ULONGLONG now = GetTickCount64();
    const float dt = std::min(.1f, last ? float(now - last) / 1000 : 0.f);
    last = now;
    if (v != g_ride.v) meet(v);
    if (!gaugesFit()) return;
    Ride& r = g_ride;
    const Motor m = motorOf(v);
    if (m.ok && !r.first.ok) r.first = m;
    if (now >= r.slow) {
        r.slow = now + 500;
        alignas(16) float cap[4] = {}, level[4] = {};
        vh::invoke<void>(0x9D3825FF88C2ACF0ull, v, cap, level);
        r.fuel = std::isfinite(cap[0]) && std::isfinite(level[0]) && cap[0] > 0 && level[0] >= 0 ? std::min(1.f, level[0] / cap[0]) : -1;
        const float health = VEHICLE::GET_VEHICLE_ENGINE_HEALTH(v);  // 1 is a whole engine here, not 1000 as in GTA V
        r.health = std::isfinite(health) ? std::clamp(health, 0.f, 1.f) : 1;
        const int hour = CLOCK::GET_CLOCK_HOURS();
        r.night = hour >= 20 || hour < 6;
    }
    // Which dashboard that takes; a new one is painted when anything in it differs.
    const bool knots = r.air || r.boat;
    const float unit = knots ? 1.94384f : S.mph ? 2.23694f : 3.6f, scale = kDashSizes[S.dashSize] * g_k;
    dash::Car c;
    const bool own = S.dashLook <= 0 || S.dashLook > int(dash::LOOKS);
    const dash::LookId id = own || r.air ? r.look : dash::LookId(S.dashLook - 1);
    c.look = dash::dress(id, own || r.air ? r.row : nullptr);
    c.badge = r.name, c.mph = S.mph && !knots, c.knots = knots, c.altitude = r.air, c.night = r.night, c.fuel = r.fuel >= 0, c.revs = r.first.ok, c.gear = r.first.ok && r.first.gears > 1;
    dash::speedScale(r.top * unit, knots, &c.top, &c.step);
    if (r.first.ok) c.red = std::round(r.first.red * 10) / 10, dash::revScale(c.red, &c.revTop, &c.revStep);
    c.scale = scale;
    const std::string order = fmt("%llx %d %d%d%d%d%d%d %.0f %.1f %.3f", (unsigned long long)modelKey(v), int(id) * (own ? 1 : -1) - 1, c.mph, c.knots, c.night, c.fuel, c.revs, c.gear, c.top, c.red, c.scale);
    if (order != r.order && now - r.since > 250) {  // the engine is known a moment after getting in
        r.order = order;
        std::lock_guard<std::mutex> l(g_dash.lock);
        g_dash.order = c, g_dash.asked++;
        if (!g_dash.thread) g_dash.stop = false, g_dash.thread = CreateThread(nullptr, 0, dashThread, nullptr, 0, nullptr);
    }
    std::shared_ptr<dash::Face> face;
    int texture;
    {
        std::lock_guard<std::mutex> l(g_dash.lock);
        if (r.order.empty() || (r.ready == 0 && g_dash.done != g_dash.asked)) return;  // still the last car's
        face = g_dash.face, texture = g_dash.texture;
    }
    if (!face || texture < 0) return;
    if (!r.ready) r.ready = now, logf(fmt("gauges: %s, %s, to %.0f %s, red from %.1f, %d gears", r.name.c_str(), c.look.name, c.top, knots ? "knots" : S.mph ? "mph" : "km/h", c.revs ? c.red : 0.f, r.first.gears));
    r.shown = std::min(1.f, r.shown + dt / .25f);
    // What the needles show follows with a little weight.
    const float speed = ENTITY::GET_ENTITY_SPEED(v) * unit;
    r.speed += (speed - r.speed) * std::min(1.f, dt * 16), r.revs += ((m.ok ? m.revs : 0) - r.revs) * std::min(1.f, dt * 18);
    // Standing with no foot on the gas is neutral, whatever gear the game rests in (it is reverse).
    const float still = ENTITY::GET_ENTITY_SPEED(v);
    const bool go = keyDown('W') || PAD::IS_CONTROL_PRESSED(0, joaat("INPUT_VEH_ACCELERATE"));
    if (go || still > (r.rest ? .9f : .5f)) r.moved = now;
    r.rest = now - r.moved > (r.rest ? 0 : 200);
    dash::Live live;
    live.speed = r.speed, live.revs = r.revs, live.fuel = r.fuel < 0 ? 1 : r.fuel, live.health = r.health;
    live.height = r.air ? at(v).z * 3.28084f : 0;
    live.gear = !c.gear ? "" : S.manual && !g_gearText.empty() ? g_gearText : r.rest ? "N" : m.gear;
    live.beams = beamsOf(v);
    live.flash = m.ok && c.gear && m.revs > m.red * .955f;
    live.handbrake = !knots && PAD::IS_CONTROL_PRESSED(0, joaat("INPUT_VEH_HANDBRAKE"));
    if (const auto l = c.look.layout; (l == dash::SCREEN || l == dash::TRIO || l == dash::BIKE) && now - r.ready < 1100 && speed < 8) {  // the self-test of a modern car
        const float t = std::sin(float(now - r.ready) / 1100 * dash::kPi);
        live.speed = std::max(live.speed, c.top * t), live.revs = std::max(live.revs, c.revTop * t);
    }
    DashOut o;
    o.k = kDashSizes[S.dashSize], o.a = r.shown, o.texture = texture;
    const float dw = face->width * o.k, dh = face->height * o.k;
    o.x = (S.dashAt == 0 ? w - 40 - dw : (w - dw) / 2) + float(g_dashMove[0]), o.y = 1080 - 30 - dh + float(g_dashMove[1]) + (1 - r.shown) * 14;
    o.x = std::round(o.x * g_k) / g_k, o.y = std::round(o.y * g_k) / g_k;  // on whole pixels: sharp
    stall::note((o.x - 8) * g_k / g_w, (o.y - 8) * g_k / g_h, (dw + 16) * g_k / g_w, (dh + 16) * g_k / g_h);
    o.part({0, 0, std::ceil(face->width * face->scale), std::ceil(face->height * face->scale)}, 0, 0, std::ceil(face->width * face->scale) / face->scale, std::ceil(face->height * face->scale) / face->scale, 1);
    dash::live(*face, live, o);
    // With the map's speedometer off, the limit's sign stands beside the gauges.
    const int limit = S.limit && S.speedShow == 1 ? S.mph ? kLimits[g_limit].mph : kLimits[g_limit].kmh : 0;
    if (limit) {
        const float d = 40 * o.k, sx = o.x - d - 6, sy = o.y + dh - d - 14 * o.k, t = 4.8f * o.k;
        box(sx, sy, d, d, rgba(0xDB2F27, 1), d / 2), box(sx + t, sy + t, d - 2 * t, d - 2 * t, rgba(0xFFFFFF, 1), d / 2 - t);
        const std::string s = std::to_string(limit);
        const float size = (s.size() > 2 ? 15.f : 19.f) * o.k;
        write(s, sx + d / 2, sy + d / 2 - size * .68f, size, rgba(0x1D2024, 1), 1, 0);
    }
}
