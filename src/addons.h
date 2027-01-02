// Pages of other plugins, from ViceHook's menu registry, as pages of this menu: each stands in the main menu under its title.
// Two things the registry leaves open are agreed on here:
//   the OPTIONS of an action or a toggle are its hint; an INFO item whose OPTIONS are "heading" is a heading, and one
//   without any text isn't shown;
//   an INFO item whose OPTIONS are "version" isn't a row: it stands in the menu's bottom line, after Marlin's own version;
//   the event "menu_item_text", {"page":1,"item":2,"text":"..."}, changes what an item says from then on.
#pragma once

struct Addon { int id, page; };  // the registry's page, and the one here
std::vector<Addon> g_addons;
std::map<std::pair<int, int>, std::string> g_addonText;  // what an event changed
std::map<int, std::string> g_addonVersions;  // by the registry's page
bool g_addonsNew = false;
std::deque<bool> g_addonOn;

long addonNumber(const char* json, const char* key) {
    const char* p = strstr(json, key);
    return p ? strtol(p + strlen(key), nullptr, 10) : -1;
}
void onAddonText(const char*, const char* json, void*) {
    const long page = addonNumber(json, "\"page\":"), item = addonNumber(json, "\"item\":");
    const char* p = strstr(json, "\"text\":\"");
    if (page < 1 || item < 0 || !p) return;
    std::string t;
    for (p += 8; *p && *p != '"' && t.size() < 200; p++) {
        if (*p == '\\' && p[1]) p++;
        t += *p;
    }
    g_addonText[{int(page), int(item)}] = t, g_addonsNew = true;
}
int addonPage(int id) {
    for (const Addon& a : g_addons) if (a.id == id) return a.page;
    return -1;
}
std::vector<Row> addonRows(int id, const std::string& title) {
    std::vector<Row> rows;
    VhMenuItem m{};
    m.size = sizeof m;
    char label[256], options[1024];
    for (int i = 0; i < 300 && menuItemInfo(id, i, &m, label, sizeof label, options, sizeof options) >= 0; i++, m = VhMenuItem{}, m.size = sizeof m) {
        const auto changed = g_addonText.find({id, i});
        const std::string t = changed != g_addonText.end() ? changed->second : label, hint = m.kind == VH_ITEM_ACTION || m.kind == VH_ITEM_TOGGLE ? options : "";
        Row r;
        if (m.kind == VH_ITEM_ACTION) r = action(t, hint, [id, i] { menuItemUse(id, i, 0); });
        else if (m.kind == VH_ITEM_TOGGLE) {
            g_addonOn.push_back(m.value != 0);
            r = toggle(t, hint, &g_addonOn.back(), [id, i](bool on) { menuItemUse(id, i, on); });
        } else if (m.kind == VH_ITEM_CHOICE || m.kind == VH_ITEM_SLIDER) {
            std::vector<std::string> o;
            if (m.kind == VH_ITEM_CHOICE) for (const char *p = options, *e;; p = e + 1) { e = strchr(p, '\n'); o.emplace_back(p, e ? size_t(e - p) : strlen(p)); if (!e) break; }
            const int n = int(o.size()), value = m.value, by = std::max(1, m.step);
            const auto move = [id, i, n, value, by](int way) { menuItemUse(id, i, n ? ((value + way) % n + n) % n : value + way * by); };
            r = action(t, "", [move] { move(1); });
            r.stepped = move;
            r.value = [o, n, value] { return n ? o[size_t(std::clamp(value, 0, n - 1))] : std::to_string(value); };
        } else if (m.kind == VH_ITEM_LINK) {
            r = link(t, addonPage(m.link));
            if (r.page < 0) continue;
        } else {
            if (t.find_first_not_of(' ') == std::string::npos) continue;
            if (!strcmp(options, "version")) { g_addonVersions[id] = t; continue; }
            r = !strcmp(options, "heading") ? head(t) : text(t);
        }
        if (r.kind != LINK && r.kind != TEXT && r.kind != SECTION) r.id = title + "/" + label;
        r.keep = false;
        rows.push_back(std::move(r));
    }
    return rows;
}
// Looks whether a page came, went or changed. Cheap when nothing did.
void tickAddons() {
    static uint32_t version = 0;
    static size_t shown = 0;
    const uint32_t v = menuRegistryVersion();
    if (v == version && !g_addonsNew) return;
    version = v, g_addonsNew = false;
    int ids[64];
    const int n = std::min(menuPageList(ids, 64), 64);
    std::vector<int> top;
    const auto known = [&](int id) { return std::find(ids, ids + n, id) != ids + n; };
    for (int i = 0; i < n; i++) {
        char title[200] = "";
        menuPageInfo(ids[i], title, sizeof title);
        if (addonPage(ids[i]) < 0) g_addons.push_back({ids[i], addPage(title, {})});
        bool linked = false;
        VhMenuItem m{};
        char a[8], b[8];
        for (int p = 0; p < n; p++)
            for (int k = 0; k < 300; k++) {
                m = VhMenuItem{}, m.size = sizeof m;
                if (menuItemInfo(ids[p], k, &m, a, sizeof a, b, sizeof b) < 0) break;
                linked |= m.kind == VH_ITEM_LINK && m.link == ids[i];
            }
        if (!linked) top.push_back(ids[i]);
    }
    g_addonOn.clear(), g_addonVersions.clear();
    for (const Addon& a : g_addons) {
        Page& p = g_pages[size_t(a.page)];
        const std::string was = p.rows.empty() ? "" : p.rows[size_t(p.cursor)].id;
        p.rows = known(a.id) ? addonRows(a.id, p.title) : std::vector<Row>{text("This page is gone")};
        p.cursor = std::clamp(p.cursor, 0, std::max(0, int(p.rows.size()) - 1));
        if (!was.empty()) for (size_t i = 0; i < p.rows.size(); i++) if (p.rows[i].id == was) p.cursor = int(i);  // rows above may come and go
    }
    // In the main menu, before Settings.
    auto& rows = g_pages[MAIN].rows;
    const size_t end = rows.size() - 1 - shown;
    rows.erase(rows.begin() + long(end), rows.begin() + long(end + shown));
    for (size_t i = 0; i < top.size(); i++) rows.insert(rows.begin() + long(end + i), link(g_pages[size_t(addonPage(top[i]))].title, addonPage(top[i])));
    if (top.size() != shown) g_indexStale = true;
    shown = top.size();
    if (const int want = menuTakeOpen(); want > 0 && addonPage(want) >= 0 && g_open) g_stack.push_back(addonPage(want));
}
