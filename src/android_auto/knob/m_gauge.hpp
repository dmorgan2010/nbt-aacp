// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// m_gauge.hpp - Sport HUD's "M View" in a 6WA's windscreen HUD while nothing guides: the engine speed as a rising band
// with a mark at the red line, the speed in digits above it, the gear beside it. nbt_cluster draws it (Gauge there), so
// one program has the display terminal and decides between the guidance and the gauge.
// The picture, its areas and its limits are from Sport HUD by ryseek, https://github.com/dmorgan2010/sport-hud, branch
// f10/nbt-6wa (nbt/display.hpp, nbt/terminal.hpp, src/telemetry.hpp), PolyForm Noncommercial License 1.0.0 (NOTICE.md).
// This picture is the plain layout's. The colour HUD's (nbt_cluster's kF15Hud: F11 / F15, some F10) is m_dial.hpp.
// It shows in every gear, also while driving (the car's owner, 2026-12-24); Sport HUD's own F10 build only in Park.
// Pure: no MOST, no files; test_m_gauge_host.cpp.
#ifndef M_GAUGE_HPP
#define M_GAUGE_HPP

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "cluster_arrows.hpp"

namespace mgauge {

typedef carrow::Pt Pt;
typedef std::vector<Pt> Polygon;

// the 6WA HUD's areas: a pair of drawing buffers, a line of text at the top, the big number, its unit; 0x01 holds all
const unsigned kArea = 0x01, kDrawA = 0x07, kDrawB = 0x08, kTop = 0x0C, kNumber = 0x10, kUnit = 0x0D;
const unsigned char kFill = 2;                       // the fill colour (21B), very light
const int kMinX = 33, kMaxX = 87, kMinY = 29, kMaxY = 73;   // what of the buffers the HUD shows
const int kRpmKeptMs = 60000;                        // an engine speed is kept this long: the car sends one only when it changes
const int kGearKeptMs = 1500;                        // a gear through a code for none: a shift passes one

// the package file m-gauge: "<full scale> <red line>" in rpm; empty or not understood: the defaults
struct Scale { int maximum, red; };
inline Scale scaleOf(const char* text) {
    Scale s = { 6000, 5000 };
    int maximum, red; char extra;
    if (sscanf(text, "%6d %6d %c", &maximum, &red, &extra) == 2 &&
        maximum >= 3000 && maximum <= 12000 && red >= 1500 && red <= maximum) { s.maximum = maximum; s.red = red; }
    return s;
}

// the number in a CDS value '{"<key>":<number>}'; -1 for anything else ('{"error":400}' too)
inline int cdsNumber(const char* p, const char* key) {
    int n = -1, end = 0;
    char name[32];
    if (sscanf(p, " { \"%31[^\"]\" : %6d } %n", name, &n, &end) != 2 || !end || p[end] || strcmp(name, key)) return -1;
    return n < 0 ? -1 : n;
}

// driving.gear: 1 N, 2 R, 3 P, 5..12 the gears 1..8 (Sport HUD, seen on a G30: 8 in fourth); 0: not known
inline char gearOf(int code) {
    return code >= 5 && code <= 12 ? (char)('1' + code - 5) : code == 1 ? 'N' : code == 2 ? 'R' : code == 3 ? 'P' : 0;
}
// The car's values, -1: never known. Each is kept until the car says another: the files are written only at a change, so an
// old one is as good as a new one, and one read while it is written is empty (car 2026-12-25: at a steady 40 mph an engine
// speed "older than 3 s" took the gauge away and put the full size arrow there for a second).
struct Car {
    int rpm, gear, bmwGuides;                        // engine.RPMSpeed, driving.gear, navigation.guidanceStatus
    long long rpmCame, gearCame;                     // when the speed came, when a gear we know was last read (monotonic, ms)
    Car() : rpm(-1), gear(-1), bmwGuides(-1), rpmCame(0), gearCame(0) {}
    void speed(const char* line) {                   // "<when, ms> <CDS value>"
        long long when; int at = 0;
        if (sscanf(line, "%lld %n", &when, &at) != 1 || !at) return;
        const int n = cdsNumber(line + at, "RPMSpeed");
        if (n >= 0 && n <= 16000) { rpm = n; rpmCame = when; }
    }
    void gearRead(const char* line, long long now) {
        const int n = cdsNumber(line, "gear");
        if (gearOf(n)) gearCame = now;
        else if (n < 0 || (gearOf(gear) && now - gearCame < kGearKeptMs)) return;
        gear = n;
    }
    void guidance(const char* line) { const int n = cdsNumber(line, "guidanceStatus"); if (n >= 0) bmwGuides = n; }
    // no engine keeps one speed for a minute: whoever sends it is gone
    int rpmAt(long long now) const { return rpm < 0 || now - rpmCame > kRpmKeptMs ? 0 : rpm; }
    bool turning(long long now) const { return rpmAt(now) > 0; }
    // the gauge may show: an engine speed has come and BMW's navigation is known to be idle; in every gear, also on the road
    bool ready() const { return rpm >= 0 && bmwGuides == 0; }
};

struct Picture {
    std::string top, number, unit;
    std::vector<Polygon> shapes;                     // filled
};
inline Polygon box(int x, int y, int w, int h) {
    const Pt p[] = { { x, y }, { x + w, y }, { x + w, y + h }, { x, y + h } };
    return Polygon(p, p + 4);
}
inline Picture compose(int rpm, char gear, const Scale& s) {
    Picture v;
    const int width = ((rpm > s.maximum ? s.maximum : rpm) * 48 + s.maximum / 2) / s.maximum;
    if (width > 0) {
        const int x = 36 + width;
        const Pt band[] = { { 36, 59 }, { 36, 53 }, { x, 53 - width / 4 }, { x, 59 } };
        v.shapes.push_back(Polygon(band, band + 4));
    }
    v.shapes.push_back(box(36 + s.red * 48 / s.maximum, 36, 2, 26));
    v.shapes.push_back(box(36, 64, 48, 1));
    char top[40];
    snprintf(top, sizeof(top), "%d / %d%s", rpm, s.maximum, rpm >= s.red ? " SHIFT" : " RPM");
    v.top = top;
    if (gear) v.number = std::string(1, gear);
    v.unit = "GEAR";
    return v;
}

}  // namespace mgauge
#endif
