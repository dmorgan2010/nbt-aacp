// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// Host test of m_gauge.hpp and m_dial.hpp: the car's values, when the gauge may show, that both pictures stay in the HUD's
// window, and that a change drawn over the colour HUD's picture leaves what the whole picture anew would.
//   g++ -std=gnu++0x -Wall -Wextra -Isrc/android_auto/knob src/android_auto/knob/test_m_gauge_host.cpp -o /tmp/tmg && /tmp/tmg
#include "m_dial.hpp"
#include "m_gauge.hpp"
#include "test_raster.hpp"
using namespace mgauge;

static int g_n, g_bad;
static void check(const char* what, bool ok) { ++g_n; if (!ok) { ++g_bad; printf("FAIL %s\n", what); } }
static bool scale(const char* text, int maximum, int red) { const Scale s = scaleOf(text); return s.maximum == maximum && s.red == red; }
static bool inside(const Picture& p) {
    for (size_t i = 0; i < p.shapes.size(); ++i)
        for (size_t k = 0; k < p.shapes[i].size(); ++k) {
            const Pt& q = p.shapes[i][k];
            if (q.x < kMinX || q.x > kMaxX || q.y < kMinY || q.y > kMaxY) return false;
        }
    return true;
}

// ---- the colour HUD's picture ----
static bool within(const mdial::Shapes& v, int x0, int y0, int x1, int y1) {
    for (size_t i = 0; i < v.size(); ++i) {
        if (v[i].p.size() < 3 || v[i].p.size() > 100) return false;
        for (size_t k = 0; k < v[i].p.size(); ++k)
            if (v[i].p[k].x < x0 || v[i].p[k].x > x1 || v[i].p[k].y < y0 || v[i].p[k].y > y1) return false;
    }
    return true;
}
static void paint(Raster& r, const mdial::Shapes& v) { for (size_t i = 0; i < v.size(); ++i) r.fill(v[i].p, v[i].colour); }
static gv::Item item(int kind, uint32_t rgba, int size, const Pt* a, size_t n) {
    gv::Item it; it.kind = kind; it.rgba = rgba; it.colour = it.line = 4; it.size = size; it.p.assign(a, a + n);
    return it;
}
static void dial() {
    bool in = true, same = true;
    const Scale scales[] = { { 7000, 6500 }, { 6000, 5000 }, { 3000, 1500 }, { 12000, 12000 }, { 8000, 7200 } };
    for (size_t s = 0; s < sizeof(scales) / sizeof(scales[0]); ++s) {
        for (int rpm = 0; rpm <= 13000; rpm += 50) in = in && within(mdial::whole(mdial::viewOf(rpm, rpm / 50 % 14, scales[s]), scales[s]), 24, mdial::kLightTop, 144, 112);
        // a drive: every change over the picture before
        mdial::View was = mdial::viewOf(800, 3, scales[s]);
        Raster r; paint(r, mdial::whole(was, scales[s]));
        for (int k = 0; k < 60; ++k) {
            const mdial::View now = mdial::viewOf((k * 2371) % 7600, 1 + (k / 4) % 13, scales[s]);
            const mdial::Shapes c = mdial::change(was, now, scales[s]);
            in = in && within(c, 24, mdial::kLightTop, 144, 112);
            paint(r, c); was = now;
            Raster w; paint(w, mdial::whole(now, scales[s]));
            same = same && r.same(w);
        }
    }
    check("the colour picture inside what the HUD shows, 100 points a shape at most", in);
    check("a change drawn over the picture is the whole picture anew", same);
    const Scale s = scales[0];
    check("nothing changed: nothing drawn", mdial::change(mdial::viewOf(3000, 7, s), mdial::viewOf(3000, 7, s), s).empty());
    check("the shift lights", mdial::lights(5999, s) == 0 && mdial::lights(6000, s) == 1 && mdial::lights(6499, s) == 6 && mdial::lights(6500, s) == 9);
    check("the scale's ends", mdial::step(0, s) == 0 && mdial::step(7000, s) == mdial::kSteps && mdial::step(9000, s) == mdial::kSteps);
    Raster a, b; paint(a, mdial::whole(mdial::viewOf(3000, 5, s), s)); paint(b, mdial::whole(mdial::viewOf(3000, 15, s), s));
    check("an unknown gear: none drawn", !a.same(b) && !b.pixel(60, mdial::kGearTop + 9));
    // an arrow like BMW's: a black disc, a red border, a line, a circle
    const Pt body[] = { { 60, 20 }, { 200, 20 }, { 200, 160 }, { 60, 160 } }, line[] = { { 60, 20 }, { 200, 160 } }, mid[] = { { 130, 90 } };
    gv::Items v;
    v.push_back(item(gv::kFill, 0xE12237FFu, 0, body, 4)); v.push_back(item(gv::kStroke, 0xC0C0C0FFu, 9, line, 2));
    v.push_back(item(gv::kCircle, 0x5C1417FFu, 60, mid, 1));
    const mdial::Shapes small = mdial::smallArrow(v, 3);
    check("a small arrow in its place above the gauge", !small.empty() && within(small, 33, 2, 135, 58));
    bool red = false; for (size_t i = 0; i < small.size(); ++i) red = red || small[i].colour == 0x02;
    check("without BMW's red border; no items, no arrow", !red && mdial::smallArrow(gv::Items(), 0).empty());
}

int main() {
    check("a value", cdsNumber("{\"RPMSpeed\":812}", "RPMSpeed") == 812);
    check("a value with spaces and a line end", cdsNumber(" { \"gear\" : 3 } \n", "gear") == 3);
    check("zero", cdsNumber("{\"guidanceStatus\":0}", "guidanceStatus") == 0);
    check("an error is no value", cdsNumber("{\"error\":400}", "RPMSpeed") == -1);
    check("nothing, half a value, more after it, too long, negative",
          cdsNumber("", "gear") == -1 && cdsNumber("{\"gear\":", "gear") == -1 && cdsNumber("{\"gear\":3", "gear") == -1 &&
          cdsNumber("{\"gear\":3}x", "gear") == -1 && cdsNumber("{\"gear\":12345678}", "gear") == -1 &&
          cdsNumber("{\"gear\":-3}", "gear") == -1);

    check("the scale's defaults", scale("", 6000, 5000) && scale("\n", 6000, 5000));
    check("a scale", scale("7000 6500\n", 7000, 6500));
    check("a scale not taken", scale("7000", 6000, 5000) && scale("5000 6000", 6000, 5000) && scale("7000 6500 1", 6000, 5000) &&
                               scale("99999 5000", 6000, 5000) && scale("fast", 6000, 5000));

    Car c;
    check("before the car said anything: no gauge", !c.ready() && c.rpmAt(5) == 0);
    c.speed("100000 {\"RPMSpeed\":800}\n");
    check("BMW's navigation not known: no gauge", !c.ready());
    c.guidance("{\"guidanceStatus\":0}\n"); c.gearRead("{\"gear\":8}\n", 100000);
    check("both known: the gauge", c.ready() && c.rpmAt(100100) == 800 && gearOf(c.gear) == '4');
    c.speed(""); c.speed("100200 "); c.speed("100200 {\"RPM"); c.speed("100200 {\"error\":400}"); c.speed("100200 {\"RPMSpeed\":65535}");
    c.guidance(""); c.guidance("{\"guid"); c.guidance("{\"error\":400}"); c.gearRead("", 100200); c.gearRead("{\"gear\":", 109000);
    check("an empty, half written or senseless file changes nothing", c.ready() && c.rpmAt(100300) == 800 && gearOf(c.gear) == '4');
    check("a steady engine speed is kept", c.rpmAt(100000 + kRpmKeptMs) == 800 && c.turning(100000 + kRpmKeptMs));
    check("not for ever, and the gauge stays", c.rpmAt(100001 + kRpmKeptMs) == 0 && !c.turning(100001 + kRpmKeptMs) && c.ready());
    c.gearRead("{\"gear\":8}", 200000); c.gearRead("{\"gear\":15}", 201000);
    check("a shift passes a code for none", gearOf(c.gear) == '4');
    c.gearRead("{\"gear\":15}", 201500);
    check("longer than that it is none", !gearOf(c.gear));
    c.gearRead("{\"gear\":9}", 201600);
    check("the next gear at once", gearOf(c.gear) == '5');
    c.speed("300000 {\"RPMSpeed\":0}");
    check("the engine off: ready, not turning", c.ready() && !c.turning(300000));
    c.guidance("{\"guidanceStatus\":1}");
    check("BMW's navigation guides: no gauge", !c.ready());
    check("the gears", gearOf(1) == 'N' && gearOf(2) == 'R' && gearOf(3) == 'P' && gearOf(5) == '1' && gearOf(12) == '8' &&
                       !gearOf(-1) && !gearOf(0) && !gearOf(4) && !gearOf(13) && !gearOf(15));

    bool in = true, text = true;
    const Scale scales[] = { { 6000, 5000 }, { 3000, 1500 }, { 12000, 12000 }, { 7000, 7000 }, { 8000, 1500 } };
    for (size_t s = 0; s < sizeof(scales) / sizeof(scales[0]); ++s)
        for (int rpm = 1; rpm <= 16000; ++rpm) {
            const Picture p = compose(rpm, 'P', scales[s]);
            in = in && inside(p);
            text = text && p.top.size() < 22 && p.number.size() < 5 && p.unit.size() < 5;
        }
    check("every speed and scale inside the HUD's window", in);
    check("the texts fit their areas", text);

    Picture p = compose(3000, '4', scaleOf(""));
    const Pt band[] = { { 36, 59 }, { 36, 53 }, { 60, 47 }, { 60, 59 } };
    check("half way: Sport HUD's band", p.shapes.size() == 3 && p.shapes[0] == Polygon(band, band + 4));
    check("the red line's mark", p.shapes[1][0].x == 76 && p.shapes[1][2].y == 62);
    check("the texts", p.top == "3000 / 6000 RPM" && p.number == "4" && compose(3000, 0, scaleOf("")).number.empty() && p.unit == "GEAR");
    check("below the red line, at it", compose(4999, 'P', scaleOf("")).top == "4999 / 6000 RPM" && compose(5000, 'P', scaleOf("")).top == "5000 / 6000 SHIFT");
    check("past the full scale: the band full, the digits true", compose(9000, 'P', scaleOf("")).shapes == compose(6000, 'P', scaleOf("")).shapes &&
                                                                compose(9000, 'P', scaleOf("")).top == "9000 / 6000 SHIFT");
    check("hardly turning: no band", compose(50, 'P', scaleOf("")).shapes.size() == 2);

    dial();
    printf("%d checks, %d failed\n", g_n, g_bad);
    return g_bad ? 1 : 0;
}
