#include "bc.hpp"

#include <algorithm>
#include <cstring>

namespace bc {
namespace {

struct Rgba {
    int r, g, b, a;
};

void expand565(uint16_t c, int& r, int& g, int& b) {
    int r5 = c >> 11 & 31, g6 = c >> 5 & 63, b5 = c & 31;
    r = r5 << 3 | r5 >> 2;
    g = g6 << 2 | g6 >> 4;
    b = b5 << 3 | b5 >> 2;
}

int div_round(int n, int d) { return n >= 0 ? (n + d / 2) / d : -((-n + d / 2) / d); }

void decode_color(const uint8_t p[8], bool four_colors, uint8_t out[16][4]) {
    uint16_t c0 = uint16_t(p[0] | p[1] << 8), c1 = uint16_t(p[2] | p[3] << 8);
    Rgba pal[4];
    expand565(c0, pal[0].r, pal[0].g, pal[0].b), pal[0].a = 255;
    expand565(c1, pal[1].r, pal[1].g, pal[1].b), pal[1].a = 255;
    bool solid = four_colors || c0 > c1;
    if (solid) {
        pal[2].r = div_round(2 * pal[0].r + pal[1].r, 3);
        pal[2].g = div_round(2 * pal[0].g + pal[1].g, 3);
        pal[2].b = div_round(2 * pal[0].b + pal[1].b, 3);
        pal[3].r = div_round(pal[0].r + 2 * pal[1].r, 3);
        pal[3].g = div_round(pal[0].g + 2 * pal[1].g, 3);
        pal[3].b = div_round(pal[0].b + 2 * pal[1].b, 3);
        pal[2].a = pal[3].a = 255;
    } else {
        pal[2].r = (pal[0].r + pal[1].r + 1) / 2;
        pal[2].g = (pal[0].g + pal[1].g + 1) / 2;
        pal[2].b = (pal[0].b + pal[1].b + 1) / 2;
        pal[2].a = 255;
        pal[3] = {0, 0, 0, 0};
    }
    uint32_t bits = uint32_t(p[4]) | uint32_t(p[5]) << 8 | uint32_t(p[6]) << 16 | uint32_t(p[7]) << 24;
    for (int t = 0; t < 16; ++t) {
        const Rgba& c = pal[bits >> (2 * t) & 3];
        out[t][0] = uint8_t(c.r), out[t][1] = uint8_t(c.g), out[t][2] = uint8_t(c.b), out[t][3] = uint8_t(c.a);
    }
}

// One channel of BC4, or one of BC5's two. Returns the raw byte (UNORM value or SNORM signed).
void decode_channel(const uint8_t p[8], bool snorm, uint8_t out[16]) {
    int e0 = snorm ? int8_t(p[0]) : p[0];
    int e1 = snorm ? int8_t(p[1]) : p[1];
    int v[8];
    v[0] = e0, v[1] = e1;
    if (e0 > e1) {
        for (int i = 1; i <= 6; ++i) v[i + 1] = div_round((7 - i) * e0 + i * e1, 7);
    } else {
        for (int i = 1; i <= 4; ++i) v[i + 1] = div_round((5 - i) * e0 + i * e1, 5);
        v[6] = snorm ? -128 : 0;
        v[7] = snorm ? 127 : 255;
    }
    if (snorm)
        for (int i = 0; i < 8; ++i) v[i] = std::clamp(v[i], -128, 127);
    else
        for (int i = 0; i < 8; ++i) v[i] = std::clamp(v[i], 0, 255);
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= uint64_t(p[2 + i]) << (8 * i);
    for (int t = 0; t < 16; ++t) out[t] = uint8_t(v[bits >> (3 * t) & 7]);
}

}  // namespace

void decode(int kind, bool snorm, const uint8_t* block, uint8_t out[16][4]) {
    switch (kind) {
    case 1:
        decode_color(block, false, out);
        break;
    case 2:
        for (int t = 0; t < 16; ++t) {
            int a = block[t >> 1] >> (t & 1 ? 4 : 0) & 15;
            out[t][3] = uint8_t(a * 17);
        }
        {
            uint8_t color[16][4];
            decode_color(block + 8, true, color);
            for (int t = 0; t < 16; ++t) out[t][0] = color[t][0], out[t][1] = color[t][1], out[t][2] = color[t][2];
        }
        break;
    case 3: {
        uint8_t alpha[16], color[16][4];
        decode_channel(block, false, alpha);
        decode_color(block + 8, true, color);
        for (int t = 0; t < 16; ++t)
            out[t][0] = color[t][0], out[t][1] = color[t][1], out[t][2] = color[t][2], out[t][3] = alpha[t];
        break;
    }
    case 4: {
        uint8_t r[16];
        decode_channel(block, snorm, r);
        int a = snorm ? 127 : 255;
        for (int t = 0; t < 16; ++t) out[t][0] = r[t], out[t][1] = 0, out[t][2] = 0, out[t][3] = uint8_t(a);
        break;
    }
    case 5: {
        uint8_t r[16], g[16];
        decode_channel(block, snorm, r);
        decode_channel(block + 8, snorm, g);
        int a = snorm ? 127 : 255;
        for (int t = 0; t < 16; ++t) out[t][0] = r[t], out[t][1] = g[t], out[t][2] = 0, out[t][3] = uint8_t(a);
        break;
    }
    default: std::memset(out, 0, 64); break;
    }
}

}  // namespace bc
