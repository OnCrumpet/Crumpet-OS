#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool holds(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

struct Picture {
    int w = 0, h = 0;
    std::vector<uint32_t> dots; // 0xRRGGBB
    Picture(int w, int h) : w(w), h(h), dots(size_t(w) * h) {}
    void fill(uint32_t colour);
    void box(Rect where, int corner, uint32_t colour, double strength = 1);
    void blend(int x, int y, uint32_t colour, int strength); // of 255
};

// Letters. Finds a font for each, puts Arabic and Hindi together the way they are written, and
// turns lines around that are read from right to left.
class Fonts {
public:
    explicit Fonts(const std::string &folder);
    ~Fonts();
    bool usable() const;
    void speak(const std::string &language); // which font is asked first

    int width(const std::string &text, int size, bool bold);
    // Broken into lines no wider than this.
    std::vector<std::string> wrap(const std::string &text, int size, bool bold, int width);
    // Cut to this width, with an ellipsis if it was longer.
    std::string cut(const std::string &text, int size, bool bold, int width);
    // y is the line the letters stand on.
    void draw(Picture &on, const std::string &text, int x, int y, int size, bool bold, uint32_t colour);

private:
    struct Face;
    struct Piece;
    std::vector<Piece> lay(const std::string &text, int size, bool bold);
    std::vector<Face *> choice(bool bold) const;
    struct Library;
    std::unique_ptr<Library> m_library;
    std::map<std::string, std::unique_ptr<Face>> m_faces; // "ja-Bold"
    std::string m_language = "en";
};
