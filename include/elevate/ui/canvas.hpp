// Off screen character grid. Screens are drawn here (testable without a
// terminal); the curses front end only copies the cells.
#pragma once

#include <string>
#include <vector>

namespace elevate::ui {

enum class Style : unsigned char {
    Normal,
    Title,
    Header,
    Dim,
    Up,
    Down,
    Door,
    Fault,
    Warn,
    Accent,
    Selected
};
constexpr int kStyleCount = 11;

struct Cell {
    char ch = ' ';
    Style style = Style::Normal;
};

class Canvas {
public:
    Canvas(int width, int height) { resize(width, height); }

    void resize(int width, int height);
    void clear();
    int width() const { return width_; }
    int height() const { return height_; }

    // Everything outside the grid is clipped.
    void put(int x, int y, char ch, Style style = Style::Normal);
    void text(int x, int y, const std::string& s, Style style = Style::Normal,
              int maxWidth = -1);
    void fillRow(int y, char ch, Style style = Style::Normal);

    const Cell& at(int x, int y) const { return cells_[y * width_ + x]; }
    std::string row(int y) const;
    std::string toString() const;

private:
    int width_ = 0;
    int height_ = 0;
    std::vector<Cell> cells_;
};

}  // namespace elevate::ui
