// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// m_dial.hpp - Sport HUD's "M View" for the 6WA's colour head-up display: the curved engine speed scale with its red zone,
// the shift lights above it and the gear, as filled polygons in nbt_cluster's areas 0x04 / 0x05. While the phone guides,
// its arrow stands above the gauge in the same area, small (smallArrow).
// After Sport HUD by ryseek, https://github.com/dmorgan2010/sport-hud (docs/m-view.png, renderer/render.cpp mView()),
// PolyForm Noncommercial License 1.0.0 (NOTICE.md). Sport HUD sends video to an NBT Evo's display. This display takes
// filled polygons only: a picture sent to its 286 x 150 area 0x15 is accepted and not shown (Metsavend's F11, discussion
// 85). So the shapes are made for its own pixels, x 24..144 and y 0..112 there (the owner's F10 cuts at y 115 or 116,
// photos 2026-12-25; the F11 of that discussion at 120): whole numbers, edges level, upright or at
// 45 degrees, strokes of an even width.
// A whole picture is some 60 messages of 15 ms, so between two of them only what changed is drawn over it: a piece of the
// scale, a light, the gear (on a black box; black is nothing on a windscreen).
// Pure: no MOST, no files; test_m_gauge_host.cpp.
#ifndef M_DIAL_HPP
#define M_DIAL_HPP

#include <math.h>
#include <stddef.h>
#include "gv_shapes.hpp"
#include "m_gauge.hpp"

namespace mdial {
using mgauge::Pt;
using mgauge::Polygon;
using mgauge::Scale;

// the colour HUD's palette (fkt 21B), Metsavend's F11, discussion 56: 24 colours shown on the car
const unsigned char kAmber = 0x02, kWhite = 0x04, kRed = 0x05, kBlack = 0x09, kGrey = 0x0D;
struct Shape { unsigned char colour; Polygon p; };
typedef std::vector<Shape> Shapes;
inline void add(Shapes& out, unsigned char colour, const Polygon& p) { Shape s; s.colour = colour; s.p = p; out.push_back(s); }
inline Pt pt(int x, int y) { const Pt p = { x, y }; return p; }
inline Polygon box(int x0, int y0, int x1, int y1) {
    Polygon p; p.push_back(pt(x0, y0)); p.push_back(pt(x1, y0)); p.push_back(pt(x1, y1)); p.push_back(pt(x0, y1));
    return p;
}

// The scale: a slope of 45 degrees, a short bend and a long flat part, 6 thick. It is cut into steps with whole corners,
// so a piece drawn over another covers it exactly.
const int kTop = 70, kSlope = 16, kBend = 3, kBendEnd = 55, kFlat = 88, kSteps = kSlope + kBend + kFlat;
inline Pt upper(int i) {
    static const int b[kBend][2] = { { -14, 6 }, { -10, 3 }, { -4, 1 } };
    if (i < kSlope) return pt(kBendEnd - 14 - (kSlope - i), kTop + 6 + (kSlope - i));
    if (i < kSlope + kBend) return pt(kBendEnd + b[i - kSlope][0], kTop + b[i - kSlope][1]);
    return pt(kBendEnd + i - kSlope - kBend, kTop);
}
inline Pt lower(int i) {
    static const int b[kBend][2] = { { -10, 10 }, { -7, 8 }, { -3, 6 } };
    if (i < kSlope) return pt(kBendEnd - 10 - (kSlope - i), kTop + 10 + (kSlope - i));
    if (i < kSlope + kBend) return pt(kBendEnd + b[i - kSlope][0], kTop + b[i - kSlope][1]);
    return pt(kBendEnd + i - kSlope - kBend, kTop + 6);
}
// a corner on the line between its neighbours is left out
inline void corner(Polygon& p, const Pt& n) {
    if (p.size() > 1) {
        const Pt &a = p[p.size() - 2], &b = p[p.size() - 1];
        if ((b.x - a.x) * (n.y - b.y) == (b.y - a.y) * (n.x - b.x) && (b.x - a.x) * (n.x - b.x) + (b.y - a.y) * (n.y - b.y) > 0) p.pop_back();
    }
    p.push_back(n);
}
inline Polygon piece(int from, int to) {
    Polygon p;
    for (int i = from; i <= to; ++i) corner(p, upper(i));
    for (int i = to; i >= from; --i) corner(p, lower(i));
    return p;
}
// how far along the scale a step is, by the middle of its thickness
inline double along(int step) {
    double d = 0;
    for (int i = 1; i <= step; ++i) {
        const Pt a = upper(i - 1), b = lower(i - 1), c = upper(i), e = lower(i);
        d += hypot((c.x + e.x - a.x - b.x) / 2.0, (c.y + e.y - a.y - b.y) / 2.0);
    }
    return d;
}
inline int step(int rpm, const Scale& s) {
    const int r = rpm < 0 ? 0 : rpm > s.maximum ? s.maximum : rpm;
    const double want = along(kSteps) * r / s.maximum;
    int i = 0;
    while (i < kSteps && along(i + 1) <= want) ++i;
    return i < kSteps && want - along(i) > along(i + 1) - want ? i + 1 : i;
}

// The shift lights: six amber ones over the last 500 rpm before the red line, then three red ones; an outline when off
const int kLights = 9, kAmberLights = 6, kLightTop = kTop - 9, kLightHeight = 6;
inline int lights(int rpm, const Scale& s) {
    if (rpm >= s.red) return kLights;
    const int over = rpm - (s.red - 500);
    return over < 0 ? 0 : over * kAmberLights / 500 + 1;
}
inline Polygon light(int i, bool inside) {
    const int x = 55 + 9 * i, w = i == kLights - 1 ? 10 : 7, y0 = kLightTop, y1 = kLightTop + kLightHeight;
    Polygon p;
    if (inside) {   // the slanted edges look as wide as the level ones
        p.push_back(pt(x + 3, y1 - 1)); p.push_back(pt(x + 7, y0 + 1)); p.push_back(pt(x + 3 + w, y0 + 1)); p.push_back(pt(x + w - 1, y1 - 1));
    } else {
        p.push_back(pt(x, y1)); p.push_back(pt(x + 6, y0)); p.push_back(pt(x + 6 + w, y0)); p.push_back(pt(x + w, y1));
    }
    return p;
}
inline unsigned char lightColour(int i) { return i < kAmberLights ? kAmber : kRed; }

// Letters 12 x 10, strokes 3 wide and 2 high, in pieces without holes, none crossing itself
inline void outline(std::vector<Polygon>& out, const signed char* v, size_t n, bool mirrored = false) {
    Polygon p;
    for (size_t i = 0; i + 1 < n; i += 2) p.push_back(pt(mirrored ? 12 - v[i] : v[i], v[i + 1]));
    out.push_back(p);
}
#define M_OUT(...) do { static const signed char v[] = { __VA_ARGS__ }; outline(out, v, sizeof(v)); } while (0)
#define M_BOTH(...) do { static const signed char v[] = { __VA_ARGS__ }; outline(out, v, sizeof(v)); outline(out, v, sizeof(v), true); } while (0)
inline std::vector<Polygon> letter(char c) {
    std::vector<Polygon> out;
    switch (c) {
        case '0': M_BOTH(6,0, 0,0, 0,10, 6,10, 6,8, 3,8, 3,2, 6,2); break;
        case '1': M_OUT(1,3, 4,0, 8,0, 8,10, 5,10, 5,3); break;
        case '2': M_OUT(0,0, 12,0, 12,6, 3,6, 3,8, 12,8, 12,10, 0,10, 0,4, 9,4, 9,2, 0,2); break;
        case '3': M_OUT(0,0, 12,0, 12,10, 0,10, 0,8, 9,8, 9,6, 2,6, 2,4, 9,4, 9,2, 0,2); break;
        case '4': M_OUT(5,0, 7,0, 7,2, 3,6, 7,6, 7,8, 0,8, 0,5);
                  M_OUT(7,0, 10,0, 10,6, 12,6, 12,8, 10,8, 10,10, 7,10); break;
        case '5': M_OUT(0,0, 12,0, 12,2, 3,2, 3,4, 12,4, 12,10, 0,10, 0,8, 9,8, 9,6, 0,6); break;
        case '6': M_OUT(0,0, 12,0, 12,2, 3,2, 3,4, 6,4, 6,6, 3,6, 3,8, 6,8, 6,10, 0,10);
                  M_OUT(6,4, 12,4, 12,10, 6,10, 6,8, 9,8, 9,6, 6,6); break;
        case '7': M_OUT(0,0, 12,0, 12,3, 5,10, 1,10, 9,2, 0,2); break;
        case '8': M_BOTH(6,0, 0,0, 0,10, 6,10, 6,8, 3,8, 3,6, 6,6, 6,4, 3,4, 3,2, 6,2); break;
        case '9': M_OUT(0,0, 12,0, 12,10, 0,10, 0,8, 9,8, 9,2, 3,2, 3,4, 9,4, 9,6, 0,6); break;
        case 'N': M_OUT(0,0, 3,0, 9,6, 9,0, 12,0, 12,10, 9,10, 3,4, 3,10, 0,10); break;
        case 'P': case 'R':
            M_OUT(0,0, 6,0, 6,2, 3,2, 3,5, 6,5, 6,7, 3,7, 3,10, 0,10);
            M_OUT(6,0, 12,0, 12,7, 6,7, 6,5, 9,5, 9,2, 6,2);
            if (c == 'R') M_OUT(5,7, 9,7, 12,10, 8,10);
            break;
        default: break;
    }
    return out;
}
// the scale's numbers, 4 x 5 with strokes of 1, the least these digits can have: the gear is the number to see first
inline std::vector<Polygon> digit(int n) {
    std::vector<Polygon> out;
    switch (n) {
        case 0: M_OUT(0,0, 4,0, 4,1, 1,1, 1,5, 0,5); M_OUT(3,1, 4,1, 4,5, 1,5, 1,4, 3,4); break;
        case 2: M_OUT(0,0, 4,0, 4,3, 1,3, 1,4, 4,4, 4,5, 0,5, 0,2, 3,2, 3,1, 0,1); break;
        case 4: M_OUT(0,0, 1,0, 1,2, 3,2, 3,0, 4,0, 4,5, 3,5, 3,3, 0,3); break;
        case 6: M_OUT(0,0, 4,0, 4,1, 1,1, 1,5, 0,5); M_OUT(1,2, 4,2, 4,5, 1,5, 1,4, 3,4, 3,3, 1,3); break;
        case 8: M_OUT(0,0, 4,0, 4,1, 1,1, 1,5, 0,5); M_OUT(3,1, 4,1, 4,5, 1,5, 1,4, 3,4); M_OUT(1,2, 3,2, 3,3, 1,3); break;
        default: break;
    }
    return out;
}
#undef M_OUT
#undef M_BOTH
inline void write(Shapes& out, const std::vector<Polygon>& v, int left, int top) {
    for (size_t i = 0; i < v.size(); ++i) {
        Polygon p;
        for (size_t k = 0; k < v[i].size(); ++k) p.push_back(pt(left + v[i][k].x, top + v[i][k].y));
        add(out, kWhite, p);
    }
}
// the gear: a letter 23 x 19, each stroke 6 wide and 4 high (3 or 4 in the middle). Its left edge is where the scale's bend
// ends, its foot the lowest thing of all
const int kGearLeft = kBendEnd - 2, kGearTop = kTop + 23, kGearWidth = 23, kGearHeight = 19;
const int kFoot = kGearTop + kGearHeight;             // 112: some 3 above where the HUD cuts
inline void writeGear(Shapes& out, char c) {
    static const int y[] = { 0, 2, 4, 6, 8, 10, 11, 13, 15, 17, 19 };
    std::vector<Polygon> v = letter(c);
    for (size_t i = 0; i < v.size(); ++i)
        for (size_t k = 0; k < v[i].size(); ++k) v[i][k] = pt((v[i][k].x * kGearWidth + 6) / 12, y[v[i][k].y]);
    write(out, v, kGearLeft, kGearTop);
}

// what the picture shows
struct View {
    int step, lights; char gear;
    bool operator==(const View& o) const { return step == o.step && lights == o.lights && gear == o.gear; }
};
inline View viewOf(int rpm, int gearCode, const Scale& s) {
    const View v = { step(rpm, s), lights(rpm, s), mgauge::gearOf(gearCode) };
    return v;
}

// the scale without the engine speed: grey, red from the red line on
inline void unlit(Shapes& out, int from, int to, int red) {
    if (from < red) add(out, kGrey, piece(from, to < red ? to : red));
    if (to > red) add(out, kRed, piece(from > red ? from : red, to));
}

// the whole picture; shapes of one colour together, as a colour is a message too
inline Shapes whole(const View& v, const Scale& s) {
    Shapes out;
    if (v.step < kSteps) unlit(out, v.step, kSteps, step(s.red, s));
    for (int i = kLights - 1; i >= 0; --i) add(out, lightColour(i), light(i, false));
    for (int i = v.lights; i < kLights; ++i) add(out, kBlack, light(i, true));
    if (v.step > 0) add(out, kWhite, piece(0, v.step));
    // a mark under every thousand on the flat part, a number under every second one, clear of the slope and the edge
    for (int n = 0; n <= s.maximum; n += 1000) {
        const int i = step(n, s), x = lower(i).x > 142 ? 142 : lower(i).x;
        if (i >= kSlope + kBend) add(out, kWhite, box(x - 1, kTop + 7, x + 1, kTop + 9));
        if (n == 0) write(out, digit(0), 28, kTop + 32);
        else if (n % 2000 == 0 && n < 10000 && i >= kSlope) write(out, digit(n / 1000), x < 55 ? 53 : x - 2, kTop + 11);
    }
    writeGear(out, v.gear);
    return out;
}
// from one picture to the next, drawn over it
inline Shapes change(const View& a, const View& b, const Scale& s) {
    Shapes out;
    if (b.step > a.step) add(out, kWhite, piece(a.step, b.step));
    else if (b.step < a.step) unlit(out, b.step, a.step, step(s.red, s));
    for (int i = a.lights; i < b.lights; ++i) add(out, lightColour(i), light(i, false));
    for (int i = b.lights; i < a.lights; ++i) add(out, kBlack, light(i, true));
    if (a.gear != b.gear) {
        add(out, kBlack, box(kGearLeft - 1, kGearTop - 1, kGearLeft + kGearWidth + 1, kGearTop + kGearHeight));
        writeGear(out, b.gear);
    }
    return out;
}

// ---- the phone's arrow above the gauge --------------------------------------------------------------------------------
// BMW's shapes as nbt_cluster picks them, as large as x 34..134, y 3..57 takes them. Filled polygons only: a circle as one,
// a line as a band a segment. The near views' red border goes (too thin when small), their dark red side roads are grey.
const int kArrowX = 84, kArrowY = 30, kArrowWidth = 100, kArrowHeight = 54;
inline int arrowColour(uint32_t rgba) {              // -1: left out
    switch (rgba) {
        case 0xE12237FFu: case 0x4C5A51FFu: return -1;
        case 0x5C1417FFu: case 0x323232FFu: case 0x98D9AEFFu: return kGrey;
        default: return gv::fillIndex(rgba) == 0x0A ? kBlack : kWhite;
    }
}
inline Pt rounded(double x, double y) { return pt((int)floor(x + 0.5), (int)floor(y + 0.5)); }
// number: a roundabout's exit (1 to 9), in its ring; 0: none
inline Shapes smallArrow(const gv::Items& all, int number) {
    gv::Items v, seen;                               // seen: what is not black, which has to fit
    for (size_t i = 0; i < all.size(); ++i) {
        const int c = arrowColour(all[i].rgba);
        if (c < 0 || all[i].p.empty()) continue;
        v.push_back(all[i]);
        if (c != kBlack) seen.push_back(all[i]);
    }
    Shapes out;
    if (seen.empty()) return out;
    int x0, y0, x1, y1;
    gv::bounds(seen, x0, y0, x1, y1);
    const double fx = (double)kArrowWidth / (x1 > x0 ? x1 - x0 : 1), fy = (double)kArrowHeight / (y1 > y0 ? y1 - y0 : 1);
    const double f = fx < fy ? fx : fy, cx = (x0 + x1) / 2.0, cy = (y0 + y1) / 2.0;
    for (size_t i = 0; i < v.size(); ++i) {
        const gv::Item& it = v[i];
        const unsigned char c = (unsigned char)arrowColour(it.rgba);
        std::vector<carrow::V> q;
        for (size_t k = 0; k < it.p.size(); ++k) q.push_back(carrow::mk(kArrowX + (it.p[k].x - cx) * f, kArrowY + (it.p[k].y - cy) * f));
        Polygon p;
        if (it.kind == gv::kFill) {
            for (size_t k = 0; k < q.size(); ++k) p.push_back(rounded(q[k].x, q[k].y));
            add(out, c, p);
        } else if (it.kind == gv::kCircle) {
            const double r = it.size * f / 2;
            const int n = r < 4 ? 8 : r < 12 ? 16 : 24;
            for (int k = 0; r >= 0.75 && k < n; ++k) p.push_back(rounded(q[0].x + r * cos(2 * M_PI * k / n), q[0].y + r * sin(2 * M_PI * k / n)));
            if (!p.empty()) add(out, c, p);
        } else {
            const double h = it.size * f > 1 ? it.size * f / 2 : 0.5;
            for (size_t k = 0; k + 1 < q.size(); ++k) {
                const double len = hypot(q[k + 1].x - q[k].x, q[k + 1].y - q[k].y);
                if (len < 0.01) continue;
                const double ux = (q[k + 1].x - q[k].x) / len * h, uy = (q[k + 1].y - q[k].y) / len * h;
                Polygon b;
                b.push_back(rounded(q[k].x - ux - uy, q[k].y - uy + ux)); b.push_back(rounded(q[k].x - ux + uy, q[k].y - uy - ux));
                b.push_back(rounded(q[k + 1].x + ux + uy, q[k + 1].y + uy - ux)); b.push_back(rounded(q[k + 1].x + ux - uy, q[k + 1].y + uy + ux));
                add(out, c, b);
            }
        }
    }
    gv::NumberAt at;
    if (number > 0 && number < 10 && gv::exitNumberAt(all, false, at)) {
        const Pt m = rounded(kArrowX + (at.x - cx) * f, kArrowY + (at.y - cy) * f);
        add(out, kBlack, box(m.x - 7, m.y - 6, m.x + 7, m.y + 6));
        write(out, letter((char)('0' + number)), m.x - 6, m.y - 5);
    }
    return out;
}

}  // namespace mdial
#endif
