// ps5-homebrew-ui - Offline SDF font atlas baker (host tool).
// Copyright (C) 2026 BlackBearReloaded
// SPDX-License-Identifier: GPL-3.0-or-later
//
// usage: bake_font <font.ttf> <out.huifont> [pixel_size=56] [sdf_range=8] [atlas=1024]
//                  [glyphs=basic|european]
// Bakes printable ASCII plus a few UI symbols into a single-channel signed
// distance field atlas with metrics and kerning (see src/gfx/font_format.hpp).

#define STB_TRUETYPE_IMPLEMENTATION
#include "../../third_party/stb/stb_truetype.h"

#include "../../src/gfx/font_format.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

namespace
{

namespace ff = hui::gfx::font_format;

struct Baked
{
    int codepoint = 0;
    int w = 0;
    int h = 0;
    int xoff = 0;
    int yoff = 0;
    float advance = 0.0f;
    unsigned char *bitmap = nullptr;
    int x = 0;
    int y = 0;
};

// european adds the letters of western and central European languages,
// modern Greek and basic Cyrillic (Latin-1 Supplement, Latin Extended-A,
// U+0386 to U+03CE, U+0410 to U+044F, Io), curly quotation marks, the euro
// and the trade mark sign: about 450 more glyphs, which need a 2048 atlas at
// 56 pixels. A face without Greek (Montserrat) simply skips those letters.
std::vector<int> codepoints(bool european, bool cjk_zh_cn)
{
    std::vector<int> result;
    for (int c = 32; c < 127; ++c)
        result.push_back(c);
    if (european)
    {
        for (int c = 0x00A1; c <= 0x017F; ++c)
            result.push_back(c);
        // Greek with its tonos accents and dialytika; three code points in
        // the range are not assigned.
        for (int c = 0x0386; c <= 0x03CE; ++c)
        {
            if (c != 0x0387 && c != 0x038B && c != 0x038D && c != 0x03A2)
                result.push_back(c);
        }
        for (int c = 0x0410; c <= 0x044F; ++c)
            result.push_back(c);
        const int more[] = {0x0401, 0x0451, 0x2018, 0x2019, 0x201C, 0x201D, 0x201E, 0x20AC, 0x2122};
        result.insert(result.end(), std::begin(more), std::end(more));
    }
    if (cjk_zh_cn)
    {
        // Simplified Chinese UI subset for the zh-CN branch.
        const int zh_cn[] = {
        0x00B7, 0x201C, 0x201D, 0x2026, 0x3001, 0x3002, 0x4E00, 0x4E09, 0x4E0A, 0x4E0B, 0x4E0D,
        0x4E0E, 0x4E14, 0x4E2A, 0x4E2D, 0x4E3A, 0x4E3B, 0x4E49, 0x4E4B, 0x4E5F, 0x4E86, 0x4E8C,
        0x4E8E, 0x4E9B, 0x4EAB, 0x4ECD, 0x4ECE, 0x4ED6, 0x4EE4, 0x4EE5, 0x4EEC, 0x4EF6, 0x4EFB,
        0x4EFD, 0x4F18, 0x4F1A, 0x4F20, 0x4F3C, 0x4F46, 0x4F53, 0x4F55, 0x4F5C, 0x4F60, 0x4F7F,
        0x4F8B, 0x4F9B, 0x4FBF, 0x4FDD, 0x5019, 0x505C, 0x50A8, 0x5141, 0x5148, 0x5165, 0x5168,
        0x5171, 0x5173, 0x5176, 0x5185, 0x518D, 0x5199, 0x51FA, 0x5206, 0x5207, 0x5217, 0x5219,
        0x5220, 0x5230, 0x5236, 0x524D, 0x52A0, 0x52A1, 0x52A8, 0x5305, 0x533F, 0x5355, 0x5373,
        0x5386, 0x539F, 0x53C9, 0x53D1, 0x53D6, 0x53E3, 0x53EA, 0x53EF, 0x53F0, 0x53F2, 0x53F3,
        0x540C, 0x540D, 0x540E, 0x5426, 0x542B, 0x542F, 0x548C, 0x54CD, 0x5668, 0x56DE, 0x56E0,
        0x56FA, 0x56FE, 0x5706, 0x5708, 0x5728, 0x5730, 0x5740, 0x5757, 0x578B, 0x58F0, 0x5904,
        0x5907, 0x590D, 0x5916, 0x591A, 0x5927, 0x5929, 0x592A, 0x5931, 0x5939, 0x5982, 0x59CB,
        0x5A92, 0x5B57, 0x5B58, 0x5B83, 0x5B8C, 0x5B9A, 0x5BA2, 0x5BB9, 0x5BC6, 0x5BF9, 0x5C0F,
        0x5C11, 0x5C1A, 0x5C1D, 0x5C31, 0x5C4F, 0x5DE5, 0x5DE6, 0x5DF2, 0x5E38, 0x5E76, 0x5E8F,
        0x5E93, 0x5E94, 0x5EFA, 0x5F00, 0x5F0F, 0x5F20, 0x5F53, 0x5F55, 0x5F85, 0x5F97, 0x5FC5,
        0x5FD7, 0x6062, 0x606F, 0x60C5, 0x60F3, 0x610F, 0x620F, 0x6210, 0x6216, 0x622A, 0x6237,
        0x6240, 0x624B, 0x6253, 0x6258, 0x626B, 0x627E, 0x627F, 0x628A, 0x62D2, 0x62E9, 0x6301,
        0x6307, 0x6309, 0x6355, 0x6362, 0x636E, 0x6388, 0x6392, 0x63A5, 0x63A7, 0x63CF, 0x63D0,
        0x6478, 0x64AD, 0x64CD, 0x652F, 0x6536, 0x6539, 0x653E, 0x6570, 0x6587, 0x65B0, 0x65B9,
        0x65E0, 0x65E5, 0x65E7, 0x65E9, 0x65F6, 0x660E, 0x662F, 0x663E, 0x6682, 0x66F4, 0x66FF,
        0x6700, 0x6709, 0x670D, 0x672A, 0x672C, 0x673A, 0x6743, 0x6765, 0x677F, 0x6784, 0x679C,
        0x67C4, 0x67D0, 0x67E5, 0x6807, 0x680F, 0x683C, 0x68C0, 0x6B21, 0x6B62, 0x6B63, 0x6B64,
        0x6BB5, 0x6BCF, 0x6C42, 0x6CA1, 0x6CD5, 0x6CE8, 0x6D4B, 0x6D4F, 0x6D88, 0x6DFB, 0x6E38,
        0x70B9, 0x7247, 0x7248, 0x724C, 0x72EC, 0x73B0, 0x7406, 0x7528, 0x7535, 0x7559, 0x7684,
        0x76D1, 0x76D8, 0x76EE, 0x76F4, 0x76F8, 0x770B, 0x77E5, 0x7801, 0x78C1, 0x793A, 0x79D2,
        0x79F0, 0x7A0D, 0x7A7A, 0x7ACB, 0x7AEF, 0x7B49, 0x7BA1, 0x7C7B, 0x7C98, 0x7EC4, 0x7EC6,
        0x7ECF, 0x7EDC, 0x7EDD, 0x7EE7, 0x7EEA, 0x7EED, 0x7EF4, 0x7F16, 0x7F29, 0x7F3A, 0x7F51,
        0x7F6E, 0x7FA4, 0x8005, 0x804A, 0x80FD, 0x8111, 0x81EA, 0x83B7, 0x83DC, 0x884C, 0x8868,
        0x88AB, 0x8981, 0x89C2, 0x89C6, 0x89C8, 0x89D2, 0x89E6, 0x8BA4, 0x8BB0, 0x8BB8, 0x8BBE,
        0x8BBF, 0x8BD5, 0x8BE5, 0x8BE6, 0x8BEF, 0x8BF4, 0x8BF7, 0x8BFB, 0x8D25, 0x8D26, 0x8D34,
        0x8D85, 0x8F7D, 0x8F83, 0x8F91, 0x8F93, 0x8FC7, 0x8FD0, 0x8FD1, 0x8FD4, 0x8FD8, 0x8FD9,
        0x8FDB, 0x8FDE, 0x9000, 0x9001, 0x9002, 0x9009, 0x901A, 0x9053, 0x90E8, 0x90FD, 0x914D,
        0x91CC, 0x91CD, 0x91CF, 0x949F, 0x94FE, 0x9519, 0x952E, 0x957F, 0x95ED, 0x95EE, 0x95F4,
        0x9650, 0x9664, 0x9694, 0x96C6, 0x96F6, 0x975E, 0x9762, 0x97F3, 0x9875, 0x9876, 0x987B,
        0x9891, 0x9898, 0x9996, 0x9ED8, 0xFF08, 0xFF09, 0xFF0C, 0xFF1A, 0xFF1B, 0xFF1F
        };
        result.insert(result.end(), zh_cn, zh_cn + sizeof(zh_cn) / sizeof(zh_cn[0]));
    }
    // Middle dot, multiplication sign, copyright, degree, en/em dash, bullet,
    // ellipsis, arrows, check mark, and (in fonts that have them) a full
    // block, a black circle and four pointing triangles. Glyphs a font lacks
    // are skipped; test with Font::has_glyph before relying on one.
    const int extra[] = {0x00B7, 0x00D7, 0x00A9, 0x00B0, 0x2013, 0x2014, 0x2022, 0x2026,
                         0x2190, 0x2191, 0x2192, 0x2193, 0x2713, 0x2588, 0x25CF, 0x25B2,
                         0x25B6, 0x25BC, 0x25C0};
    for (const int c : extra)
    {
        // The european set already has the Latin-1 ones.
        if (std::find(result.begin(), result.end(), c) == result.end())
            result.push_back(c);
    }
    return result;
}

template <typename T> void put(std::vector<unsigned char> &out, const T &value)
{
    const auto *bytes = reinterpret_cast<const unsigned char *>(&value);
    out.insert(out.end(), bytes, bytes + sizeof(T));
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "usage: %s font.ttf out.huifont [pixel_size] [sdf_range] [atlas] [basic|european|cjk]\n", argv[0]);
        return 2;
    }
    const float pixel_size = argc > 3 ? std::strtof(argv[3], nullptr) : 56.0f;
    const int range = argc > 4 ? std::atoi(argv[4]) : 8;
    const int atlas_size = argc > 5 ? std::atoi(argv[5]) : 1024;
    const bool european = argc > 6 && std::strcmp(argv[6], "european") == 0;
    const bool cjk_zh_cn = argc > 6 && std::strcmp(argv[6], "cjk") == 0;

    std::ifstream input(argv[1], std::ios::binary);
    std::vector<unsigned char> ttf((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    stbtt_fontinfo font;
    if (ttf.empty() || !stbtt_InitFont(&font, ttf.data(), stbtt_GetFontOffsetForIndex(ttf.data(), 0)))
    {
        std::fprintf(stderr, "cannot read font %s\n", argv[1]);
        return 1;
    }
    const float scale = stbtt_ScaleForMappingEmToPixels(&font, pixel_size);

    std::vector<Baked> glyphs;
    for (int codepoint : codepoints(european, cjk_zh_cn))
    {
        if (codepoint != ' ' && stbtt_FindGlyphIndex(&font, codepoint) == 0)
        {
            std::fprintf(stderr, "skipping U+%04X (not in font)\n", codepoint);
            continue;
        }
        Baked glyph;
        glyph.codepoint = codepoint;
        int advance = 0;
        int bearing = 0;
        stbtt_GetCodepointHMetrics(&font, codepoint, &advance, &bearing);
        glyph.advance = static_cast<float>(advance) * scale;
        glyph.bitmap = stbtt_GetCodepointSDF(&font, scale, codepoint, range, 128,
                                             128.0f / static_cast<float>(range), &glyph.w, &glyph.h,
                                             &glyph.xoff, &glyph.yoff);
        glyphs.push_back(glyph);
    }

    // Shelf packing, tallest first, one pixel of spacing.
    std::vector<Baked *> order;
    for (Baked &glyph : glyphs)
        order.push_back(&glyph);
    std::sort(order.begin(), order.end(), [](const Baked *a, const Baked *b) { return a->h > b->h; });
    int pen_x = 1;
    int pen_y = 1;
    int shelf = 0;
    for (Baked *glyph : order)
    {
        if (glyph->bitmap == nullptr)
            continue;
        if (pen_x + glyph->w + 1 > atlas_size)
        {
            pen_x = 1;
            pen_y += shelf + 1;
            shelf = 0;
        }
        if (pen_y + glyph->h + 1 > atlas_size)
        {
            std::fprintf(stderr, "atlas %d is too small\n", atlas_size);
            return 1;
        }
        glyph->x = pen_x;
        glyph->y = pen_y;
        pen_x += glyph->w + 1;
        shelf = std::max(shelf, glyph->h);
    }
    const int atlas_height = std::min(atlas_size, pen_y + shelf + 1);
    std::vector<unsigned char> atlas(static_cast<std::size_t>(atlas_size * atlas_height), 0);
    for (const Baked &glyph : glyphs)
    {
        for (int row = 0; glyph.bitmap != nullptr && row < glyph.h; ++row)
            std::memcpy(&atlas[static_cast<std::size_t>((glyph.y + row) * atlas_size + glyph.x)],
                        glyph.bitmap + row * glyph.w, static_cast<std::size_t>(glyph.w));
    }

    std::vector<ff::Kern> kerns;
    for (const Baked &a : glyphs)
    {
        for (const Baked &b : glyphs)
        {
            const int kern = stbtt_GetCodepointKernAdvance(&font, a.codepoint, b.codepoint);
            if (kern != 0)
                kerns.push_back(ff::Kern{static_cast<std::uint32_t>(a.codepoint),
                                         static_cast<std::uint32_t>(b.codepoint),
                                         static_cast<float>(kern) * scale});
        }
    }

    int ascent = 0;
    int descent = 0;
    int line_gap = 0;
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &line_gap);
    ff::Header header{};
    header.magic = ff::kMagic;
    header.version = ff::kVersion;
    header.atlas_width = static_cast<std::uint16_t>(atlas_size);
    header.atlas_height = static_cast<std::uint16_t>(atlas_height);
    header.pixel_size = pixel_size;
    header.sdf_range = static_cast<float>(range);
    header.ascent = static_cast<float>(ascent) * scale;
    header.descent = static_cast<float>(descent) * scale;
    header.line_gap = static_cast<float>(line_gap) * scale;
    header.glyph_count = static_cast<std::uint32_t>(glyphs.size());
    header.kern_count = static_cast<std::uint32_t>(kerns.size());

    std::vector<unsigned char> out;
    put(out, header);
    std::sort(glyphs.begin(), glyphs.end(), [](const Baked &a, const Baked &b) { return a.codepoint < b.codepoint; });
    for (const Baked &glyph : glyphs)
    {
        ff::Glyph record{};
        record.codepoint = static_cast<std::uint32_t>(glyph.codepoint);
        record.x = static_cast<std::uint16_t>(glyph.x);
        record.y = static_cast<std::uint16_t>(glyph.y);
        record.w = static_cast<std::uint16_t>(glyph.w);
        record.h = static_cast<std::uint16_t>(glyph.h);
        record.offset_x = static_cast<float>(glyph.xoff);
        record.offset_y = static_cast<float>(glyph.yoff);
        record.advance = glyph.advance;
        put(out, record);
    }
    std::sort(kerns.begin(), kerns.end(), [](const ff::Kern &a, const ff::Kern &b) {
        return a.first != b.first ? a.first < b.first : a.second < b.second;
    });
    for (const ff::Kern &kern : kerns)
        put(out, kern);
    out.insert(out.end(), atlas.begin(), atlas.end());

    std::FILE *file = std::fopen(argv[2], "wb");
    if (file == nullptr || std::fwrite(out.data(), 1, out.size(), file) != out.size())
    {
        std::fprintf(stderr, "cannot write %s\n", argv[2]);
        return 1;
    }
    std::fclose(file);
    for (Baked &glyph : glyphs)
        stbtt_FreeSDF(glyph.bitmap, nullptr);
    std::printf("%s: %zu glyphs, %zu kerning pairs, atlas %dx%d, %zu bytes\n", argv[2], glyphs.size(),
                kerns.size(), atlas_size, atlas_height, out.size());
    return 0;
}
