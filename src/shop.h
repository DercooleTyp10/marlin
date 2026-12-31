// Marlin 1.2: the mod shop and weapon attachments. Included by marlin.cpp, inside its namespace, after drive.h.
//
// Which part belongs to which model, and the parts' and slots' names: Kerosene's data (MIT), in parts.h and attachments.inc.
// Fitting a weapon part goes the way Kerosene found (weaponmods.cpp, wallet.cpp; the add request by Maxello1): the game's own
// inventory transaction books the part into the gun's slot, then the game's own native puts it on.
#pragma once

// ---- the mod shop ------------------------------------------------------------------------------------------------------
constexpr uint64_t kSlotOfPart = 0xAC7E989CA0303B7Aull;  // (item) -> the slot it goes in
struct Shop {
    Vehicle v;
    bool ready = false;
    std::string name;
    std::map<uint32_t, std::vector<uint32_t>> slots;  // slot -> its parts, by name
} g_shop;
struct Stock { Vehicle v; std::vector<uint32_t> parts; };
std::vector<Stock> g_stock;  // what a vehicle had before the first change here
std::string g_shopGroup;
uint32_t g_shopSlot = 0;
std::function<void()> g_refresh;  // redraws the open page's rows; set with the menu

const char* partName(uint32_t id) {
    const PartName* e = std::end(kPartName);
    const PartName* p = std::lower_bound(std::begin(kPartName), e, id, [](const PartName& a, uint32_t b) { return a.id < b; });
    return p != e && p->id == id ? p->name : nullptr;
}
const PartSlot* slotInfo(uint32_t id) {
    for (const PartSlot& s : kPartSlot) if (s.id == id) return &s;
    return nullptr;
}
uint32_t slotOf(uint32_t part) {
    static std::map<uint32_t, uint32_t> known;
    const auto k = known.find(part);
    return k != known.end() ? k->second : known[part] = vh::invoke<uint32_t>(kSlotOfPart, uint64_t(part));
}
// "Stage 2" before "Stage 10".
bool byName(const std::string& a, const std::string& b) {
    size_t i = 0, k = 0;
    while (i < a.size() && k < b.size()) {
        if (isdigit(uint8_t(a[i])) && isdigit(uint8_t(b[k]))) {
            const int x = atoi(a.c_str() + i), y = atoi(b.c_str() + k);
            if (x != y) return x < y;
            while (i < a.size() && isdigit(uint8_t(a[i]))) i++;
            while (k < b.size() && isdigit(uint8_t(b[k]))) k++;
        } else if (tolower(uint8_t(a[i])) != tolower(uint8_t(b[k]))) return tolower(uint8_t(a[i])) < tolower(uint8_t(b[k]));
        else i++, k++;
    }
    return a.size() - i < b.size() - k;
}
void loadShop() {
    Vehicle v = myVehicle();
    g_shop = Shop{};
    if (!v.valid()) return g_refresh();
    const uint64_t key = modelKey(v);
    g_shop.v = v, g_shop.name = vehName(key);
    std::vector<uint32_t> all;
    for (const ModelParts& m : kModelParts)
        if (m.model == key) for (uint32_t i = 0; i < m.count; i++) all.push_back(kPartName[kModelPart[m.first + i]].id);
    if (!all.empty()) for (uint16_t i : kCommonPart) all.push_back(kPartName[i].id);
    std::map<uint32_t, std::vector<uint32_t>> slots;
    int n = 0;
    for (uint32_t id : all) {
        if ((++n & 255) == 0) WAIT(0);
        const uint32_t s = slotOf(id);
        if (s && s != id && slotInfo(s)) slots[s].push_back(id);
    }
    for (auto& [s, ids] : slots) std::stable_sort(ids.begin(), ids.end(), [](uint32_t a, uint32_t b) { return byName(partName(a), partName(b)); });
    if (myVehicle() != v) return g_shop = Shop{}, g_refresh();
    g_shop.slots = std::move(slots), g_shop.ready = true;
    logf(fmt("mod shop: %s, %d parts in %d slots", g_shop.name.c_str(), int(all.size()), int(g_shop.slots.size())));
    g_refresh();
}
const std::vector<uint32_t>& shopNow(bool fresh = false) {  // the parts on the vehicle, read four times a second at most
    static std::vector<uint32_t> now;
    static ULONGLONG next = 0;
    static Vehicle of;
    if (fresh || of != g_shop.v || GetTickCount64() >= next) next = GetTickCount64() + 250, of = g_shop.v, now = exists(g_shop.v) ? partsOf(g_shop.v) : std::vector<uint32_t>{};
    return now;
}
bool has(const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }
uint32_t onIn(uint32_t slot) {
    for (uint32_t p : shopNow()) if (p != slot && slotOf(p) == slot) return p;
    return 0;
}
bool shopCar(Vehicle* v) {
    if (!needVehicle(v)) return false;
    if (*v != g_shop.v) return say("Open the mod shop again: this is another vehicle"), false;
    for (const Stock& s : g_stock) if (s.v == *v) return true;
    const std::vector<uint32_t> now = partsOf(*v);
    if (now.empty()) return say("This vehicle's parts can't be read"), false;
    if (g_stock.size() > 8) g_stock.erase(g_stock.begin());
    g_stock.push_back({*v, now});
    return true;
}
// Puts PART on; what was in its slot comes off when the game leaves it there.
bool fitPart(Vehicle v, uint32_t slot, uint32_t part) {
    const std::vector<uint32_t> before = shopNow(true);
    if (!addVehiclePart(v, part)) return false;
    for (int i = 0; i < 12; i++) {
        WAIT(i ? 25 : 0);
        if (has(shopNow(true), part)) break;
    }
    if (!has(shopNow(), part)) return false;
    for (uint32_t p : before) if (p != part && p != slot && slotOf(p) == slot && has(shopNow(), p)) removeVehiclePart(v, p);
    shopNow(true);
    return true;
}
void shopFit(uint32_t slot, uint32_t part) {
    Vehicle v;
    if (!shopCar(&v)) return;
    const char* n = partName(part);
    say(fitPart(v, slot, part) ? fmt("%s on", n) : fmt("The game refused %s on this one", n));
}
void shopOff(uint32_t slot) {
    Vehicle v;
    if (!shopCar(&v)) return;
    const uint32_t p = onIn(slot);
    if (!p) return say("Nothing to take off here");
    const bool ok = removeVehiclePart(v, p);
    WAIT(50), shopNow(true);
    say(ok ? "Taken off" : "The game keeps this one on");
}
void shopBack() {
    Vehicle v;
    if (!needVehicle(&v)) return;
    const auto s = std::find_if(g_stock.begin(), g_stock.end(), [&](const Stock& x) { return x.v == v; });
    if (s == g_stock.end()) return say("Nothing was changed on this one");
    const std::vector<uint32_t> was = s->parts, now = partsOf(v);
    for (uint32_t p : now) if (!has(was, p)) removeVehiclePart(v, p);
    WAIT(0);
    for (uint32_t p : was) if (!has(now, p)) addVehiclePart(v, p);
    WAIT(50), shopNow(true);
    say("As it was before the mod shop");
}
void shopUpgrade() {
    Vehicle v;
    if (!shopCar(&v)) return;
    int on = 0, all = 0;
    for (const auto& [slot, ids] : g_shop.slots) {
        const PartSlot* i = slotInfo(slot);
        // Not nitrous, weight, drivetrain or the pro builds: those change more than how good it is.
        if (strcmp(i->group, "Performance") || slot == 0xCF237743 || slot == 0x9C0E774C || slot == 0x473253EA || slot == 0x46E7A30F) continue;
        uint32_t best = ids.back();
        int top = -1;
        for (uint32_t p : ids) {
            const std::string n = lower(partName(p));
            for (const char* w : {"stage ", "level ", "tier "})
                if (const size_t a = n.find(w); a != std::string::npos && atoi(n.c_str() + a + strlen(w)) > top) top = atoi(n.c_str() + a + strlen(w)), best = p;
        }
        all++, on += onIn(slot) == best || fitPart(v, slot, best);
    }
    say(all ? fmt("%d of %d upgrades on", on, all) : "The game lists no upgrades for this one");
}

// ---- weapon attachments ------------------------------------------------------------------------------------------------
#include "attachments.inc"

struct Rec {  // an item in the game's inventory, as its native gives it
    alignas(16) uint8_t b[128] = {};
    uint32_t u32(int o) const { uint32_t v; memcpy(&v, b + o, 4); return v; }
    uint32_t item() const { return u32(0x10); }
    uint32_t slot() const { return u32(0x24); }
    uint32_t kids() const { return u32(0x38); }
    bool on() const { return b[0x28] != 0; }
    bool parent() const { return u32(0x14) | u32(0x18) | u32(0x1C) | u32(0x20); }
};
struct Guid {
    uint64_t a = 0, b = 0;
    bool operator==(const Guid&) const = default;
};
Guid guidAt(const Rec& r, int o = 0) { Guid g; memcpy(&g, r.b + o, 16); return g; }
bool recOf(int inv, const Guid& g, Rec* r) {
    alignas(16) uint64_t k[4] = {g.a, g.b, 0, 0};
    *r = Rec{};
    return vh::invoke<BOOL>(0x3B546F7668FF1710ull, inv, k, r->b, FALSE) != FALSE;
}
bool kidOf(int inv, const Guid& g, uint32_t i, Rec* r) {
    alignas(16) uint64_t k[4] = {g.a, g.b, 0, 0};
    *r = Rec{};
    return vh::invoke<BOOL>(0xD4C7C4BB3265B7A0ull, inv, k, int(i), r->b) != FALSE;
}
void setOn(int inv, const Guid& g, bool on, uint32_t slot) {
    alignas(16) uint64_t k[4] = {g.a, g.b, 0, 0};
    vh::invoke<int>(0x7AD89F2F8CBCEE1Dull, inv, k, on ? TRUE : FALSE, slot);
}
int inventoryOf(Ped p) { return INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(p); }
int leadNow() {  // 1 Jason, 0 Lucia, -1 neither
    const uint64_t k = modelKey(me());
    return k == 0xFBF1DAE41545B75Dull ? 1 : k == 0x6B13B6B43F959856ull ? 0 : -1;
}
// Everything one lead carries. Which of the two branches is theirs shows in its wardrobe: the body in it, his or hers.
bool leadsThings(int inv, Guid* out) {
    static int hadInv = -1, hadLead = -1;
    static Guid had;
    const int lead = leadNow();
    Rec r;
    if (lead < 0) return false;
    if (inv == hadInv && lead == hadLead && recOf(inv, had, &r) && r.item() == 0x4F31C2D3u) return *out = had, true;
    alignas(16) uint64_t none[4] = {}, g[4] = {};
    if (!vh::invoke<BOOL>(0xE7A37576779202C1ull, inv, none, 0x350BCC77u, 0x3DABBFA7u, g)) return false;
    Guid root{g[0], g[1]};
    for (int up = 0; up < 16 && recOf(inv, root, &r) && r.parent(); up++) root = guidAt(r, 0x14);
    if (!recOf(inv, root, &r)) return false;
    int n = 0;
    for (uint32_t i = 0; i < r.kids() && i < 64; i++) {
        Rec c;
        if (!kidOf(inv, root, i, &c) || c.item() != 0x4F31C2D3u) continue;
        for (uint32_t k = 0; k < c.kids() && k < 256; k++) {
            Rec w;
            if (!kidOf(inv, guidAt(c), k, &w) || w.item() != 0x350BCC77u) continue;
            for (uint32_t m = 0; m < w.kids() && m < 8192; m++) {
                Rec e;
                if ((++n & 255) == 0) WAIT(0);
                if (!kidOf(inv, guidAt(w), m, &e) || (e.item() != 0x28B9713Fu && e.item() != 0xF31883A7u)) continue;
                if ((e.item() == 0x28B9713Fu) != (lead == 1)) break;
                hadInv = inv, hadLead = lead, had = guidAt(c);
                return *out = had, true;
            }
        }
    }
    return false;
}
struct GunPart { uint32_t item, slot, rootSlot; Guid g, parent; bool on; int depth; };
struct Gun { uint32_t weapon = 0; int inv = 0; Guid g; std::vector<GunPart> parts; };
const WmWeapon* gunInfo(uint32_t w) {
    for (const WmWeapon& g : kWmWeapons) if (g.weapon == w) return &g;
    return nullptr;
}
bool lockerSlot(uint32_t s) { return s == 0x7A78C04Du || s == 0xB0D77466u || s == 0x1D2757A5u; }
// The guns of a kind that you carry, the one in your hands first.
std::vector<Guid> copiesOf(int inv, const Guid& from, uint32_t weapon) {
    std::vector<std::pair<int, Guid>> found;
    struct Node { Guid g; int depth; };
    std::vector<Node> todo{{from, 0}};
    for (int seen = 0; !todo.empty() && seen < 30000;) {
        const Node n = todo.back();
        todo.pop_back();
        Rec cur;
        if (!recOf(inv, n.g, &cur) || cur.item() == 0x350BCC77u) continue;  // not through the wardrobe
        for (uint32_t i = 0; i < cur.kids() && i < 512; i++) {
            Rec c;
            if (!kidOf(inv, n.g, i, &c)) continue;
            if ((++seen & 255) == 0) WAIT(0);
            if (c.item() == weapon) { if (lockerSlot(c.slot())) found.push_back({c.on() ? 0 : 1, guidAt(c)}); }
            else if (c.kids() && n.depth < 6) todo.push_back({guidAt(c), n.depth + 1});
        }
    }
    std::stable_sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first < b.first; });
    std::vector<Guid> out;
    for (auto& f : found) out.push_back(f.second);
    return out;
}
void readParts(Gun* g) {
    g->parts.clear();
    struct Node { Guid g; int depth; uint32_t root; };
    std::vector<Node> todo{{g->g, 0, 0}};
    while (!todo.empty() && g->parts.size() < 256) {
        const Node n = todo.back();
        todo.pop_back();
        Rec cur;
        if (!recOf(g->inv, n.g, &cur)) continue;
        for (uint32_t i = 0; i < cur.kids() && i < 128; i++) {
            Rec k;
            if (!kidOf(g->inv, n.g, i, &k)) continue;
            const uint32_t root = n.depth ? n.root : k.slot();
            g->parts.push_back({k.item(), k.slot(), root, guidAt(k), n.g, k.on(), n.depth});
            if (n.depth < 2 && k.kids()) todo.push_back({guidAt(k), n.depth + 1, root});
        }
    }
}
// Seen on the gun: in its own slot, or hanging from what is there.
bool counts(const Gun& g, const GunPart& p) {
    const WmWeapon* w = gunInfo(g.weapon);
    if (!w || !w->baseSlot) return true;
    return p.depth ? p.rootSlot == w->baseSlot : p.slot == w->baseSlot;
}
const GunPart* onGun(const Gun& g, uint32_t slot) {
    for (const GunPart& p : g.parts) if (p.slot == slot && p.on && counts(g, p)) return &p;
    return nullptr;
}

#ifdef MARLIN_SIM
extern "C" __declspec(dllimport) int sim_book(uint32_t item, uint64_t a, uint64_t b, uint32_t slot);
int book(Ped, int, uint32_t item, const Guid& owner, uint32_t slot) { return sim_book(item, owner.a, owner.b, slot); }
bool slotOwner(Ped, uint32_t, uint32_t, const Gun&, Guid*) { return false; }
#else
// The game's own code for changing an inventory, by address: only on the build it was found in, only with its bytes unchanged.
struct Code { uint32_t rva; uint8_t b[12]; };
const Code kBook[] = {
    {0x00129270, {0x48, 0x89, 0xD0, 0x48, 0x85, 0xD2, 0x74, 0x0A, 0x89, 0xCA, 0x48, 0x89}},
    {0x050AB0D0, {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x17, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0}},
    {0x0526E340, {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x86, 0x8F, 0x1C, 0xFB, 0x48, 0x85}},
    {0x02EC2410, {0x48, 0x83, 0xEC, 0x28, 0x89, 0xD0, 0x48, 0x8D, 0x54, 0x24, 0x27, 0x44}},
    {0x008F8C70, {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81}},
    {0x02EBA520, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x48}},
    {0x015A4F20, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x18, 0x02, 0x00, 0x00}},
    {0x00BFE920, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48}},
    {0x00DAABA0, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xD6, 0x49, 0x8B}},
    {0x04D9C130, {0xE9, 0x1B, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},
    {0x011FC939, {0x8B, 0x05, 0x41, 0x04, 0x94, 0x09, 0x89, 0x02, 0xC3, 0xCC, 0xCC, 0xCC}},
    {0x02EC48AE, {0xC5, 0xF8, 0x28, 0x05, 0x4A, 0x20, 0xCF, 0x07, 0x48, 0x8D, 0x4C, 0x24}},
};
const Code kAdd[] = {
    {0x00B44D50, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0xB1, 0x00, 0x78}},
    {0x05A76220, {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC}},
    {0x03EA46A0, {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x50, 0x8B, 0x01, 0x48, 0x8D, 0x5C}},
    {0x03EA4B70, {0x48, 0x83, 0xEC, 0x28, 0x89, 0xCA, 0xB1, 0x01, 0xE8, 0xA3, 0x13, 0x01}},
    {0x055DB994, {0x45, 0x33, 0xC0, 0x33, 0xC9, 0x41, 0x8D, 0x50, 0x02, 0xE9, 0x52, 0x1B}},
    {0x0583D700, {0xE9, 0xAB, 0x3A, 0x2D, 0xFC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},
    {0x01B111B0, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x18, 0x02, 0x00, 0x00}},
    {0x04AA146A, {0x48, 0x8B, 0x0D, 0x67, 0x17, 0xE8, 0x05, 0xE8, 0xDA, 0x38, 0x0A, 0xFC}},
    {0x03C04879, {0x48, 0x8D, 0x0D, 0x60, 0xFC, 0xEC, 0x06, 0x48, 0x83, 0xC4, 0x30, 0x5E}},
};
template <size_t N> bool codeOk(const Code (&c)[N], int* state, const char* what) {
    if (*state) return *state > 0;
    *state = -1;
    if (getGameVersion() != kBuild) return logf(fmt("%s: off, another version of the game", what)), false;
    for (const Code& x : c) if (!codeIs(x.rva, x.b, 12)) return logf(fmt("%s: off, the game's code at %08X is not the one it knows", what, x.rva)), false;
    return *state = 1, true;
}
bool bookOk() { static int s = 0; return codeOk(kBook, &s, "attachments"); }
bool addOk() {
    static int s = 0;
    if (!s) {
        // The lock may be ViceHook's or VODKA's faster one: a jump there is fine.
        static const uint8_t lock[12] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28}, unlock[12] = {0x48, 0x8B, 0x01, 0xFF, 0x49, 0x10, 0x75, 0x2A, 0x49, 0xB8, 0x00, 0x00};
        for (auto& [rva, b] : {std::pair<uint32_t, const uint8_t*>{0x4B40, lock}, {0x04D9DAB0, unlock}}) {
            static const uint8_t jump[] = {0xE9}, far_[] = {0xFF, 0x25};
            if (!codeIs(rva, b, 12) && !codeIs(rva, jump, 1) && !codeIs(rva, far_, 2)) return s = -1, logf("attachments: the second way is off"), false;
        }
    }
    return codeOk(kAdd, &s, "attachments, second way");
}
template <class R, class... A> R game(uint32_t rva, A... a) { return reinterpret_cast<R (*)(A...)>(reinterpret_cast<uint8_t*>(getGameBase()) + rva)(a...); }
template <class T> T gameValue(uint32_t rva) { return *reinterpret_cast<const T*>(reinterpret_cast<uint8_t*>(getGameBase()) + rva); }
uint64_t swapped(uint64_t v) { return v << 32 | v >> 32; }
constexpr uint32_t kSlotSize = 0x38;
struct alignas(16) SlotList { uint32_t capacity = 4, count = 0; uint8_t* data = own; uint8_t own[4 * kSlotSize]; };
static_assert(offsetof(SlotList, data) == 8 && offsetof(SlotList, own) == 16);
struct Purse { uint32_t id = 0; uint64_t storage = 0, query = 0; };
bool purse(Ped p, Purse* out) {
    alignas(16) const Ped ref = p;
    const uint64_t e = game<uint64_t>(0x0526E340, &ref);
    uint32_t handle = 0;
    if (!e || !memRead(reinterpret_cast<void*>(e + 0x9C), &handle, 4) || !handle) return false;
    const uint64_t inv = game<uint64_t>(0x050AB0D0, handle);
    if (!inv || !memRead(reinterpret_cast<void*>(inv + 0x0C), &out->id, 4) || !memRead(reinterpret_cast<void*>(inv + 0x10), &out->storage, 8) || !memRead(reinterpret_cast<void*>(inv + 0x198), &out->query, 8)) return false;
    return out->query && game<uint32_t>(0x00129270, out->id, out->storage) != 0;
}
// The slots the game offers for ITEM; F gets each one's owner, kind, room and bytes.
template <class F> void offered(const Purse& p, uint32_t item, F f) {
    SlotList l;
    const bool found = game<uint8_t>(0x008F8C70, p.query, item, int64_t(1), &l, static_cast<void*>(nullptr), static_cast<void*>(nullptr)) != 0;
    for (uint32_t k = 0; found && l.data && k < l.count && k < 256; k++) {
        const uint8_t* s = l.data + k * kSlotSize;
        uint64_t o[2];
        uint32_t kind;
        int64_t room;
        memcpy(o, s, 16), memcpy(&kind, s + 0x30, 4), memcpy(&room, s + 0x20, 8);
        if (kind) f(Guid{swapped(o[0]), swapped(o[1])}, kind, room, s);
    }
    if (l.data && l.data != l.own) game<void>(0x04D9C130, static_cast<void*>(l.data));
}
bool slotOwner(Ped p, uint32_t item, uint32_t slot, const Gun& g, Guid* out) {
    Purse w;
    if (!bookOk() || !purse(p, &w)) return false;
    int64_t best = -1;
    offered(w, item, [&](const Guid& o, uint32_t kind, int64_t room, const uint8_t*) {
        if (kind == slot && room > best && std::any_of(g.parts.begin(), g.parts.end(), [&](const GunPart& q) { return q.g == o; })) best = room, *out = o;
    });
    return best >= 0;
}
int addRequest(int inv, uint32_t item, const Guid& owner, uint32_t slot) {
    struct Fields { uint32_t reason = 0xE4DF46D5u, zero[6] = {}, item = 0; int32_t count = 1; uint32_t parent[4] = {}, slot = 0, flags = 0, options = 0; uint64_t more = 0; } f;
    static_assert(offsetof(Fields, count) == 0x20 && offsetof(Fields, parent) == 0x24 && offsetof(Fields, slot) == 0x34 && offsetof(Fields, more) == 0x40);
    if (!addOk()) return -1;
    void* mutex = reinterpret_cast<uint8_t*>(getGameBase()) + 0x0AAD44E0;
    game<void>(0x4B40, mutex);
    int r = 1;
    void* manager = gameValue<void*>(0x0A922BD8);
    void* store = manager ? game<void*>(0x00B44D50, manager, inv) : nullptr;
    if (store && game<bool>(0x03EA4B70, f.reason)) {
        memcpy(f.parent, &owner, 16), f.item = item, f.slot = slot;
        alignas(16) uint8_t request[0x200] = {};
        game<void>(0x05A76220, static_cast<void*>(request));
        game<void>(0x03EA46A0, static_cast<const Fields*>(&f), static_cast<void*>(request));
        game<void>(0x055DB994);
        const uint32_t none = gameValue<uint32_t>(0x0AB3CD80);
        uint32_t id = none;
        game<void>(0x0583D700, store, &id, static_cast<const void*>(request), false);
        game<void>(0x00BFE920, static_cast<void*>(request));
        r = id == none;
    }
    game<void>(0x04D9DAB0, mutex);
    return r;
}
// 0 when the game took ITEM into OWNER's SLOT; 5 when it has no such slot.
int book(Ped p, int inv, uint32_t item, const Guid& owner, uint32_t slot) {
    Purse w;
    if (!bookOk()) return -3;
    if (!purse(p, &w)) return -2;
    alignas(16) uint8_t bytes[kSlotSize] = {};
    uint32_t kind = 0;
    int64_t room = 0;
    offered(w, item, [&](const Guid& o, uint32_t k, int64_t r, const uint8_t* s) { if (!kind && k == slot && o == owner) memcpy(bytes, s, kSlotSize), kind = k, room = r; });
    if (!kind) return 5;
    int result = 6;
    if (room > 0) {
        constexpr uint32_t reason = 0xBC9403C8u;
        const uint32_t none = gameValue<uint32_t>(0x0AB3CD80);
        uint32_t transaction = none;
        uint64_t tx = game<uint64_t>(0x02EC2410, w.query, reason, uint8_t(0), uint32_t(0));
        if (!tx) return 2;
        alignas(16) uint8_t change[0x200] = {}, id[16];
        memcpy(id, reinterpret_cast<uint8_t*>(getGameBase()) + 0x0ABB6900, 16);
        game<void>(0x02EBA520, static_cast<void*>(change), item, int64_t(1), static_cast<const uint8_t*>(bytes), kind, uint8_t(0), reason, static_cast<const uint8_t*>(id), uint64_t(0), uint8_t(1));
        game<void>(0x015A4F20, tx, static_cast<void*>(change), uint8_t(0));
        game<void>(0x00BFE920, static_cast<void*>(change));
        if (*reinterpret_cast<const uint32_t*>(tx + 0x16C)) game<void>(0x00DAABA0, w.query, &transaction, &tx);
        else (*reinterpret_cast<void (***)(uint64_t, uint32_t)>(tx))[3](tx, 1);
        result = transaction != none ? 0 : 3;
    }
    // Its slot holds a part already: the add request puts the new one beside it, and fitting takes the old one off.
    return result && addRequest(inv, item, owner, slot) == 0 ? 0 : result;
}
#endif

uint32_t heldGun() {
    alignas(16) uint32_t w[4] = {};
    vh::invoke<uint64_t>(0x465FE2ABC5781BB4ull, me(), &w[0], 0, FALSE);
    return w[0] == 0x5595784Fu ? 0 : w[0];
}
std::string gunName(uint32_t w) {
    for (const WeaponGroup& g : kWeapons) for (int i = 0; i < g.count; i++) if (g.weapons[i].key == w) return g.weapons[i].name;
    return "Weapon";
}
Gun g_gun;               // what the attachments page shows
std::string g_gunWhy;    // why it shows none
const WmSlot* g_gunSlot = nullptr;
std::string g_gunRegion;

void readGun(uint32_t weapon) {
    Gun g;
    g.weapon = weapon, g.inv = inventoryOf(me());
    g_gun = Gun{}, g_gunWhy.clear();
    Guid mine;
    if (!weapon) g_gunWhy = "Take a weapon in your hands first";
    else if (!gunInfo(weapon)) g_gunWhy = "Nothing fits the " + gunName(weapon);
    else if (leadNow() < 0) g_gunWhy = "Only Jason and Lucia keep weapon parts";
    else if (!g.inv || g.inv == -1 || !leadsThings(g.inv, &mine)) g_gunWhy = "Your weapons can't be read right now";
    else if (const auto c = copiesOf(g.inv, mine, weapon); c.empty()) g_gunWhy = "The game does not count this weapon as yours";
    else g.g = c[0], readParts(&g), g_gun = std::move(g);
}
void loadGun() { readGun(heldGun()), g_refresh(); }
struct GunChoice { uint32_t item; std::string name, stats; const WmPart* part; };
std::vector<GunChoice> choicesFor(const WmSlot& s) {
    std::vector<GunChoice> out;
    std::string aspect = kWmKinds[s.kind];
    aspect = aspect.substr(aspect.find('|') + 1);
    if (s.palette >= 0) {
        const WmPalette& p = kWmPalettes[s.palette];
        for (int i = 0; i < p.count; i++) {
            const WmFinish& f = kWmFinishes[p.first + i];
            std::string n = f.name;
            if (n.empty()) {
                n = aspect + " " + std::to_string(i + 1);
                for (const WmTone& t : kWmFinishTones) if (t.hash == f.hash) n = std::string(kWmTones[t.tone]) + " " + std::to_string(i + 1);
            }
            out.push_back({f.hash, n, "", nullptr});
        }
        return out;
    }
    for (int i = 0; i < s.count; i++) {
        const WmPart& p = kWmParts[s.first + i];
        std::string st;
        for (auto& [n, v] : {std::pair<const char*, int>{"Handling", p.handling}, {"Accuracy", p.accuracy}, {"Range", p.range}}) if (v) st += (st.empty() ? "" : ", ") + fmt("%s %+d", n, v);
        out.push_back({p.hash, *p.name ? p.name : fmt("%s %d", aspect.c_str(), i + 1), st, &p});
    }
    return out;
}
const WmPart* gunPart(const WmWeapon& w, uint32_t item) {
    for (int i = 0; i < w.count; i++) {
        const WmSlot& s = kWmSlots[w.first + i];
        for (int k = 0; s.palette < 0 && k < s.count; k++) if (kWmParts[s.first + k].hash == item) return &kWmParts[s.first + k];
    }
    return nullptr;
}
enum Fit { FITTED, NO_SLOT, REFUSED, FINISH_SET };
Fit fitOn(Gun& g, const WmSlot& s, uint32_t item) {
    const WmWeapon* w = gunInfo(g.weapon);
    const Ped p = me();
    // Parts hang from the gun's base part; a base part itself goes in the gun's own slot.
    Guid owner = g.g;
    const GunPart *standard = nullptr, *fitted = nullptr;
    for (const GunPart& q : g.parts) {
        if (q.depth || q.slot != w->baseSlot) continue;
        if (q.item == w->basePart && !standard) standard = &q;
        if (q.on && !fitted) fitted = &q;
    }
    const GunPart* base = standard ? standard : fitted;
    const bool own = s.slot == w->baseSlot || !base;
    if (!own && !slotOwner(p, item, s.slot, g, &owner)) owner = base->g;
    auto find = [&](Rec* out) {
        Rec o, c;
        bool got = false;
        if (recOf(g.inv, owner, &o)) for (uint32_t i = 0; i < o.kids() && i < 256; i++) if (kidOf(g.inv, owner, i, &c) && c.item() == item && c.slot() == s.slot && (!got || c.on())) *out = c, got = true;
        return got;
    };
    Rec r;
    bool have = find(&r);
    if (!have && s.finish) for (const GunPart& q : g.parts) if (q.slot == s.slot && q.parent == owner) return FINISH_SET;  // the game takes no second one
    int booked = 0;
    if (!have) {
        booked = book(p, g.inv, item, owner, s.slot);
        for (int i = 0; !booked && !have && i < 20; i++) WAIT(i ? 100 : 0), have = find(&r);
    }
    logf(fmt("attachments: %08X on %08X in %08X: %s", item, g.weapon, s.slot, have ? "in" : fmt("not taken (%d)", booked).c_str()));
    if (!have) return booked == 5 ? NO_SLOT : REFUSED;
    const Guid mine = guidAt(r);
    bool on = r.on();
    if (!on) {
        setOn(g.inv, mine, true, s.slot);
        for (int i = 0; !on && i < 10; i++) WAIT(i ? 50 : 0), on = recOf(g.inv, mine, &r) && r.on();
    }
    readParts(&g);
    if (on) for (const GunPart& q : g.parts) if (q.slot == s.slot && q.on && !(q.g == mine)) setOn(g.inv, q.g, false, 0);
    readParts(&g);
    return on ? FITTED : REFUSED;
}
void redrawGun(uint32_t weapon) {  // put away and drawn again: the game builds what you see from its parts as they are now
    if (heldGun() != weapon) return;
    WEAPON::SET_CURRENT_PED_WEAPON(me(), 0x5595784Fu, TRUE, 0, FALSE, FALSE, 0);
    WAIT(0), WAIT(0);
    WEAPON::SET_CURRENT_PED_WEAPON(me(), weapon, TRUE, 0, FALSE, FALSE, 0);
}
// One slot of the gun on show set to ITEM; what ITEM needs goes on first.
Fit setGunSlot(Gun& g, const WmSlot& s, uint32_t item) {
    const WmWeapon* w = gunInfo(g.weapon);
    if (const GunPart* now = onGun(g, s.slot); now && now->item == item) return FITTED;
    if (const WmPart* want = gunPart(*w, item); want && want->needs) {
        uint16_t gives = 0;
        for (const GunPart& q : g.parts) if (q.on && counts(g, q)) if (const WmPart* c = gunPart(*w, q.item)) gives |= c->gives;
        for (int b = 0; b < 12; b++) {
            if (!(want->needs >> b & 1) || (gives >> b & 1)) continue;
            bool done = false;
            for (int i = 0; i < w->count && !done; i++) {
                const WmSlot& o = kWmSlots[w->first + i];
                for (int k = 0; o.palette < 0 && k < o.count && !done; k++)
                    if (kWmParts[o.first + k].gives >> b & 1) fitOn(g, o, kWmParts[o.first + k].hash), gives |= kWmParts[o.first + k].gives, done = true;
            }
        }
    }
    return fitOn(g, s, item);
}
bool gunReady() {
    if (g_gun.weapon && heldGun() == g_gun.weapon) return readGun(g_gun.weapon), g_gun.weapon != 0;
    return say("Take the weapon in your hands and open this page again"), false;
}
void gunFit(const WmSlot* s, uint32_t item, std::string name) {
    if (!gunReady()) return g_refresh();
    const Fit f = setGunSlot(g_gun, *s, item);
    if (f == FITTED) redrawGun(g_gun.weapon);
    say(f == FITTED ? name + " on" : f == NO_SLOT ? "This one has no place for it as it is now" : f == FINISH_SET ? "The game lets each of these be set once per weapon, and this one is" : "The game did not take " + name);
    g_refresh();
}
void gunOff(const WmSlot* s) {
    if (!gunReady()) return g_refresh();
    const GunPart* p = onGun(g_gun, s->slot);
    if (!p) return say("Nothing to take off here");
    setOn(g_gun.inv, p->g, false, 0);
    WAIT(100), readParts(&g_gun), redrawGun(g_gun.weapon);
    say(onGun(g_gun, s->slot) ? "The game keeps this one on" : "Taken off");
    g_refresh();
}
void gunBest(int how) {  // 0 as it came, 1 handling, 2 accuracy, 3 range
    if (!gunReady()) return g_refresh();
    const WmWeapon* w = gunInfo(g_gun.weapon);
    int on = 0, all = 0;
    for (int i = 0; i < w->count; i++) {
        const WmSlot& s = kWmSlots[w->first + i];
        if (s.palette >= 0 || s.finish || !s.count) continue;
        const WmPart* pick = nullptr;
        auto worth = [&](const WmPart& p) { return how == 0 ? int(p.flags & 1) : how == 1 ? p.handling : how == 2 ? p.accuracy : p.range; };
        for (int k = 0; k < s.count; k++) {
            const WmPart& p = kWmParts[s.first + k];
            if (worth(p) > (pick ? worth(*pick) : 0)) pick = &p;
        }
        const GunPart* now = onGun(g_gun, s.slot);
        if (!pick) {  // no part of this slot is better than none: only going back to standard takes one off
            if (!how && now) setOn(g_gun.inv, Guid(now->g), false, 0), readParts(&g_gun);
            continue;
        }
        all++, on += setGunSlot(g_gun, s, pick->hash) == FITTED;
    }
    redrawGun(g_gun.weapon);
    say(all ? fmt("%d of %d parts on", on, all) : "No part changes that on this one");
    g_refresh();
}
