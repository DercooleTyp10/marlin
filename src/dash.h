// The gauges' painter. A dashboard is painted once for a car, with GDI+, into a picture; what moves (needles, digits, bars) is
// drawn over it every frame. Nothing in here knows the game: it takes a Car and Live values, and gives shapes to an Out.
#pragma once
#include <windows.h>
#include <objidl.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
namespace Gdiplus { using std::max; using std::min; }
#include <gdiplus.h>

#include "fonts.inc"

namespace dash {
namespace G = Gdiplus;
constexpr float kPi = 3.14159265f;

enum Layout : uint8_t { TWIN, TRIO, SCREEN, FAN, RIBBON, VFD, BIKE, SINGLE };
enum Bezel : uint8_t { NONE, THIN, CHROME, BRASS, BLACK, STEEL, GLOW, RUGGED };
enum Finish : uint8_t { FLAT, CARBON, RINGS, PAPER, SUNK };
enum Plate : uint8_t { BARE, WOOD, PAINT, METAL, PANEL, HIDE };
enum Hand : uint8_t { WEDGE, SLIM, BLADE, CLUB };
enum Tick : uint8_t { LINES, BLOCKS, DOTS };
enum Font : uint8_t { BARLOW, SAIRA, JOST, OSWALD, MICHROMA, MARCELLUS, LIMELIGHT, JOSEFIN, STENCIL, RUSSO, SCRIPT, SHARE };

struct Look {
    const char* name;
    Layout layout;
    Font font, badge;
    Bezel bezel;
    Finish finish;
    Plate plate;
    Hand hand;
    Tick tick;
    bool minis;               // fuel and engine in dials of their own between the two big ones
    float start, sweep;       // degrees, clockwise from the top
    uint32_t face0, face1;    // the middle and the edge
    uint32_t ink, red, needle, accent, glow;  // glow: what the numerals light up in at night
    uint32_t body;            // the housing
};
struct Car {
    Look look;
    std::string badge;
    bool mph = false, knots = false, altitude = false, revs = true, fuel = true, gear = true, night = false, metric = true;
    float top = 240, step = 20;       // the speed dial
    float revTop = 8, red = 7, revStep = 1;  // thousands
    float scale = 1;                  // pixels for each unit (a unit is a pixel at 1080p)
};
struct Live { float speed = 0, revs = 0, fuel = 1, health = 1, height = 0; std::string gear; bool handbrake = false, flash = false; int beams = 0; };

enum What : uint8_t { SPEED, REVS, FUEL, HEALTH, HEIGHT, GEAR };
struct Dial { What what; float x, y, len, tail, start, sweep, max, width; Hand hand; uint32_t colour; float hub; };
struct Digits { What what; float x, y, h; int align; bool small; };   // X: the middle (0), left (-1) or right (1) edge
struct Arc { What what; float x, y, r0, r1, start, sweep, max; uint32_t colour; float red; };
struct Bar { What what; float x, y, w, h, max; int count; uint32_t colour, red; float redFrom; int shape; };  // 0 blocks, 1 rising, 2 a pointer
struct Seven { What what; float x, y, w, h; int digits; uint32_t colour; };
struct Lamp { int what; float x, y; };  // 0 fuel, 1 engine, 2 handbrake, 3 shift
struct Part { float sx, sy, sw, sh; };
struct Face {
    int w = 0, h = 0;                 // the whole picture, in pixels
    float width = 0, height = 0, scale = 1;  // the dashboard, in units
    std::vector<uint32_t> pixels;
    std::vector<Dial> dials;
    std::vector<Digits> digits;
    std::vector<Arc> arcs;
    std::vector<Bar> bars;
    std::vector<Seven> sevens;
    std::vector<Lamp> lamps;
    Part glyph[2][2][14] = {}, hub = {}, smallHub = {}, lamp[7] = {};  // [small][red]
    float glyphH[2] = {};
    bool night = false;
};
struct Out {
    virtual void poly(const float* xy, int n, uint32_t rgba) = 0;                       // in units
    virtual void part(const Part& p, float x, float y, float w, float h, float a) = 0;  // P in the picture's pixels
    virtual ~Out() = default;
};

// ---- painting ----------------------------------------------------------------------------------------------------------
struct Fonts {
    G::PrivateFontCollection all;
    Fonts() { for (const FontData& f : kFonts) all.AddMemoryFont(f.data, INT(f.size)); }
};
inline G::Color col(uint32_t rgb, float a = 1) { return G::Color(BYTE(std::clamp(a, 0.f, 1.f) * 255 + .5f), BYTE(rgb >> 16), BYTE(rgb >> 8), BYTE(rgb)); }
inline uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t o = 0;
    for (int s : {16, 8, 0}) o |= uint32_t(std::clamp(float(a >> s & 255) * (1 - t) + float(b >> s & 255) * t, 0.f, 255.f)) << s;
    return o;
}
inline float rad(float deg) { return (deg - 90) * kPi / 180; }

class Painter {
public:
    Painter(const Car& c, Fonts& f) : c(c), l(this->c.look), fonts(f) {}
    Face paint();

private:
    Car c;
    Look& l;
    Fonts& fonts;
    Face out;
    G::Graphics* g = nullptr;
    uint32_t ink = 0, dim = 0;

    void path(G::GraphicsPath& p, const std::string& s, int font, float size, float x, float y, int align = 0, float spread = 0) {
        wchar_t name[8];
        swprintf(name, 8, L"M%d", font);
        G::FontFamily fam(name, &fonts.all);
        const bool ok = fam.IsAvailable();
        const G::FontFamily* use = ok ? &fam : G::FontFamily::GenericSansSerif();
        G::StringFormat fmt(G::StringFormat::GenericTypographic());
        // Set in the middle by the capitals' height, so numerals of any face sit right.
        G::GraphicsPath cap;
        cap.AddString(L"0", 1, use, G::FontStyleRegular, size, G::PointF(0, 0), &fmt);
        G::RectF cb;
        cap.GetBounds(&cb);
        float at = 0;
        std::vector<std::pair<std::unique_ptr<G::GraphicsPath>, float>> all;
        if (spread > 0) {
            for (char ch : s) {
                auto q = std::make_unique<G::GraphicsPath>();
                const wchar_t w[2] = {wchar_t(ch), 0};
                if (ch != ' ') q->AddString(w, 1, use, G::FontStyleRegular, size, G::PointF(0, 0), &fmt);
                G::RectF b;
                q->GetBounds(&b);
                all.push_back({std::move(q), at - b.X});
                at += (ch == ' ' ? size * .28f : b.Width) + spread;
            }
            at -= spread;
        } else {
            auto q = std::make_unique<G::GraphicsPath>();
            const std::wstring w(s.begin(), s.end());
            q->AddString(w.c_str(), INT(w.size()), use, G::FontStyleRegular, size, G::PointF(0, 0), &fmt);
            G::RectF b;
            q->GetBounds(&b);
            at = b.Width, all.push_back({std::move(q), -b.X});
        }
        const float left = align < 0 ? x : align > 0 ? x - at : x - at / 2;
        for (auto& [q, dx] : all) {
            G::Matrix m(1, 0, 0, 1, left + dx, y - cb.Y - cb.Height / 2);
            q->Transform(&m), p.AddPath(q.get(), FALSE);
        }
    }
    void text(const std::string& s, int font, float size, float x, float y, uint32_t rgb, int align = 0, float a = 1, float spread = 0, bool lit = false) {
        G::GraphicsPath p;
        path(p, s, font, size, x, y, align, spread);
        if (lit && c.night)
            for (float w : {7.f, 4.f, 2.f}) {
                G::Pen pen(col(l.glow, .07f), w);
                pen.SetLineJoin(G::LineJoinRound);
                g->DrawPath(&pen, &p);
            }
        G::SolidBrush b(col(rgb, a));
        g->FillPath(&b, &p);
    }
    float widthOf(const std::string& s, int font, float size, float spread = 0) {
        G::GraphicsPath p;
        path(p, s, font, size, 0, 0, 0, spread);
        G::RectF b;
        p.GetBounds(&b);
        return b.Width;
    }
    void fitted(const std::string& s, int font, float size, float x, float y, float room, uint32_t rgb, float a, float spread) {
        const float w = widthOf(s, font, size, spread);
        const float k = w > room ? room / w : 1;
        text(s, font, size * k, x, y, rgb, 0, a, spread * k);
    }
    void disc(float x, float y, float r, G::Brush& b) { g->FillEllipse(&b, x - r, y - r, 2 * r, 2 * r); }
    void disc(float x, float y, float r, uint32_t rgb, float a = 1) { G::SolidBrush b(col(rgb, a)); disc(x, y, r, b); }
    void ring(float x, float y, float r, float w, uint32_t rgb, float a = 1) { G::Pen p(col(rgb, a), w); g->DrawEllipse(&p, x - r, y - r, 2 * r, 2 * r); }
    void arc(float x, float y, float r, float w, float from, float sweep, uint32_t rgb, float a = 1) { G::Pen p(col(rgb, a), w); g->DrawArc(&p, x - r, y - r, 2 * r, 2 * r, from - 90, sweep); }
    void rounded(G::GraphicsPath& p, float x, float y, float w, float h, float r) {
        r = std::min({r, w / 2, h / 2});
        const float d = 2 * r;
        p.AddArc(x, y, d, d, 180, 90), p.AddArc(x + w - d, y, d, d, 270, 90), p.AddArc(x + w - d, y + h - d, d, d, 0, 90), p.AddArc(x, y + h - d, d, d, 90, 90);
        p.CloseFigure();
    }
    void soft(float x, float y, float r, float spread, float a) {  // a shadow under something round
        const int n = int(spread * 1.5f) + 1;
        const float each = 1 - std::pow(1 - a, 1 / float(n));
        for (int i = 0; i < n; i++) disc(x, y, r + spread * (1 - float(i) / float(n)), 0, each);
    }
    void globe(float x, float y, float r, uint32_t in, uint32_t edge) {  // from the middle out, lit from a little above
        for (float q = r; q > 0; q -= 1.5f) { const float t = q / r; disc(x, y - (r - q) * .12f, q, mix(in, edge, t * t)); }
    }
    void band(float x, float y, float r, float w, const std::vector<std::pair<float, uint32_t>>& stops, float angle = 60) {  // a ring that catches light
        G::LinearGradientBrush b(G::RectF(x - r - 1, y - r - 1, 2 * r + 2, 2 * r + 2), col(0), col(0), angle);
        std::vector<G::Color> cs;
        std::vector<G::REAL> at;
        for (auto& [p, k] : stops) at.push_back(p), cs.push_back(col(k));
        b.SetInterpolationColors(cs.data(), at.data(), INT(cs.size()));
        G::Pen p(&b, w);
        g->DrawEllipse(&p, x - r + w / 2, y - r + w / 2, 2 * r - w, 2 * r - w);
    }
    float bezel(float x, float y, float r) {  // gives the face's radius
        soft(x, y + 2, r, r > 60 ? 9.f : 5.f, .45f);
        const float k = r > 60 ? 1.f : .62f;
        switch (l.bezel) {
        case CHROME:
            band(x, y, r, 7 * k, {{0, 0xFFFFFF}, {.22f, 0xB9C0C8}, {.45f, 0x4E555D}, {.55f, 0x2F343A}, {.72f, 0xD9DEE3}, {.86f, 0x8A9198}, {1, 0xF4F6F8}});
            band(x, y, r - 6 * k, 2.5f * k, {{0, 0x2B2F34}, {.5f, 0xE9ECEF}, {1, 0x3A3F45}});
            return r - 8 * k;
        case BRASS:
            band(x, y, r, 6 * k, {{0, 0xFFF0BE}, {.3f, 0xC99B45}, {.52f, 0x6A4A17}, {.75f, 0xE8C67A}, {1, 0x8E6726}});
            band(x, y, r - 5 * k, 2 * k, {{0, 0x5A3F12}, {.5f, 0xF4DDA0}, {1, 0x5A3F12}});
            return r - 6.5f * k;
        case STEEL:
            band(x, y, r, 6 * k, {{0, 0xC4CAD1}, {.5f, 0x5B626B}, {1, 0xAEB5BD}});
            band(x, y, r - 5 * k, 1.5f, {{0, 0x1A1D21}, {1, 0x60666D}});
            return r - 6 * k;
        case BLACK:
            band(x, y, r, 8 * k, {{0, 0x4A4E54}, {.35f, 0x17191C}, {.8f, 0x08090A}, {1, 0x2B2E32}});
            band(x, y, r - 7 * k, 1.5f, {{0, 0x000000}, {1, 0x3C4046}});
            return r - 8 * k;
        case GLOW:
            band(x, y, r, 4 * k, {{0, 0x2A2D33}, {1, 0x0C0D10}});
            for (float w : {5.f, 3.f, 1.5f}) ring(x, y, r - 5 * k, w * k, l.accent, w > 2 ? .22f : .95f);
            return r - 7 * k;
        case RUGGED:
            band(x, y, r, 10 * k, {{0, 0x54585C}, {.4f, 0x26282B}, {1, 0x131416}});
            if (r > 60) for (int i = 0; i < 6; i++) {
                const float a = rad(30 + 60.f * float(i)), sx = x + (r - 5) * std::cos(a), sy = y + (r - 5) * std::sin(a);
                disc(sx, sy, 3.4f, 0x0A0B0C), disc(sx, sy, 2.6f, 0x8C9299);
                G::Pen p(col(0x222529), 1);
                g->DrawLine(&p, sx - 1.8f, sy - 1.2f, sx + 1.8f, sy + 1.2f);
            }
            return r - 10 * k;
        case THIN: ring(x, y, r - 1, 2, 0x0A0B0D), band(x, y, r - .5f, 1.8f, {{0, 0xE8ECF0}, {.5f, 0x666D75}, {1, 0xB7BDC4}}); return r - 2;
        default: return r;
        }
    }
    void face(float x, float y, float r) {
        const uint32_t in = c.night ? mix(l.face0, 0, dark() ? .25f : l.layout == FAN ? .80f : .45f) : l.face0, edge = c.night ? mix(l.face1, 0, dark() ? .25f : l.layout == FAN ? .84f : .5f) : l.face1;
        G::GraphicsPath p;
        p.AddEllipse(x - r, y - r, 2 * r, 2 * r);
        globe(x, y, r, in, edge);
        G::Region was;
        g->GetClip(&was);
        g->SetClip(&p, G::CombineModeIntersect);
        if (l.finish == CARBON) {
            const float q = 5;
            for (int j = 0; float(j) * q < 2 * r; j++) for (int i = 0; float(i) * q < 2 * r; i++) {
                const float qx = x - r + float(i) * q, qy = y - r + float(j) * q;
                const bool k = (i + j) & 1;
                G::LinearGradientBrush t(G::RectF(qx - .5f, qy - .5f, q + 1, q + 1), col(0xFFFFFF, k ? .10f : .015f), col(0, k ? .05f : .22f), k ? 0.f : 90.f);
                g->FillRectangle(&t, qx, qy, q, q);
            }
        } else if (l.finish == RINGS) {
            for (float q = 6; q < r; q += 2.2f) ring(x, y, q, .8f, 0xFFFFFF, .030f + .020f * std::sin(q * 1.7f));
            for (int i = 0; i < 2; i++) {  // the turned metal's two bright fans
                G::GraphicsPath fan;
                fan.AddPie(x - r, y - r, 2 * r, 2 * r, i ? 20.f : 200.f, 50);
                G::SolidBrush s(col(0xFFFFFF, .045f));
                g->FillPath(&s, &fan);
            }
        } else if (l.finish == PAPER) {
            uint32_t seed = 7;
            for (int i = 0; i < 260; i++) {
                seed = seed * 1103515245 + 12345;
                const float a = float(seed >> 16 & 1023) / 163.f, d = std::sqrt(float(seed >> 8 & 255) / 255.f) * r;
                disc(x + d * std::cos(a), y + d * std::sin(a), .5f + float(seed & 3) * .3f, 0x6B4E24, .05f);
            }
        } else if (l.finish == SUNK) {
            G::GraphicsPath in2;
            in2.AddEllipse(x - r * .52f, y - r * .52f, r * 1.04f, r * 1.04f);
            G::LinearGradientBrush s(G::RectF(x - r, y - r * .53f, 2 * r, r * 1.06f), col(0, .5f), col(0xFFFFFF, .07f), 90);
            g->FillPath(&s, &in2);
            ring(x, y, r * .52f, 1, 0xFFFFFF, .10f);
        }
        g->SetClip(&was);
        // the edge's inner shadow
        const float depth = r * .14f;
        for (float q = 0; q < depth; q += 1) { const float t = 1 - q / depth; ring(x, y, r - q - .5f, 1.15f, 0, (dark() ? .50f : .26f) * t * t); }
    }
    bool dark() const { return ((l.face0 >> 16 & 255) + (l.face0 >> 8 & 255) + (l.face0 & 255)) < 330; }
    void glass(float x, float y, float r) {
        G::GraphicsPath p;
        p.AddEllipse(x - r * .86f, y - r * .95f, r * 1.72f, r * 1.05f);
        G::LinearGradientBrush b(G::RectF(x - r, y - r * .96f, 2 * r, r * 1.08f), col(0xFFFFFF, dark() ? .085f : .20f), col(0xFFFFFF, 0), 90);
        g->FillPath(&b, &p);
    }
    void tick(float x, float y, float deg, float r0, float r1, float w, uint32_t rgb, float a = 1) {
        const float k = rad(deg), cx = std::cos(k), cy = std::sin(k);
        if (l.tick == DOTS && w > 1.6f) return disc(x + (r0 + r1) / 2 * cx, y + (r0 + r1) / 2 * cy, w * .95f, rgb, a);
        G::Pen p(col(rgb, a), w);
        g->DrawLine(&p, x + r0 * cx, y + r0 * cy, x + r1 * cx, y + r1 * cy);
    }
    static std::string num(float v) {
        char b[16];
        snprintf(b, sizeof b, std::fabs(v - std::round(v)) < .01f ? "%.0f" : "%.1f", v);
        return b;
    }
    // The scale of a round dial: ticks, numerals, the red part. R: the face's radius.
    void scale(float x, float y, float r, float start, float sweep, float max, float step, int minor, float redFrom, float size, float labelEvery = 0) {
        const float edge = r * (l.tick == BLOCKS ? .985f : .95f), major = r * (l.tick == BLOCKS ? .15f : .125f), big = r > 60 ? 1.f : .6f;
        if (redFrom >= 0 && redFrom < max) arc(x, y, edge - major * .30f, major * .60f, start + sweep * redFrom / max, sweep * (1 - redFrom / max), l.red, .92f);
        const int n = int(max / step + .5f);
        for (int i = 0; i <= n * minor; i++) {
            const float v = float(i) * step / float(minor), a = start + sweep * v / max;
            const bool m = i % minor == 0, half = minor % 2 == 0 && i % minor == minor / 2;
            const uint32_t k = redFrom >= 0 && v >= redFrom - .01f ? (redFrom < max ? mix(l.red, 0xFFFFFF, .25f) : ink) : ink;
            tick(x, y, a, edge - major * (m ? 1.f : half ? .72f : .5f), edge, (m ? l.tick == BLOCKS ? 4.4f : 2.6f : half ? 1.6f : 1.1f) * big, k, m ? 1.f : .8f);
        }
        if (size <= 0) return;
        const float room = [&](float z) { return (edge - major - z * .80f) * std::fabs(sweep) * (labelEvery > 0 ? labelEvery : step) / max * kPi / 180; }(size);
        const float wide = widthOf(num(max > 199 ? 200 : max > 99 ? 100 : max > 9 ? 20 : 8), l.font, size);
        if (wide > room * .86f) {
            const float k = room * .86f / wide;
            if (k > .80f) size *= k;
            else if (labelEvery <= 0) labelEvery = 2 * step, size *= std::min(1.f, 2 * k);
        }
        const float at = edge - major - size * .80f;
        for (int i = 0; i <= n; i++) {
            const float v = float(i) * step;
            if (labelEvery > 0 && std::fabs(std::remainder(v, labelEvery)) > .01f) continue;
            const float a = rad(start + sweep * v / max);
            const std::string s = num(v);
            const float in = s.size() > 2 ? size * .22f * std::fabs(std::cos(a)) : 0;
            text(s, l.font, size, x + (at - in) * std::cos(a), y + (at - in) * std::sin(a), redFrom >= 0 && v >= redFrom - .01f && redFrom < max ? mix(l.red, 0xFFFFFF, dark() ? .3f : 0.f) : ink, 0, 1, 0, true);
        }
    }
    void needle(What what, float x, float y, float r, float start, float sweep, float max, bool small = false) {
        const float len = r * (small ? .78f : l.hand == SLIM ? .90f : .84f);
        out.dials.push_back({what, x, y, len, r * (small ? .18f : l.hand == CLUB ? .30f : .20f), start, sweep, max, small ? 2.4f : l.hand == SLIM ? 3.f : l.hand == BLADE ? 7.f : 5.f, l.hand, l.needle, small ? 5.5f : l.bezel == NONE ? 9.f : 12.f});
    }
    std::string unit() const { return c.knots ? "KNOTS" : c.mph ? "MPH" : "km/h"; }
    void fuelMini(float x, float y, float r) {  // an open arc, set into a bigger dial
        if (!c.fuel) return;
        arc(x, y, r, 1.4f, -58, 116, ink, .85f);
        arc(x, y, r - 1.4f, 3, -58, 17, l.red, .95f);
        for (int i = 0; i <= 4; i++) tick(x, y, -58 + 29.f * float(i), r - (i % 2 ? 3.5f : 6), r, 1.4f, ink);
        text("E", tiny(), 10.f, x - r * .98f, y - r * .22f, ink, 0, 1, 0, true), text("F", tiny(), 10.f, x + r * .98f, y - r * .22f, ink, 0, 1, 0, true);
        out.dials.push_back({FUEL, x, y, r * .92f, 0, -58, 116, 1, 2.2f, SLIM, l.needle, 4});
    }
    void small(What what, float x, float y, float r, const char* name) {
        const float f = bezel(x, y, r);
        face(x, y, f);
        arc(x, y, f * .84f, f * .16f, what == FUEL ? -70.f : 44.f, what == FUEL ? 22.f : 26.f, l.red, .95f);
        for (int i = 0; i <= 4; i++) tick(x, y, -70 + 35.f * float(i), f * (i % 2 ? .80f : .70f), f * .92f, i % 2 ? 1.f : 1.8f, ink);
        text(what == FUEL ? "E" : "C", tiny(), 9, x - f * .52f, y + f * .02f, ink, 0, 1, 0, true), text(what == FUEL ? "F" : "H", tiny(), 9, x + f * .52f, y + f * .02f, ink, 0, 1, 0, true);
        text(name, tiny(), 7.5f, x, y + f * .60f, ink, 0, .8f, .6f);
        out.dials.push_back({what, x, y, f * .76f, f * .16f, -70, 140, 1, 2.4f, l.hand, l.needle, 5});
        glass(x, y, f);
    }
    int tiny() const { return l.font == LIMELIGHT || l.font == STENCIL ? int(JOSEFIN) : int(l.font); }
    int minorOf(float step) const { return step >= 40 ? 4 : step >= 20 ? 4 : 2; }
    void badge(float x, float y, float room, float size) {
        if (c.badge.empty()) return;
        std::string s = c.badge;
        if (l.badge != SCRIPT) for (char& ch : s) ch = char(toupper(uint8_t(ch)));
        fitted(s, l.badge, l.badge == SCRIPT ? size * 1.75f : size, x, y, room, l.badge == SCRIPT ? mix(l.accent, ink, .15f) : ink, l.badge == SCRIPT ? .95f : .72f, l.badge == SCRIPT ? 0.f : size * .16f);
    }
    void speedDial(float x, float y, float r, bool withFuel, float size) {
        const float f = bezel(x, y, r);
        face(x, y, f);
        scale(x, y, f, l.start, l.sweep, c.top, c.step, minorOf(c.step), -1, size);
        text(unit(), tiny(), size * .70f, x, y - f * .30f, ink, 0, .85f);
        badge(x, y + f * (withFuel && c.fuel ? .27f : .40f), f * .72f, 8.5f);
        if (withFuel) fuelMini(x, y + f * .86f, f * .30f);
        glass(x, y, f);
        needle(SPEED, x, y, f, l.start, l.sweep, c.top);
    }
    void revDial(float x, float y, float r, float size, bool speedInside) {
        const float f = bezel(x, y, r);
        face(x, y, f);
        scale(x, y, f, l.start, l.sweep, c.revTop, c.revStep, c.revStep < 1 ? 5 : 4, c.red, size);
        text(l.layout == TRIO ? "r/min x1000" : "RPM x1000", tiny(), size * .50f, x, y - f * .32f, ink, 0, .85f, .3f);
        glass(x, y, f);
        if (speedInside) {
            out.digits.push_back({SPEED, x, y + f * .43f, 30 * std::min(1.f, 66 / (3 * widthOf("0", l.font, 38))), 0, false});
            text(unit(), l.font, 10, x, y + f * .65f, ink, 0, .8f);
            if (c.gear) out.digits.push_back({GEAR, x, y + f * .86f, 19, 0, true});
        } else if (c.gear) out.digits.push_back({GEAR, x, y + f * .62f, 26, 0, false});
        needle(REVS, x, y, f, l.start, l.sweep, c.revTop);
    }
    void heightDial(float x, float y, float r, float size) {
        const float f = bezel(x, y, r);
        face(x, y, f);
        scale(x, y, f, 0, 360, 10, 1, 5, -1, 0);
        for (int i = 0; i < 10; i++) {
            const float a = rad(36.f * float(i)), at = f * .72f;
            text(num(float(i)), l.font, size, x + at * std::cos(a), y + at * std::sin(a), ink, 0, 1, 0, true);
        }
        text("ALT", l.font, size * .62f, x, y - f * .36f, ink, 0, .85f, 1), text("x100 ft", l.font, size * .5f, x, y - f * .20f, ink, 0, .7f);
        G::GraphicsPath p;
        rounded(p, x - 29, y + f * .30f, 58, 22, 3);
        G::SolidBrush b(col(0x050607)); G::Pen e(col(0xFFFFFF, .25f), 1);
        g->FillPath(&b, &p), g->DrawPath(&e, &p);
        out.digits.push_back({HEIGHT, x, y + f * .30f + 11, 14, 0, true});
        glass(x, y, f);
        needle(HEIGHT, x, y, f, 0, 360, 10);
    }
    void house(float x, float y, float w, float h, float r);
    void screen();
    void fan();
    void ribbon();
    void vfd();
    void bike();
    void lamp(int what, float x, float y) {
        if (what == 0 && !c.fuel) return;
        if (!dark() && what != 3) disc(x, y, 9.3f, 0x4E555D), disc(x, y, 8.6f, 0x15171A);  // a dark lens, or it is lost on a light face
        out.lamps.push_back({what, x, y});
    }
    void lamps(float x, float y, float gap) {
        const bool have[] = {c.fuel, true, !c.knots, false, !c.altitude};
        float at = x - gap * float(have[0] + have[1] + have[2] + have[4] - 1) / 2;
        for (int i : {4, 0, 1, 2}) if (have[i]) lamp(i, at, y), at += gap;
    }
    void size(float w, float h) { out.width = w, out.height = h; }
    void layout(bool really);
    void sprites(G::Bitmap& b, float top);
};

// What the gauges sit in.
inline void Painter::house(float x, float y, float w, float h, float r) {
    if (l.plate == BARE) return;
    {
        for (int i = 6; i > 0; i--) {
            G::GraphicsPath s;
            rounded(s, x - float(i), y - float(i) + 3, w + 2.f * float(i), h + 2.f * float(i), r + float(i));
            G::SolidBrush b(col(0, .055f));
            g->FillPath(&b, &s);
        }
    }
    G::GraphicsPath p;
    rounded(p, x, y, w, h, r);
    const uint32_t body = c.night ? mix(l.body, 0, .35f) : l.body;
    G::LinearGradientBrush b(G::RectF(x, y - 1, w, h + 2), col(mix(body, 0xFFFFFF, .14f)), col(mix(body, 0, .45f)), 90);
    g->FillPath(&b, &p);
    G::Region was;
    g->GetClip(&was);
    g->SetClip(&p, G::CombineModeIntersect);
    if (l.plate == WOOD) {
        for (int i = 0; i < int(h / 1.7f); i++) {
            G::PointF q[24];
            const float base = y + float(i) * 1.7f + 2 * std::sin(float(i) * 2.3f);
            for (int k = 0; k < 24; k++) {
                const float t = float(k) / 23;
                q[k] = G::PointF(x + w * t, base + 7 * std::sin(t * 5 + float(i) * .045f) + 3 * std::sin(t * 13 + float(i) * .11f));
            }
            G::Pen pen(col(i % 3 ? 0x1C0B02 : 0xE09A50, i % 3 ? .10f + .12f * std::fabs(std::sin(float(i) * 1.9f)) : .10f), .9f + .6f * std::fabs(std::sin(float(i))));
            g->DrawCurve(&pen, q, 24);
        }
    } else if (l.plate == METAL) {
        uint32_t seed = 3;
        for (float q = 0; q < h; q += .8f) {
            seed = seed * 1103515245 + 12345;
            G::Pen pen(col(seed >> 20 & 1 ? 0xFFFFFF : 0, .03f + float(seed >> 16 & 15) * .004f), .8f);
            g->DrawLine(&pen, x, y + q, x + w, y + q);
        }
    } else if (l.plate == HIDE) {
        uint32_t seed = 11;
        for (int i = 0; i < int(w * h / 26); i++) {
            seed = seed * 1103515245 + 12345;
            const float qx = x + float(seed >> 12 & 4095) / 4095 * w;
            seed = seed * 1103515245 + 12345;
            const float qy = y + float(seed >> 12 & 4095) / 4095 * h;
            G::Pen pen(col(seed & 65536 ? 0xFFFFFF : 0, .06f), 1);
            g->DrawArc(&pen, qx, qy, 4.f, 3.f, float(seed >> 9 & 255), 150.f);
        }
    }
    if (l.plate == WOOD || l.plate == PAINT) {  // lacquer
        G::LinearGradientBrush s(G::RectF(x, y - 1, w, h * .46f), col(0xFFFFFF, .24f), col(0xFFFFFF, .02f), 90);
        g->FillRectangle(&s, x, y, w, h * .44f);
    }
    g->SetClip(&was);
    if (l.plate == HIDE) {
        G::GraphicsPath s;
        rounded(s, x + 6, y + 6, w - 12, h - 12, r - 6);
        G::Pen pen(col(l.accent, .85f), 1.4f);
        G::REAL dash[] = {4, 2.6f};
        pen.SetDashPattern(dash, 2);
        g->DrawPath(&pen, &s);
    }
    if (l.plate == WOOD || l.plate == PAINT || l.plate == METAL) {
        G::LinearGradientBrush e(G::RectF(x - 1, y - 1, w + 2, h + 2), col(0xFFFFFF), col(0x50565C), 90);
        G::Pen pen(&e, l.plate == METAL ? 1.4f : 2.6f);
        g->DrawPath(&pen, &p);
    } else {
        G::Pen pen(col(0xFFFFFF, .13f), 1);
        g->DrawPath(&pen, &p);
    }
}
inline void Painter::screen() {
    house(6, 6, 448, 196, 30);
    const float r = 78, y = 104;
    auto track = [&](float x, What what, float max, float step, float every, float red, uint32_t k) {
        arc(x, y, r, 13, -135, 270, 0xFFFFFF, .07f);
        if (red >= 0 && red < max) arc(x, y, r + 9, 2.5f, -135 + 270 * red / max, 270 * (1 - red / max), l.red);
        const int n = int(max / step + .5f);
        for (int i = 0; i <= n; i++) {
            const float v = float(i) * step, a = rad(-135 + 270 * v / max);
            if (every > 0 && std::fabs(std::remainder(v, every)) > .01f) { tick(x, y, -135 + 270 * v / max, r - 12, r - 9, 1.2f, ink, .5f); continue; }
            text(num(v), l.font, 11.5f, x + (r - 19) * std::cos(a), y + (r - 19) * std::sin(a), ink, 0, .72f);
        }
        out.arcs.push_back({what, x, y, r - 6.5f, r + 6.5f, -135, 270, max, k, red});
    };
    const bool left = c.revs;
    const float sx = left ? 352.f : 230.f;
    if (left) track(108, REVS, c.revTop, c.revStep, c.revStep < 1 ? 1.f : 0.f, c.red, mix(l.accent, 0xFFFFFF, .15f));
    track(sx, SPEED, c.top, c.step, c.step >= 40 ? 0.f : c.top / c.step > 8 ? c.step * 2 : 0.f, -1, l.accent);
    out.digits.push_back({SPEED, sx, y - 2, 34, 0, false});
    text(unit(), l.font, 11, sx, y + 27, ink, 0, .65f);
    if (left) {
        if (c.gear) out.digits.push_back({GEAR, 108, y - 2, 34, 0, false}), text("x1000", l.font, 10, 108, y + 27, ink, 0, .55f);
        else text("MOTOR", l.font, 12, 108, y - 6, ink, 0, .75f, 1), text("x1000", l.font, 10, 108, y + 12, ink, 0, .55f);
    }
    badge(230, 32, 120, 9.5f);
    lamps(230, y + 4, 17.5f);
    if (c.fuel) {
        text("E", l.font, 10, 196, 181, ink, 0, .7f), text("F", l.font, 10, 264, 181, ink, 0, .7f);
        for (int i = 0; i < 8; i++) { G::SolidBrush b(col(0xFFFFFF, .10f)); g->FillRectangle(&b, 203.5f + float(i) * 6.8f, 176.f, 5.2f, 10.f); }
        out.bars.push_back({FUEL, 203.5f, 176, 54.4f, 10, 1, 8, l.accent, l.red, -1, 0});
    }
}
inline void Painter::fan() {  // the wide fan of the fifties, with two small dials beside its foot
    house(6, 6, 468, 206, 46);
    const float x = 240, y = 214, r = 192, a = 62;
    G::GraphicsPath p;
    p.AddArc(x - r, y - r, 2 * r, 2 * r, -90 - a, 2 * a), p.AddArc(x - 62, y - 62, 124.f, 124.f, -90 + a, -2 * a), p.CloseFigure();
    const uint32_t in = c.night ? mix(l.face0, 0, .80f) : l.face0, edge = c.night ? mix(l.face1, 0, .84f) : l.face1;
    G::LinearGradientBrush b(G::RectF(x - r, y - r - 1, 2 * r, r + 2), col(edge), col(in), 90);
    g->FillPath(&b, &p);
    for (auto& [w, k, al] : {std::tuple{7.f, 0x000000u, .30f}, std::tuple{4.5f, 0x4E555Du, 1.f}, std::tuple{2.6f, 0xF2F5F7u, 1.f}}) { G::Pen pen(col(k, al), w); pen.SetLineJoin(G::LineJoinRound); g->DrawPath(&pen, &p); }
    const float s0 = -a + 7, sw = 2 * a - 14;
    const int n = int(c.top / c.step + .5f);
    for (int i = 0; i <= n * 4; i++) {
        const bool m = i % 4 == 0;
        tick(x, y, s0 + sw * float(i) / float(n * 4), r - (m ? 23 : 17), r - 9, m ? 3 : 1.2f, m ? ink : dim);
    }
    for (int i = 0; i <= n; i++) {
        if (n > 7 && i % 2) continue;
        const float k = rad(s0 + sw * float(i) / float(n));
        text(num(float(i) * c.step), l.font, 21, x + (r - 38) * std::cos(k), y + (r - 38) * std::sin(k), ink, 0, 1, 0, true);
    }
    badge(x, y - 112, 150, 14);
    text(unit(), l.font, 11, x, y - 86, ink, 0, .8f);
    out.dials.push_back({SPEED, x, y, r - 26, -66, s0, sw, c.top, 5, WEDGE, l.needle, 0});
    auto sub = [&](What what, float cx) {
        const float f = bezel(cx, 158, 40);
        face(cx, 158, f);
        if (what == REVS) {
            scale(cx, 158, f, -125, 250, c.revTop, c.revStep < 1 ? 1.f : c.revStep, 2, c.red, 10.5f, c.revTop > 5 ? 2.f : 1.f);
            text("RPM", l.font, 7, cx, 158 + f * .62f, ink, 0, .8f, .5f);
            needle(REVS, cx, 158, f, -125, 250, c.revTop, true);
        } else {
            for (int i = 0; i <= 4; i++) tick(cx, 158, -60 + 30.f * float(i), f * .74f, f * .92f, i % 2 ? 1.f : 2.f, ink);
            text("E", l.font, 11, cx - f * .55f, 158 + f * .02f, ink, 0, 1, 0, true), text("F", l.font, 11, cx + f * .55f, 158 + f * .02f, ink, 0, 1, 0, true), text("FUEL", l.font, 7, cx, 158 + f * .62f, ink, 0, .8f, .5f);
            out.dials.push_back({FUEL, cx, 158, f * .78f, f * .16f, -60, 120, 1, 2.4f, l.hand, l.needle, 5.5f});
        }
        glass(cx, 158, f);
    };
    for (const Lamp& q : {Lamp{4, 34, 42}, Lamp{0, 57, 32}, Lamp{1, 423, 32}, Lamp{2, 446, 42}}) {  // small lenses, dark until they light
        disc(q.x, q.y, 10.5f, 0xE8ECEF), disc(q.x, q.y, 9.3f, 0x4E555D), disc(q.x, q.y, 8.7f, 0x15171A);
        if (q.what || c.fuel) out.lamps.push_back(q);
    }
    if (c.revs) sub(REVS, 58);
    if (c.fuel) sub(FUEL, 422);
    if (c.gear) out.digits.push_back({GEAR, x, y - 28, 24, 0, true});
}
inline void Painter::ribbon() {  // the long straight scale of the big seventies and eighties saloons
    house(6, 6, 468, c.revs ? 176.f : 128.f, 14);
    auto window = [&](float y, float h, float x = 26, float w = 428) {
        G::GraphicsPath p;
        rounded(p, x, y, w, h, 4);
        const float dusk = dark() ? .4f : .82f;
        const uint32_t in = c.night ? mix(l.face0, 0, dusk) : l.face0, edge = c.night ? mix(l.face1, 0, dusk) : l.face1;
        G::LinearGradientBrush b(G::RectF(x, y - 1, w, h + 2), col(edge), col(in), 90);
        g->FillPath(&b, &p);
        for (auto& [k, wd] : {std::pair{0x24282Cu, 4.6f}, std::pair{0xDDE2E6u, 2.4f}}) { G::Pen pen(col(k), wd); g->DrawPath(&pen, &p); }
    };
    auto line = [&](What what, float y, float h, float max, float step, float every, float red, float size, const std::string& name) {
        window(y, h);
        const float x0 = 46, w = 388;
        if (red >= 0 && red < max) { G::SolidBrush b(col(l.red, .9f)); g->FillRectangle(&b, x0 + w * red / max, y + h - 12, w * (1 - red / max), 5.f); }
        const int n = int(max / step + .5f);
        for (int i = 0; i <= n * 4; i++) {
            const bool m = i % 4 == 0;
            G::Pen pen(col(ink, m ? 1.f : .75f), m ? 2.4f : 1);
            const float tx = x0 + w * float(i) / float(n * 4);
            g->DrawLine(&pen, tx, y + h - (m ? 17.f : 12.f), tx, y + h - 6);
        }
        for (int i = 0; i <= n; i++) if (every <= 0 || std::fabs(std::remainder(float(i) * step, every)) < .01f) text(num(float(i) * step), l.font, size, x0 + w * float(i) / float(n), y + (h - 17) / 2 + 1, ink, 0, 1, 0, true);
        out.bars.push_back({what, x0, y + 3, w, h - 6, max, 0, l.needle, l.needle, -1, 2});
        (void)name;
    };
    const float every = c.top / c.step > 10 ? c.step * 2 : 0.f;
    line(SPEED, 22, 60, c.top, c.step, every, -1, 20, unit());
    float y = 96;
    if (c.revs) line(REVS, 96, 38, c.revTop, c.revStep < 1 ? 1.f : c.revStep, 0, c.red, 11, "RPM"), y = 145;
    badge(266, y + 13, 108, 11), lamps(172, y + 13, 19);
    text(unit(), l.font, 11, 34, y + 13, 0xF5EBD8, -1, .9f);
    if (c.fuel) {
        text("E", l.font, 10, 352, y + 13, 0xF5EBD8, 0, .9f), text("F", l.font, 10, 444, y + 13, 0xF5EBD8, 0, .9f);
        G::SolidBrush b(col(0x0B0C0D, .85f));
        g->FillRectangle(&b, 360.f, y + 8, 76.f, 10.f);
        out.bars.push_back({FUEL, 361, y + 9, 74, 8, 1, 12, l.accent, l.red, -1, 0});
    }
    if (c.gear) out.digits.push_back({GEAR, 118, y + 13, 16, 0, true});
}
inline void Painter::vfd() {  // the digital dash of the eighties
    house(6, 6, 448, 176, 12);
    G::GraphicsPath p;
    rounded(p, 18, 18, 424, 152, 6);
    G::LinearGradientBrush b(G::RectF(18, 17, 424, 154), col(0x07090A), col(0x101416), 90);
    g->FillPath(&b, &p);
    G::Pen e(col(0xFFFFFF, .10f), 1);
    g->DrawPath(&e, &p);
    if (c.revs) {
        for (int i = 0; i < 40; i++) {
            const float t = float(i) / 39, h = 12 + 40 * t * t;
            G::SolidBrush s(col(float(i) / 40 * c.revTop >= c.red ? l.red : l.ink, .10f));
            g->FillRectangle(&s, 32 + float(i) * 6.6f, 82 - h, 5.f, h);
        }
        out.bars.push_back({REVS, 32, 82, 264, 0, c.revTop, 40, l.ink, l.red, c.red, 1});
        for (int i = 0; float(i) <= c.revTop; i++) if (c.revTop <= 5 || i % 2 == 0) text(num(float(i)), l.font, 9.5f, 34 + 262 * float(i) / c.revTop, 93, l.ink, 0, .9f, 0, true);
        text("RPM x1000", l.font, 9, 34, 34, l.ink, -1, .85f, .5f);
    }
    out.sevens.push_back({SPEED, 312, 34, 112, 62, 3, l.accent});
    text(unit(), l.font, 11, 424, 110, l.accent, 1, .9f, .5f), lamps(346, 110, 18);
    G::Pen d(col(l.ink, .22f), 1);
    g->DrawLine(&d, 32.f, 122.f, 428.f, 122.f);
    if (c.fuel) {
        text("FUEL", l.font, 9.5f, 34, 134, l.ink, -1, .9f, .6f), text("E", l.font, 9.5f, 36, 151, l.ink, 0, .9f), text("F", l.font, 9.5f, 168, 151, l.ink, 0, .9f);
        for (int i = 0; i < 14; i++) { G::SolidBrush s(col(i < 2 ? l.red : l.ink, .10f)); g->FillRectangle(&s, 46 + float(i) * 8.2f, 145.f, 6.4f, 12.f); }
        out.bars.push_back({FUEL, 46, 145, 114.8f, 12, 1, 14, l.ink, l.red, -1, 0});
    }
    if (c.gear) out.sevens.push_back({GEAR, 208, 132, 20, 30, 1, l.accent}), text("GEAR", l.font, 9.5f, 238, 155, l.ink, -1, .9f, .6f);
    fitted(c.badge, l.badge, 11, 352, 144, 130, l.ink, .85f, 1.6f);
}
inline void Painter::bike() {
    // the display, under the dial's edge
    house(120, 58, 214, 134, 20);
    G::GraphicsPath p;
    rounded(p, 208, 72, 114, 94, 7);
    const bool lit = c.night;
    G::LinearGradientBrush b(G::RectF(208, 71, 114, 96), col(lit ? mix(l.glow, 0, .45f) : 0xAEB9A8), col(lit ? mix(l.glow, 0, .65f) : 0x8F9B8A), 90);
    g->FillPath(&b, &p);
    G::Pen e(col(0, .6f), 2);
    g->DrawPath(&e, &p);
    const uint32_t seg = lit ? 0xF4FBFF : 0x14180F;
    out.sevens.push_back({SPEED, 232, 82, 80, 42, 3, seg});
    text(unit(), l.font, 10, 312, 134, seg, 1, .9f);
    if (c.fuel) {
        for (int i = 0; i < 8; i++) { G::SolidBrush s(col(seg, .10f)); g->FillRectangle(&s, 246 + float(i) * 8.2f, 146.f, 6.4f, 9.f); }
        text("F", l.font, 10, 238, 151, seg, 0, .9f);
        out.bars.push_back({FUEL, 246, 146, 65.6f, 9, 1, 8, seg, seg, -1, 0});
    }
    revDial(106, 106, 98, l.font == MICHROMA ? 15.f : 19.f, false), lamps(266, 179, 19);
    badge(106, 106 + 34, 80, 8);
}
inline void Painter::layout(bool really) {
    const float r = 100;
    auto twin = [&](float gap, auto left, auto right) {
        size(24 + 4 * r + gap, 24 + 2 * r);
        if (really) house(4, 4, out.width - 8, out.height - 8, r + 8), left(12 + r, 12 + r), right(12 + 3 * r + gap, 12 + r);
    };
    const float num = l.font == MICHROMA || l.font == RUSSO ? 14.5f : l.font == LIMELIGHT || l.font == MARCELLUS ? 18.f : 18.5f, spd = num * (c.top / c.step > 11 ? .80f : c.top / c.step > 9 ? .88f : .95f);
    if (c.altitude) return twin(8, [&](float x, float y) { heightDial(x, y, r, 19); }, [&](float x, float y) { speedDial(x, y, r, true, spd); }), really ? lamps(out.width / 2, out.height - 24, 20) : void();
    Layout as = l.layout;
    if (!c.revs && (as == TWIN || as == TRIO || as == BIKE)) as = SINGLE;
    switch (as) {
    case TWIN:
        if (l.minis && c.fuel) {
            twin(78, [&](float x, float y) { revDial(x, y, r, num, false); }, [&](float x, float y) { speedDial(x, y, r, false, spd); });
            if (really) small(FUEL, 12 + 2 * r + 39, 66, 35, "FUEL"), small(HEALTH, 12 + 2 * r + 39, 158, 35, "ENGINE"), lamps(12 + 2 * r + 39, 112, 17);
        } else {
            twin(8, [&](float x, float y) { revDial(x, y, r, num, false); }, [&](float x, float y) { speedDial(x, y, r, true, spd); });
            if (really) lamps(out.width / 2, out.height - 24, 20);
        }
        return;
    case TRIO: {
        size(482, 246);
        if (!really) return;
        const float x = 246, y = 123;
        if (l.plate != BARE) house(4, 48, out.width - 8, 150, 75);
        const float keep = spd * .82f;
        {   // the speed dial, tucked behind the big one
            const float f = bezel(96, 134, 84);
            face(96, 134, f);
            scale(96, 134, f, -150, 220, c.top, c.step, c.step >= 40 ? 4 : 2, -1, keep, c.top / c.step > 10 ? c.step * 2 : 0.f);
            text(unit(), l.font, 11, 96, 134 + f * .62f, ink, 0, .85f);
            glass(96, 134, f);
            needle(SPEED, 96, 134, f, -150, 220, c.top);
        }
        {
            const float f = bezel(400, 146, 66);
            face(400, 146, f);
            badge(400, 146 + f * .56f, f * 1.1f, 7.5f);
            const float a0 = c.fuel ? -20.f : -60.f, a1 = 140;
            for (int i = 0; i <= 4 && c.fuel; i++) tick(400, 146, a0 + a1 * float(i) / 4, f * (i % 2 ? .84f : .76f), f * .94f, i % 2 ? 1.2f : 2.4f, i ? ink : l.red);
            if (c.fuel) {
                const float e = rad(a0), h = rad(a0 + a1);
                text("E", l.font, 13, 400 + f * .60f * std::cos(e), 146 + f * .60f * std::sin(e), l.red), text("F", l.font, 13, 400 + f * .60f * std::cos(h), 146 + f * .60f * std::sin(h), ink, 0, 1, 0, true);
                text("FUEL", l.font, 9, 400 - f * .1f, 146 - f * .30f, ink, 0, .8f, .6f);
                out.dials.push_back({FUEL, 400, 146, f * .72f, f * .16f, a0, a1, 1, 3.4f, l.hand, l.needle, 8});
            }
            glass(400, 146, f);
        }
        revDial(x, y, 112, num * 1.18f, true);
        lamp(4, 380, 164), lamp(0, 72, 164), lamp(1, 93, 168), lamp(2, 114, 164), lamp(3, x, 38);
        return;
    }
    case SCREEN: size(460, 208); if (really) screen(); return;
    case FAN: size(480, 218); if (really) fan(); return;
    case RIBBON: size(480, c.revs ? 188.f : 140.f); if (really) ribbon(); return;
    case VFD: size(460, 188); if (really) vfd(); return;
    case BIKE: size(340, 212); if (really) bike(); return;
    default: break;
    }
    const float R = 108;
    size(24 + 2 * R, 24 + 2 * R);
    if (!really) return;
    const float x = 12 + R, y = 12 + R;
    if (l.plate != BARE) house(4, 4, out.width - 8, out.height - 8, l.plate == METAL || l.plate == PAINT ? 26.f : R + 8);
    const float f = bezel(x, y, R);
    face(x, y, f);
    scale(x, y, f, l.start, l.sweep, c.top, c.step, minorOf(c.step), -1, spd * 1.05f);
    text(unit(), l.font, 12, x, y - f * .30f, ink, 0, .85f);
    if (c.revs) {
        const float m = f * .30f, my = y + f * .47f;
        disc(x, my, m, dark() ? 0 : 0xFFFFFF, .18f), ring(x, my, m, 1, ink, .35f);
        scale(x, my, m, -120, 240, c.revTop, c.revStep < 1 ? 1.f : c.revStep, 1, c.red, 0);
        lamp(4, x - f * .33f, y + f * .13f), lamp(0, x - f * .38f, y + f * .32f), lamp(1, x + f * .33f, y + f * .13f), lamp(2, x + f * .38f, y + f * .32f);
        text("RPM", l.font, 7, x, my + m * .55f, ink, 0, .85f, .4f);
        out.dials.push_back({REVS, x, my, m * .78f, m * .15f, -120, 240, c.revTop, 2, SLIM, l.needle, 3.5f});
        badge(x, y - f * .46f, f * .7f, 8);
        if (c.gear) out.digits.push_back({GEAR, x, y + f * .87f, 15, 0, true});
    } else {
        badge(x, y + f * (c.fuel ? .30f : .42f), f * .8f, 8.5f);
        fuelMini(x, y + f * .86f, f * .28f), lamps(x, y + f * .47f, 18);
    }
    glass(x, y, f);
    needle(SPEED, x, y, f, l.start, l.sweep, c.top);
}
// The digits, hubs and lamps, on a strip under the dashboard.
inline void Painter::sprites(G::Bitmap& b, float top) {
    const char* chars = "0123456789RNPD";
    const float s = c.scale;
    float y = top;
    g->SetCompositingMode(G::CompositingModeSourceCopy);  // the housing's shadow ends here
    G::SolidBrush none(G::Color(0, 0, 0, 0));
    g->FillRectangle(&none, 0.f, std::ceil(out.height) + 1, 4000.f, 4000.f);
    g->SetCompositingMode(G::CompositingModeSourceOver);
    const bool lcd = l.layout == SCREEN;
    for (int small = 0; small < 2; small++) {
        const float h = small ? 22.f : 38.f;  // the cell; the numeral is 78% of it
        out.glyphH[small] = h;
        for (int red = 0; red < 2; red++) {
            float x = 2;
            for (int i = 0; i < 14; i++) {
                const std::string t(1, chars[i]);
                const float size = h * .95f, w = i < 10 ? widthOf("0", l.font, size) + h * .12f : widthOf(t, l.font, size) + h * .12f;
                text(t, l.font, size, x + w / 2, y + h / 2, red ? mix(l.red, 0xFFFFFF, .12f) : small && c.altitude ? 0xF4F6F8 : l.layout == FAN || l.layout == RIBBON ? 0xF5EBD8 : lcd ? 0xFFFFFF : ink, 0, 1, 0, !red);
                out.glyph[small][red][i] = {x * s, y * s, w * s, h * s};
                x += w + 3;
            }
            y += h + 2;
        }
    }
    float x = 2;
    auto hub = [&](float r, Part* p) {
        const float cx = x + r + 2, cy = y + r + 2;
        soft(cx, cy + 1, r - 1, 2.5f, .5f);
        const bool bright = l.bezel == CHROME || l.bezel == BRASS || l.bezel == STEEL;
        const std::vector<std::pair<float, uint32_t>> metal = bright ? l.bezel == BRASS ? std::vector<std::pair<float, uint32_t>>{{0, 0xFFF0BE}, {.6f, 0xA97B2C}, {1, 0x5F4313}} : std::vector<std::pair<float, uint32_t>>{{0, 0xFFFFFF}, {.6f, 0x8D949B}, {1, 0x43484E}} : std::vector<std::pair<float, uint32_t>>{{0, 0x4B4F55}, {.5f, 0x1D1F22}, {1, 0x0B0C0D}};
        for (float q = r; q > 0; q -= .75f) {  // a dome: bright at the top, dark at the foot
            const float t = 1 - q / r;
            disc(cx, cy - t * r * .30f, q, mix(metal[2].second, metal[0].second, t * t * .9f + .08f));
        }
        ring(cx, cy, r - .5f, 1, metal[1].second);
        disc(cx, cy, r * .42f, bright ? 0x2A2D31 : 0x33373C);
        *p = {(cx - r - 2) * s, (cy - r - 2) * s, (2 * r + 4) * s, (2 * r + 4) * s};
        x += 2 * r + 8;
    };
    hub(12, &out.hub), hub(6, &out.smallHub);
    const uint32_t lampInk[] = {0xFFB020, 0xFFB020, 0xFF4136, 0xFF3B30, 0xFF4136, 0x3FD468, 0x4C9BFF};  // the last three: the engine about to fail, low beam, high beam
    for (int i = 0; i < 7; i++) {
        const float cx = x + 9, cy = y + 13;
        disc(cx, cy, 8.5f, lampInk[i], .20f);
        G::Pen p(col(lampInk[i]), 1.5f);
        G::SolidBrush f(col(lampInk[i]));
        if (i == 0) {  // a pump
            g->DrawRectangle(&p, cx - 4.5f, cy - 4.5f, 6.f, 9.f), g->FillRectangle(&f, cx - 3.f, cy - 3.f, 3.f, 2.6f);
            g->DrawLine(&p, cx + 1.5f, cy + 1, cx + 3.6f, cy + 1), g->DrawLine(&p, cx + 3.6f, cy + 3, cx + 3.6f, cy - 2.6f);
        } else if (i == 1 || i == 4) {  // an engine
            G::PointF q[] = {{cx - 5, cy - 1.5f}, {cx - 3, cy - 1.5f}, {cx - 3, cy - 3.2f}, {cx + 2, cy - 3.2f}, {cx + 3.6f, cy - 1.2f}, {cx + 5.4f, cy - 1.2f}, {cx + 5.4f, cy + 3.4f}, {cx - 2, cy + 3.4f}, {cx - 3.4f, cy + 2}, {cx - 5, cy + 2}};
            g->DrawPolygon(&p, q, 10), g->DrawLine(&p, cx - 1.6f, cy - 5, cx + 1.6f, cy - 5);
        } else if (i == 2) {
            g->DrawEllipse(&p, cx - 5.2f, cy - 5.2f, 10.4f, 10.4f), g->FillRectangle(&f, cx - .9f, cy - 3.2f, 1.8f, 4.f), g->FillEllipse(&f, cx - 1, cy + 1.7f, 2.f, 2.f);
        } else if (i > 4) {  // a headlight, its beams level or dipped
            G::GraphicsPath d;
            d.AddArc(cx - 3.2f, cy - 4.2f, 7.4f, 8.4f, -90, 180), d.AddLine(cx + .5f, cy + 4.2f, cx + .5f, cy - 4.2f), d.CloseFigure();
            g->DrawPath(&p, &d);
            for (int k = 0; k < 4; k++) { const float by = cy - 3.6f + 2.4f * float(k); g->DrawLine(&p, cx - 1.3f, by, cx - 5.6f, by + (i == 5 ? 1.7f : 0)); }
        } else disc(cx, cy, 6, lampInk[3]), disc(cx - 1.5f, cy - 1.5f, 2.2f, 0xFFFFFF, .6f);
        out.lamp[i] = {(cx - 9) * s, (cy - 9) * s, 18 * s, 18 * s};
        x += 20;
    }
    (void)b;
}
inline Face Painter::paint() {
    ink = c.night ? (dark() || l.layout == FAN || l.layout == RIBBON ? l.glow : mix(l.ink, l.glow, .35f)) : l.ink;
    if (c.night && !dark() && l.layout != RIBBON && l.layout != FAN) ink = l.ink;
    dim = mix(ink, l.face0, .35f);
    if (l.layout == SCREEN || l.layout == VFD) ink = l.ink;
    layout(false);
    const float strip = 2 * (22 + 2) + 2 * (38 + 2) + 32, widest = std::max(out.width, 480.f);
    out.scale = c.scale, out.night = c.night;
    out.w = int(std::ceil(widest * c.scale)), out.h = int(std::ceil((out.height + 2 + strip) * c.scale));
    G::Bitmap b(out.w, out.h, PixelFormat32bppPARGB);
    G::Graphics gr(&b);
    gr.SetSmoothingMode(G::SmoothingModeAntiAlias), gr.SetPixelOffsetMode(G::PixelOffsetModeHalf);
    gr.ScaleTransform(c.scale, c.scale);
    g = &gr;
    layout(true);
    sprites(b, std::ceil(out.height) + 2);
    gr.Flush(G::FlushIntentionSync);
    G::BitmapData d;
    G::Rect all(0, 0, out.w, out.h);
    out.pixels.resize(size_t(out.w) * size_t(out.h));
    if (b.LockBits(&all, G::ImageLockModeRead, PixelFormat32bppPARGB, &d) == G::Ok) {
        for (int y = 0; y < out.h; y++) memcpy(&out.pixels[size_t(y) * size_t(out.w)], static_cast<const uint8_t*>(d.Scan0) + d.Stride * y, size_t(out.w) * 4);
        b.UnlockBits(&d);
    }
    g = nullptr;
    return std::move(out);
}

// ---- what moves --------------------------------------------------------------------------------------------------------
inline uint32_t rgba(uint32_t rgb, float a) { return rgb << 8 | uint32_t(std::clamp(a, 0.f, 1.f) * 255 + .5f); }
inline float valueOf(What w, const Live& v) {
    return w == SPEED ? v.speed : w == REVS ? v.revs : w == FUEL ? v.fuel : w == HEALTH ? 1.12f - v.health * .62f : std::fmod(std::max(0.f, v.height) / 100, 10.f);
}
inline void hand(Out& o, const Dial& d, float value, bool night) {
    const float t = std::clamp(value / d.max, -.015f, 1.03f), a = rad(d.start + d.sweep * t), cx = std::cos(a), cy = std::sin(a);
    // along, across, in pairs
    auto shape = [&](std::initializer_list<std::pair<float, float>> half, float grow, float dx, float dy, uint32_t k) {
        float q[64];
        int n = 0;
        const size_t m = half.size();
        const auto* h = half.begin();
        for (size_t i = 0; i < 2 * m; i++) {
            const auto [l, w0] = i < m ? h[i] : h[2 * m - 1 - i];
            const float w = (i < m ? 1.f : -1.f) * (w0 + grow);
            q[n++] = d.x + dx + l * cx - w * cy, q[n++] = d.y + dy + l * cy + w * cx;
        }
        o.poly(q, n / 2, k);
    };
    auto all = [&](float grow, float dx, float dy, uint32_t k) {
        const float w = d.width / 2, L = d.len, T = -d.tail;
        if (d.hand == SLIM) shape({{T, w * .8f}, {L * .7f, w * .55f}, {L, w * .30f}}, grow, dx, dy, k);
        else if (d.hand == BLADE) shape({{T, w}, {L * .90f, w * .62f}, {L, .4f}}, grow, dx, dy, k);
        else if (d.hand == CLUB) shape({{T, w * 1.5f}, {T * .55f, w * 1.5f}, {T * .4f, w * .5f}, {L * .62f, w * .42f}, {L * .70f, w * 1.3f}, {L, .4f}}, grow, dx, dy, k);
        else shape({{T, w * .9f}, {std::max(0.f, T), w}, {L, w * .28f}}, grow, dx, dy, k);
    };
    all(.4f, 1.6f, 2.4f, rgba(0, .35f));
    if (night) all(3.2f, 0, 0, rgba(d.colour, .10f)), all(1.4f, 0, 0, rgba(d.colour, .20f));
    all(0, 0, 0, rgba(d.colour, 1));
    if (d.width > 3.5f) shape({{std::max(0.f, -d.tail), d.width * .10f}, {d.len * .8f, d.width * .05f}}, 0, 0, 0, rgba(0xFFFFFF, .28f));
}
inline void seven(Out& o, float x, float y, float w, float h, int digit, uint32_t on, uint32_t off) {
    static const uint8_t k[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    const int bits = digit < 0 ? 0 : digit == 10 ? 0x50 : digit == 11 ? 0x54 : k[digit];  // 10: r, 11: n
    const float t = h * .115f, lean = h * .07f, g = .7f;
    auto at = [&](float px, float py) { return std::pair{x + px * (w - lean) + lean * (1 - py), y + py * h}; };
    auto seg = [&](float x0, float y0, float x1, float y1, bool lit) {
        const auto [ax, ay] = at(x0, y0);
        const auto [bx, by] = at(x1, y1);
        const float dx = bx - ax, dy = by - ay, l = std::max(.01f, std::hypot(dx, dy)), ux = dx / l, uy = dy / l, q = t / 2;
        const float p[] = {ax + ux * g, ay + uy * g, ax + ux * (g + q) - uy * q, ay + uy * (g + q) + ux * q, bx - ux * (g + q) - uy * q, by - uy * (g + q) + ux * q, bx - ux * g, by - uy * g,
                           bx - ux * (g + q) + uy * q, by - uy * (g + q) - ux * q, ax + ux * (g + q) + uy * q, ay + uy * (g + q) - ux * q};
        o.poly(p, 6, lit ? on : off);
    };
    const float l = t / 2 / w, r = 1 - l, u = t / 2 / h, d = 1 - u;
    seg(l, u, r, u, bits & 1), seg(r, u, r, .5f, bits & 2), seg(r, .5f, r, d, bits & 4), seg(l, d, r, d, bits & 8), seg(l, .5f, l, d, bits & 16), seg(l, u, l, .5f, bits & 32), seg(l, .5f, r, .5f, bits & 64);
}
inline int glyphOf(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    return c == 'R' ? 10 : c == 'N' ? 11 : c == 'P' ? 12 : c == 'D' ? 13 : -1;
}
inline void live(const Face& f, const Live& v, Out& o) {
    const float redFlash = v.flash ? 1.f : 0.f;
    for (const Arc& a : f.arcs) {
        const float t = std::clamp(valueOf(a.what, v) / a.max, 0.f, 1.f);
        if (t < .004f) continue;
        const bool hot = a.red >= 0 && valueOf(a.what, v) >= a.red;
        const int n = std::max(2, int(30 * t));
        float q[128];
        for (int i = 0; i <= n; i++) {
            const float k = rad(a.start + a.sweep * t * float(i) / float(n));
            q[2 * i] = a.x + a.r1 * std::cos(k), q[2 * i + 1] = a.y + a.r1 * std::sin(k);
            q[2 * (2 * n + 1 - i)] = a.x + a.r0 * std::cos(k), q[2 * (2 * n + 1 - i) + 1] = a.y + a.r0 * std::sin(k);
        }
        o.poly(q, 2 * n + 2, rgba(hot ? 0xFF3B30 : a.colour, .92f));
        const float k = rad(a.start + a.sweep * t), c = std::cos(k), s = std::sin(k), e = 1.3f;
        const float tip[] = {a.x + (a.r0 - 3) * c - e * s, a.y + (a.r0 - 3) * s + e * c, a.x + (a.r1 + 3) * c - e * s, a.y + (a.r1 + 3) * s + e * c, a.x + (a.r1 + 3) * c + e * s, a.y + (a.r1 + 3) * s - e * c, a.x + (a.r0 - 3) * c + e * s, a.y + (a.r0 - 3) * s - e * c};
        o.poly(tip, 4, rgba(0xFFFFFF, 1));
    }
    for (const Bar& b : f.bars) {
        const float t = std::clamp(valueOf(b.what, v) / b.max, 0.f, 1.f);
        if (b.shape == 2) {  // a pointer that slides
            const float x = b.x + b.w * t, w = 1.7f;
            const float s[] = {x - w + 1.5f, b.y + 1.5f, x + w + 1.5f, b.y + 1.5f, x + w + 1.5f, b.y + b.h, x - w + 1.5f, b.y + b.h}, p[] = {x - w, b.y, x + w, b.y, x + w, b.y + b.h, x - w, b.y + b.h};
            o.poly(s, 4, rgba(0, .35f)), o.poly(p, 4, rgba(b.colour, 1));
            continue;
        }
        const float each = b.w / float(b.count);
        for (int i = 0; i < b.count && float(i) < t * float(b.count) - .02f; i++) {
            const float k = float(i) / float(std::max(1, b.count - 1)), h = b.shape == 1 ? 12 + 40 * k * k : b.h, w = b.shape == 1 ? 5.f : each * .78f, x = b.x + each * float(i), y = b.shape == 1 ? b.y - h : b.y;
            const bool red = b.what == FUEL ? t < .15f : b.redFrom >= 0 && float(i) / float(b.count) * b.max >= b.redFrom;
            const float p[] = {x, y, x + w, y, x + w, y + h, x, y + h};
            o.poly(p, 4, rgba(red ? b.red : b.colour, 1));
        }
    }
    for (const Seven& s : f.sevens) {
        int value = int(std::fabs(v.speed) + .5f);
        const float each = s.w / float(s.digits), w = each * .82f;
        for (int i = s.digits - 1; i >= 0; i--) {
            const int g = s.what == GEAR ? (v.gear.empty() ? -1 : std::min(glyphOf(v.gear[0]), 11)) : i < s.digits - 1 && !value ? -1 : value % 10;
            seven(o, s.x + each * float(i), s.y, w, s.h, g, rgba(s.colour, 1), rgba(s.colour, .07f)), value /= 10;
        }
    }
    for (const Digits& d : f.digits) {
        char t[16];
        if (d.what == GEAR) snprintf(t, sizeof t, "%s", v.gear.c_str());
        else snprintf(t, sizeof t, "%d", int((d.what == SPEED ? std::fabs(v.speed) : std::max(0.f, v.height)) + .5f));
        const float cell = d.h / .72f, k = cell / f.glyphH[d.small];
        const bool red = d.what == GEAR && redFlash > 0;
        float w = 0;
        for (char* c = t; *c; c++) if (const int g = glyphOf(*c); g >= 0) w += f.glyph[d.small][red][g].sw / f.scale * k;
        float x = d.align < 0 ? d.x : d.align > 0 ? d.x - w : d.x - w / 2;
        for (char* c = t; *c; c++) if (const int g = glyphOf(*c); g >= 0) {
            const Part& p = f.glyph[d.small][red][g];
            const float gw = p.sw / f.scale * k;
            o.part(p, x, d.y - cell / 2, gw, cell, 1), x += gw;
        }
    }
    for (const Dial& d : f.dials) {
        hand(o, d, valueOf(d.what, v), f.night);
        if (d.hub > 0) {
            const Part& p = d.hub > 8 ? f.hub : f.smallHub;
            const float r = d.hub * 1.17f;
            o.part(p, d.x - r, d.y - r, 2 * r, 2 * r, 1);
        }
    }
    const bool on[] = {v.fuel < .12f, v.health < .6f, v.handbrake, v.flash, v.beams > 0};
    for (const Lamp& l : f.lamps) if (on[l.what]) o.part(f.lamp[l.what == 1 && v.health < .25f ? 4 : l.what == 4 ? v.beams > 1 ? 6 : 5 : l.what], l.x - 9, l.y - 9, 18, 18, 1);
}
}  // namespace dash
