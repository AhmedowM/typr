#include "BigText.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <unordered_map>

namespace typr::ui {

namespace {
const std::unordered_map<char, std::array<std::string, 4>>& glyphMapImpl() {
    static const std::unordered_map<char, std::array<std::string, 4>> map = {
        { 'a', { "    ", "█▀▀█", "█▄ █", "    " }},
        { 'b', { "█   ", "█▀▀█", "█▄▄█", "    " }},
        { 'c', { "   ",  "█▀▀",  "█▄▄",  "   "  }},
        { 'd', { "   █", "█▀▀█", "█▄▄█", "    " }},
        { 'e', { "    ", "█▀▀█", "█▄▄ ", "    " }},
        { 'f', { "   ",  "█▀▀",  "█▀ ",  "   "  }},
        { 'g', { "    ", "█▀▀█", "█▄▄█", " ▄▄█" }},
        { 'h', { "█   ", "█▀▀█", "█  █", "    " }},
        { 'i', { "▀",    "▄",    "█",    " "    }},
        { 'j', { " ▀",   " ▄",   " █",   "▄█"   }},
        { 'k', { "█   ", "█▄█▀", "█  █", "    " }},
        { 'l', { "█",    "█",    "█",    " "    }},
        { 'm', { "     ", "█▀█▀█", "█ █ █", "     " }},
        { 'n', { "    ", "█▀▀█", "█  █", "    " }},
        { 'o', { "    ", "█▀▀█", "█▄▄█", "    " }},
        { 'p', { "    ", "█▀▀█", "█▄▄█", "█   " }},
        { 'q', { "    ", "█▀▀█", "█▄▄█", "   █" }},
        { 'r', { "   ",  "█▀▀",  "█  ",  "   "  }},
        { 's', { "   ",  "█▀▀",  "▄▄█",  "   "  }},
        { 't', { "█  ",  "█▀ ",  "█▄▄",  "   "  }},
        { 'u', { "    ", "█  █", "█▄▄█", "    " }},
        { 'v', { "    ", "█  █", "▀▄▄▀", "    " }},
        { 'w', { "     ", "█ █ █", "█▄█▄█", "     " }},
        { 'x', { "    ", "▀ ▄▀", "▄▀ ▄", "    " }},
        { 'y', { "    ", "█  █", "█▄▄█", " ▄▄█" }},
        { 'z', { "   ",  "▀▀█",  "█▄▄",  "   "  }},
        { '0', { "█▀▀█", "█  █", "█▄▄█", "    " }},
        { '1', { "▄█ ",  " █ ",  "▄█▄",  "   "  }},
        { '2', { "▀▀█",  "▄▀▀",  "█▄▄",  "   "  }},
        { '3', { "▀▀█",  " ▀█",  "▄▄█",  "   "  }},
        { '4', { "█ █",  "▀▀█",  "  █",  "   "  }},
        { '5', { "█▀▀",  "▀▀█",  "▄▄█",  "   "  }},
        { '6', { "█▀▀",  "█▀█",  "█▄█",  "   "  }},
        { '7', { "▀▀█",  "  █",  "  █",  "   "  }},
        { '8', { "█▀█",  "█▀█",  "█▄█",  "   "  }},
        { '9', { "█▀█",  "▀▀█",  "▄▄█",  "   "  }},
        { '%', { "▀ ▄▀", " ▄▀ ", "▀  ▄", "    " }},
        { '.', { " ",    " ",    "▄",    " "    }},
        { '!', { "█",    "█",    " ",    "▀"    }},
        { ' ', { "  ",   "  ",   "  ",   "  "   }},
    };
    return map;
}
} // namespace

const std::unordered_map<char, std::array<std::string, 4>>& BigText::glyphMap() {
    return glyphMapImpl();
}

ftxui::Element BigText::render(
    const std::string& text,
    ftxui::Color color,
    bool bold,
    bool centered) {

    std::array<std::string, 4> rows = {"", "", "", ""};

    for (size_t i = 0; i < text.size(); ++i) {
        const char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
        auto it = glyphMap().find(lower);
        if (it == glyphMap().end()) {
            it = glyphMap().find(' ');
        }
        const auto& glyph = it->second;
        for (int r = 0; r < 4; ++r) {
            rows[r] += glyph[r];
            if (i + 1 < text.size()) {
                rows[r] += " ";
            }
        }
    }

    ftxui::Elements lines;
    lines.reserve(4);
    for (int r = 0; r < 4; ++r) {
        ftxui::Element line = ftxui::text(rows[r]);
        if (color != ftxui::Color::Default) line |= ftxui::color(color);
        if (bold) line |= ftxui::bold;
        lines.push_back(std::move(line));
    }

    ftxui::Element box = ftxui::vbox(std::move(lines));
    return centered ? (box | ftxui::center) : box;
}

} // namespace typr::ui
