// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
// For host tests: polygons filled into a small picture (even-odd, a pixel by its middle), to compare what is seen.
#ifndef TEST_RASTER_HPP
#define TEST_RASTER_HPP
#include <string.h>
#include <vector>
struct Raster {
    enum { kW = 320, kH = 200 };
    unsigned char at[kH][kW];
    Raster() { clear(); }
    void clear() { memset(at, 0, sizeof(at)); }
    template <class Points> void fill(const Points& p, unsigned char colour) {
        int x0 = kW, y0 = kH, x1 = 0, y1 = 0;
        for (size_t i = 0; i < p.size(); ++i) {
            if (p[i].x < x0) x0 = p[i].x;
            if (p[i].x > x1) x1 = p[i].x;
            if (p[i].y < y0) y0 = p[i].y;
            if (p[i].y > y1) y1 = p[i].y;
        }
        for (int y = y0 < 0 ? 0 : y0; y < kH && y < y1; ++y) for (int x = x0 < 0 ? 0 : x0; x < kW && x < x1; ++x) {
            bool in = false;
            for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
                const double yi = p[i].y - y - 0.5, yj = p[j].y - y - 0.5;
                if ((yi > 0) != (yj > 0) && x + 0.5 < (p[j].x - p[i].x) * -yi / (yj - yi) + p[i].x) in = !in;
            }
            if (in) at[y][x] = colour;
        }
    }
    // as seen on a windscreen: black (09) is nothing
    int pixel(int x, int y) const { return at[y][x] == 0x09 ? 0 : at[y][x]; }
    bool same(const Raster& o) const {
        for (int y = 0; y < kH; ++y) for (int x = 0; x < kW; ++x) if (pixel(x, y) != o.pixel(x, y)) return false;
        return true;
    }
};
#endif
