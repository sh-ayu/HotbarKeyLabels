// HotbarKeyLabels core implementation (LeviLamina-free).

#include "core/hotbar_labels.h"

#include <cctype>

namespace hotbar {

std::string keycodeDisplayName(int key) {
    // Negative codes are mouse buttons.
    if (key < 0) {
        if (key == -99) return "Left Click";
        if (key == -98) return "Right Click";
        if (key == -97) return "Middle Click";
        // Further buttons (X1, X2, ...): -100 -> "Mouse 4", -101 -> "Mouse 5".
        return "Mouse " + std::to_string(-key - 96);
    }
    // Digits (VK 0x30-0x39) and letters (VK 0x41-0x5A).
    if (key >= 48 && key <= 57) return std::string(1, static_cast<char>(key));
    if (key >= 65 && key <= 90) return std::string(1, static_cast<char>(key));
    // Function keys F1-F12 (VK 0x70-0x7B).
    if (key >= 112 && key <= 123) return "F" + std::to_string(key - 111);
    // Numpad digits (VK 0x60-0x69).
    if (key >= 96 && key <= 105) return "Numpad " + std::to_string(key - 96);
    switch (key) {
    case 8: return "Backspace";
    case 9: return "Tab";
    case 13: return "Enter";
    case 16: return "Shift";
    case 17: return "Control";
    case 18: return "Alt";
    case 19: return "Pause";
    case 20: return "Caps Lock";
    case 27: return "Escape";
    case 32: return "Space";
    case 33: return "Page Up";
    case 34: return "Page Down";
    case 35: return "End";
    case 36: return "Home";
    case 37: return "Left Arrow";
    case 38: return "Up Arrow";
    case 39: return "Right Arrow";
    case 40: return "Down Arrow";
    case 45: return "Insert";
    case 46: return "Delete";
    case 106: return "Numpad *";
    case 107: return "Numpad +";
    case 109: return "Numpad -";
    case 110: return "Numpad .";
    case 111: return "Numpad /";
    case 144: return "Num Lock";
    case 145: return "Scroll Lock";
    case 160: return "Left Shift";
    case 161: return "Right Shift";
    case 162: return "Left Control";
    case 163: return "Right Control";
    case 164: return "Left Alt";
    case 165: return "Right Alt";
    case 186: return ";";
    case 187: return "=";
    case 188: return "Comma";
    case 189: return "-";
    case 190: return ".";
    case 191: return "/";
    case 192: return "`";
    case 219: return "[";
    case 220: return "\\";
    case 221: return "]";
    case 222: return "'";
    default: return "";
    }
}

std::string stripModifierPrefix(const std::string& name) {
    auto strip = [&](const std::string& prefix) -> std::optional<std::string> {
        if (name.size() > prefix.size() && name.compare(0, prefix.size(), prefix) == 0) {
            return name.substr(prefix.size());
        }
        return std::nullopt;
    };
    if (auto s = strip("Left ")) return *s;
    if (auto s = strip("Right ")) return *s;
    return name;
}

std::string shortenKeyName(const std::string& full, const std::vector<std::string>& allNames, int slot) {
    if (full.empty()) return "";
    std::string s = stripModifierPrefix(full);
    if (s.size() <= 3) return s;
    std::string pre = s.substr(0, 3);
    for (int j = 0; j < static_cast<int>(allNames.size()); ++j) {
        if (j == slot) continue;
        std::string o = stripModifierPrefix(allNames[j]);
        if (o.size() < 3) continue;
        if (o.compare(0, 3, pre) != 0) continue;
        if (o == s) continue; // identical names: nothing to disambiguate
        // First character index where the two names differ. Since the
        // 3-char prefixes match, the index is always >= 3 here (and < s.size()
        // unless s is a strict prefix of o, handled below).
        size_t k = 0;
        while (k < s.size() && k < o.size() && s[k] == o[k]) ++k;
        if (k < s.size()) return s.substr(0, 2) + s[k];
        // s is a strict prefix of o (e.g. s="Spa", cannot happen here since
        // s.size() > 3... kept for safety): fall through to the plain prefix.
    }
    return pre;
}

std::vector<std::string> shortenAllLabels(const std::vector<std::string>& fullNames) {
    std::vector<std::string> out;
    out.reserve(fullNames.size());
    for (int i = 0; i < static_cast<int>(fullNames.size()); ++i) {
        out.push_back(shortenKeyName(fullNames[i], fullNames, i));
    }
    return out;
}

std::optional<std::pair<int, int>> parseOptionsHotbarLine(const std::string& line) {
    // Find "hotbar." then a slot number 1..9 then ':' then an integer value.
    size_t h = line.find("hotbar.");
    if (h == std::string::npos) return std::nullopt;
    size_t npos = h + 7;
    if (npos >= line.size() || !std::isdigit(static_cast<unsigned char>(line[npos]))) return std::nullopt;
    int slotNum = line[npos] - '0';
    if (slotNum < 1 || slotNum > 9) return std::nullopt;
    // Only a single digit may follow (slot 10+ does not exist); a second
    // digit means this is not a hotbar.N entry.
    if (npos + 1 < line.size() && std::isdigit(static_cast<unsigned char>(line[npos + 1]))) return std::nullopt;
    size_t colon = line.find(':', npos);
    if (colon == std::string::npos) return std::nullopt;
    size_t vpos = colon + 1;
    while (vpos < line.size() && std::isspace(static_cast<unsigned char>(line[vpos]))) ++vpos;
    if (vpos >= line.size()) return std::nullopt;
    bool neg = false;
    if (line[vpos] == '-' || line[vpos] == '+') {
        neg = (line[vpos] == '-');
        ++vpos;
    }
    if (vpos >= line.size() || !std::isdigit(static_cast<unsigned char>(line[vpos]))) return std::nullopt;
    int value = 0;
    while (vpos < line.size() && std::isdigit(static_cast<unsigned char>(line[vpos]))) {
        value = value * 10 + (line[vpos] - '0');
        ++vpos;
    }
    if (neg) value = -value;
    return std::make_pair(slotNum - 1, value);
}

} // namespace hotbar
