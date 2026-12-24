#include "paint.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fribidi.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb-ft.h>

void Picture::fill(uint32_t colour) { std::fill(dots.begin(), dots.end(), colour); }

void Picture::blend(int x, int y, uint32_t colour, int strength)
{
    if (x < 0 || y < 0 || x >= w || y >= h || strength <= 0)
        return;
    uint32_t &dot = dots[size_t(y) * w + x];
    if (strength >= 255) {
        dot = colour;
        return;
    }
    uint32_t mixed = 0;
    for (int shift : {0, 8, 16}) {
        const int under = dot >> shift & 255, over = colour >> shift & 255;
        mixed |= uint32_t(under + (over - under) * strength / 255) << shift;
    }
    dot = mixed;
}

void Picture::box(Rect r, int corner, uint32_t colour, double strength)
{
    corner = std::min({corner, r.w / 2, r.h / 2});
    for (int y = 0; y < r.h; ++y) {
        const int fromEdge = std::min(y, r.h - 1 - y);
        for (int x = 0; x < r.w; ++x) {
            double inside = 1;
            const int side = std::min(x, r.w - 1 - x);
            if (side < corner && fromEdge < corner)
                inside = std::clamp(corner - std::hypot(corner - side - .5, corner - fromEdge - .5) + .5, 0., 1.);
            blend(r.x + x, r.y + y, colour, int(std::lround(inside * strength * 255)));
        }
    }
}

struct Fonts::Library {
    FT_Library it = nullptr;
    ~Library() { FT_Done_FreeType(it); }
};

struct Fonts::Face {
    FT_Face face = nullptr;
    hb_font_t *font = nullptr;
    ~Face()
    {
        hb_font_destroy(font);
        FT_Done_Face(face);
    }
    void size(int dots)
    {
        FT_Set_Pixel_Sizes(face, 0, dots);
        hb_ft_font_changed(font);
    }
};

// Letters one after the other from one font and in one direction.
struct Fonts::Piece {
    Face *face;
    hb_buffer_t *letters;
    int width;
};

Fonts::Fonts(const std::string &folder)
    : m_library(std::make_unique<Library>())
{
    FT_Init_FreeType(&m_library->it);
    std::error_code none;
    for (const auto &file : std::filesystem::directory_iterator(folder, none)) {
        FT_Face face;
        if (FT_New_Face(m_library->it, file.path().c_str(), 0, &face))
            continue;
        auto one = std::make_unique<Face>();
        one->face = face;
        one->font = hb_ft_font_create_referenced(face);
        m_faces[file.path().stem()] = std::move(one);
    }
}

Fonts::~Fonts() { m_faces.clear(); }
bool Fonts::usable() const { return m_faces.contains("base-Regular") && m_faces.contains("base-Bold"); }
void Fonts::speak(const std::string &language) { m_language = language; }

std::vector<Fonts::Face *> Fonts::choice(bool bold) const
{
    const std::string weight = bold ? "-Bold" : "-Regular";
    std::vector<Face *> all;
    // Every font may be needed on the page with the names of all languages.
    for (const std::string &name : {std::string("base"), m_language, std::string("ar"), std::string("hi"), std::string("ja"), std::string("ko"), std::string("zh")})
        if (const auto it = m_faces.find(name + weight); it != m_faces.end())
            all.push_back(it->second.get());
    return all;
}

std::vector<Fonts::Piece> Fonts::lay(const std::string &text, int size, bool bold)
{
    std::vector<FriBidiChar> letters(text.size() + 1);
    const int count = fribidi_charset_to_unicode(FRIBIDI_CHAR_SET_UTF8, text.data(), int(text.size()), letters.data());
    if (!count)
        return {};
    std::vector<FriBidiCharType> types(count);
    std::vector<FriBidiLevel> levels(count);
    fribidi_get_bidi_types(letters.data(), count, types.data());
    FriBidiParType direction = m_language == "ar" ? FRIBIDI_PAR_RTL : FRIBIDI_PAR_LTR;
    if (!fribidi_get_par_embedding_levels_ex(types.data(), nullptr, count, &direction, levels.data()))
        std::fill(levels.begin(), levels.end(), 0);

    const auto fonts = choice(bold);
    struct Run { int from, to; Face *face; FriBidiLevel level; };
    std::vector<Run> runs;
    auto *functions = hb_unicode_funcs_get_default();
    for (int i = 0; i < count; ++i) {
        Face *face = fonts.front();
        // Marks and spaces stay with the letter before them, or it is not put together with them.
        const auto kind = hb_unicode_general_category(functions, letters[i]);
        const bool follows = kind == HB_UNICODE_GENERAL_CATEGORY_NON_SPACING_MARK || kind == HB_UNICODE_GENERAL_CATEGORY_SPACING_MARK
            || kind == HB_UNICODE_GENERAL_CATEGORY_FORMAT || letters[i] == ' ';
        if (follows && !runs.empty() && runs.back().level == levels[i] && FT_Get_Char_Index(runs.back().face->face, letters[i])) {
            face = runs.back().face;
        } else {
            for (Face *one : fonts)
                if (FT_Get_Char_Index(one->face, letters[i])) {
                    face = one;
                    break;
                }
        }
        if (runs.empty() || runs.back().face != face || runs.back().level != levels[i])
            runs.push_back({i, i, face, levels[i]});
        runs.back().to = i + 1;
    }
    // From the deepest level up, everything at that level or deeper is turned around.
    FriBidiLevel deepest = 0;
    for (const Run &run : runs)
        deepest = std::max(deepest, run.level);
    for (int level = deepest; level > 0; --level)
        for (auto from = runs.begin(); from != runs.end();) {
            from = std::find_if(from, runs.end(), [&](const Run &r) { return r.level >= level; });
            const auto to = std::find_if(from, runs.end(), [&](const Run &r) { return r.level < level; });
            std::reverse(from, to);
            from = to;
        }

    std::vector<Piece> pieces;
    for (const Run &run : runs) {
        run.face->size(size);
        hb_buffer_t *buffer = hb_buffer_create();
        hb_buffer_add_utf32(buffer, letters.data(), count, unsigned(run.from), run.to - run.from);
        hb_buffer_set_direction(buffer, run.level % 2 ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
        hb_buffer_set_language(buffer, hb_language_from_string(m_language.c_str(), -1));
        hb_buffer_guess_segment_properties(buffer);
        hb_shape(run.face->font, buffer, nullptr, 0);
        unsigned glyphs;
        const auto *places = hb_buffer_get_glyph_positions(buffer, &glyphs);
        int width = 0;
        for (unsigned i = 0; i < glyphs; ++i)
            width += places[i].x_advance;
        pieces.push_back({run.face, buffer, width});
    }
    return pieces;
}

int Fonts::width(const std::string &text, int size, bool bold)
{
    int width = 0;
    for (const Piece &piece : lay(text, size, bold)) {
        width += piece.width;
        hb_buffer_destroy(piece.letters);
    }
    return (width + 63) / 64;
}

void Fonts::draw(Picture &on, const std::string &text, int x, int y, int size, bool bold, uint32_t colour)
{
    int pen = x * 64;
    for (const Piece &piece : lay(text, size, bold)) {
        piece.face->size(size);
        unsigned glyphs;
        const auto *letters = hb_buffer_get_glyph_infos(piece.letters, &glyphs);
        const auto *places = hb_buffer_get_glyph_positions(piece.letters, &glyphs);
        for (unsigned i = 0; i < glyphs; ++i) {
            if (!FT_Load_Glyph(piece.face->face, letters[i].codepoint, FT_LOAD_RENDER | FT_LOAD_NO_HINTING)) {
                const FT_GlyphSlot slot = piece.face->face->glyph;
                const int left = (pen + places[i].x_offset + 32) / 64 + slot->bitmap_left;
                const int top = y - places[i].y_offset / 64 - slot->bitmap_top;
                for (unsigned row = 0; row < slot->bitmap.rows; ++row)
                    for (unsigned column = 0; column < slot->bitmap.width; ++column)
                        on.blend(left + int(column), top + int(row), colour, slot->bitmap.buffer[int(row) * slot->bitmap.pitch + int(column)]);
            }
            pen += places[i].x_advance;
        }
        hb_buffer_destroy(piece.letters);
    }
}

static size_t next(const std::string &text, size_t at)
{
    do
        ++at;
    while (at < text.size() && (text[at] & 0xc0) == 0x80);
    return at;
}

std::vector<std::string> Fonts::wrap(const std::string &text, int size, bool bold, int width)
{
    // Chinese and Japanese have no spaces: a line can end after any character, but the next must
    // not begin with a full stop or a comma.
    const bool anywhere = m_language == "zh" || m_language == "ja";
    std::vector<std::string> lines;
    size_t start = 0, good = 0;
    for (size_t at = 0; at < text.size();) {
        const size_t after = next(text, at);
        if (text[at] == ' ')
            good = at;
        else if (anywhere && at > start && uint8_t(text[at]) >= 0xe3) {
            const std::string letter = text.substr(at, after - at);
            static const std::string never = "。、，！？）」：";
            if (never.find(letter) == std::string::npos)
                good = at;
        }
        if (this->width(text.substr(start, after - start), size, bold) > width && at > start) {
            if (good <= start)
                good = at; // One word that is wider than the line.
            lines.push_back(text.substr(start, good - start));
            start = good;
            while (start < text.size() && text[start] == ' ')
                ++start;
            good = start;
            at = std::max(at, start);
            continue;
        }
        at = after;
    }
    if (start < text.size())
        lines.push_back(text.substr(start));
    return lines;
}

std::string Fonts::cut(const std::string &text, int size, bool bold, int width)
{
    if (this->width(text, size, bold) <= width)
        return text;
    std::string kept;
    for (size_t at = 0; at < text.size();) {
        const size_t after = next(text, at);
        if (this->width(text.substr(0, after) + "…", size, bold) > width)
            break;
        kept = text.substr(0, after);
        at = after;
    }
    return kept + "…";
}
