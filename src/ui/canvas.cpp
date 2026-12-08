#include "elevate/ui/canvas.hpp"

#include <algorithm>

namespace elevate::ui {

void Canvas::resize(int width, int height) {
    width_ = std::max(0, width);
    height_ = std::max(0, height);
    cells_.assign(static_cast<std::size_t>(width_) * height_, Cell{});
}

void Canvas::clear() { std::fill(cells_.begin(), cells_.end(), Cell{}); }

void Canvas::put(int x, int y, char ch, Style style) {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) return;
    cells_[y * width_ + x] = {ch, style};
}

void Canvas::text(int x, int y, const std::string& s, Style style, int maxWidth) {
    int n = static_cast<int>(s.size());
    if (maxWidth >= 0) n = std::min(n, maxWidth);
    for (int i = 0; i < n; ++i) put(x + i, y, s[i], style);
}

void Canvas::fillRow(int y, char ch, Style style) {
    for (int x = 0; x < width_; ++x) put(x, y, ch, style);
}

std::string Canvas::row(int y) const {
    std::string out;
    for (int x = 0; x < width_; ++x) out.push_back(at(x, y).ch);
    return out;
}

std::string Canvas::toString() const {
    std::string out;
    for (int y = 0; y < height_; ++y) {
        std::string line = row(y);
        line.erase(line.find_last_not_of(' ') + 1);
        out += line;
        out += '\n';
    }
    return out;
}

}  // namespace elevate::ui
