// HotbarKeyLabels core implementation (LeviLamina-free).

#include "core/hotbar_labels.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace hotbar {
namespace {

bool isSpaceChar(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

// Take up to `count` non-whitespace characters from `s` in order.
std::string compactPrefix(std::string const& s, size_t count) {
    std::string out;
    out.reserve(count);
    for (char c : s) {
        if (!isSpaceChar(c)) {
            out.push_back(c);
            if (out.size() == count) break;
        }
    }
    return out;
}

std::optional<char> firstNonSpaceAtOrAfter(std::string const& s, size_t pos) {
    for (size_t i = pos; i < s.size(); ++i) {
        if (!isSpaceChar(s[i])) return s[i];
    }
    return std::nullopt;
}

std::optional<char> lastNonSpaceChar(std::string const& s) {
    for (size_t i = s.size(); i > 0; --i) {
        if (!isSpaceChar(s[i - 1])) return s[i - 1];
    }
    return std::nullopt;
}

bool startsWith(std::string const& s, char const* prefix) {
    size_t n = std::char_traits<char>::length(prefix);
    return s.size() > n && s.compare(0, n, prefix) == 0;
}

// Compute the primary shortened candidate for a single slot using:
//  - Left/Right disambiguation when both sides of the same key appear
//  - Space-free 3-char prefix
//  - Max-LCP diff char (skipping spaces) across all conflicting peers
std::string primaryShortName(std::string const& full, std::vector<std::string> const& allNames, int slot) {
    if (full.empty()) return "";

    bool const        isLeft  = startsWith(full, "Left ");
    bool const        isRight = startsWith(full, "Right ");
    std::string const s       = stripModifierPrefix(full);
    if (s.empty()) return "";

    // Distinguish Left/Right pairs (e.g., "Left Shift" vs "Right Shift" -> "LSh"/"RSh",
    // "Left Alt" vs "Right Alt" -> "LAl"/"RAl", "Left Control" vs "Right Control" -> "LCo"/"RCo").
    if (isLeft || isRight) {
        std::string const opposite = std::string(isLeft ? "Right " : "Left ") + s;
        for (int j = 0; j < static_cast<int>(allNames.size()); ++j) {
            if (j == slot) continue;
            if (allNames[j] == opposite) {
                return std::string(1, isLeft ? 'L' : 'R') + compactPrefix(s, 2);
            }
        }
    }

    if (s.size() <= 3) {
        std::string compact = compactPrefix(s, 3);
        return compact.empty() ? s : compact;
    }

    std::string const pre   = compactPrefix(s, 3);
    std::string const base2 = compactPrefix(s, 2);
    if (pre.size() < 3) return pre;

    bool                hasConflict = false;
    bool                hasBest     = false;
    size_t              bestK       = 0;
    char                bestChar    = '\0';

    for (int j = 0; j < static_cast<int>(allNames.size()); ++j) {
        if (j == slot) continue;
        if (allNames[j].empty()) continue;
        std::string const o = stripModifierPrefix(allNames[j]);
        if (o.size() < 3) continue;
        if (compactPrefix(o, 3) != pre) continue;
        if (o == s) continue; // identical stripped names: nothing to disambiguate

        hasConflict = true;
        size_t k    = 0;
        while (k < s.size() && k < o.size() && s[k] == o[k]) ++k;
        if (auto ch = firstNonSpaceAtOrAfter(s, k)) {
            if (!hasBest || k > bestK) {
                hasBest  = true;
                bestK    = k;
                bestChar = *ch;
            }
        }
    }

    if (!hasConflict) return pre;
    if (hasBest) return base2 + bestChar;
    // Strict prefix of all conflicting peers (e.g. "Numpad 1" vs "Numpad 10"):
    // fall back to last non-space char of `s` rather than returning a space or colliding prefix.
    if (auto last = lastNonSpaceChar(s)) return base2 + *last;
    return pre;
}

} // namespace

std::string keycodeDisplayName(int key) {
    // Negative codes are mouse buttons.
    if (key < 0) {
        if (key == -99) return "Left Click";
        if (key == -98) return "Right Click";
        if (key == -97) return "Middle Click";
        // Further buttons (X1, X2, ...): -100 -> "Mouse 4", -101 -> "Mouse 5", etc.
        // Guard against -96 <= key < 0 (invalid) and extreme negative values (INT_MIN overflow).
        if (key <= -100 && key >= -128) {
            return "Mouse " + std::to_string(-(key + 96));
        }
        return "";
    }
    // Digits (VK 0x30-0x39) and letters (VK 0x41-0x5A).
    if (key >= 48 && key <= 57) return std::string(1, static_cast<char>(key));
    if (key >= 65 && key <= 90) return std::string(1, static_cast<char>(key));
    // Function keys F1-F24 (VK 0x70-0x87).
    if (key >= 112 && key <= 135) return "F" + std::to_string(key - 111);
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

    std::string candidate = primaryShortName(full, allNames, slot);
    if (candidate.empty()) return "";

    // Check if an earlier slot with a DIFFERENT full name (and different stripped name,
    // unless one is Left and one is Right) produced the exact same primary candidate.
    // This handles 3+ way collisions like {"Numpad 1", "Numpad 10", "Numpad 11"}.
    std::string const s = stripModifierPrefix(full);
    int const         n = static_cast<int>(allNames.size());

    auto collidesWithEarlier = [&](std::string const& cand, std::vector<std::string> const& resolved) {
        for (int j = 0; j < static_cast<int>(resolved.size()); ++j) {
            if (j == slot || resolved[j].empty()) continue;
            if (resolved[j] != cand) continue;
            if (allNames[j] == full) continue;
            std::string const oj = stripModifierPrefix(allNames[j]);
            if (oj == s && !(startsWith(full, "Left ") && startsWith(allNames[j], "Right "))
                && !(startsWith(full, "Right ") && startsWith(allNames[j], "Left "))) {
                continue;
            }
            return true;
        }
        return false;
    };

    // Fast path: check if any earlier slot has the same primary candidate.
    bool needFallback = false;
    for (int j = 0; j < n && j < slot; ++j) {
        if (allNames[j].empty() || allNames[j] == full) continue;
        if (primaryShortName(allNames[j], allNames, j) == candidate) {
            std::string const oj = stripModifierPrefix(allNames[j]);
            if (oj != s) {
                needFallback = true;
                break;
            }
        }
    }
    if (!needFallback) return candidate;

    // Resolve all primary labels so secondary candidates avoid colliding with any slot.
    std::vector<std::string> used(static_cast<size_t>(n));
    for (int j = 0; j < n; ++j) {
        used[static_cast<size_t>(j)] = (j == slot) ? candidate : primaryShortName(allNames[j], allNames, j);
    }

    // Collect non-space characters of `s`.
    std::string compact;
    compact.reserve(s.size());
    for (char c : s) {
        if (!isSpaceChar(c)) compact.push_back(c);
    }

    auto isFree = [&](std::string const& alt) {
        for (int j = 0; j < n; ++j) {
            if (j == slot || allNames[j].empty()) continue;
            if (used[static_cast<size_t>(j)] == alt && allNames[j] != full) return false;
        }
        return true;
    };

    // Strategy 1: first non-space char + last 2 non-space chars (e.g. "Numpad 11" -> "N11").
    if (compact.size() >= 3) {
        std::string alt;
        alt.push_back(compact.front());
        alt.push_back(compact[compact.size() - 2]);
        alt.push_back(compact.back());
        if (isFree(alt)) return alt;
    }

    // Strategy 2: base2 + any non-space character from `s` (preferring later characters).
    std::string const base2 = compactPrefix(s, 2);
    if (base2.size() == 2) {
        for (size_t idx = compact.size(); idx > 2; --idx) {
            std::string alt = base2 + compact[idx - 1];
            if (isFree(alt)) return alt;
        }
    }

    (void)collidesWithEarlier;
    return candidate;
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

    // std::from_chars does not accept leading '+', so strip a single '+' only if followed by a digit.
    if (line[vpos] == '+') {
        ++vpos;
        if (vpos >= line.size() || !std::isdigit(static_cast<unsigned char>(line[vpos]))) return std::nullopt;
    }

    int         value = 0;
    char const* begin = line.data() + vpos;
    char const* end   = line.data() + line.size();
    auto [ptr, ec]    = std::from_chars(begin, end, value);
    if (ec != std::errc{} || ptr == begin) return std::nullopt;

    // Allow only trailing whitespace (including '\r' on Windows CRLF files).
    for (char const* p = ptr; p < end; ++p) {
        if (!std::isspace(static_cast<unsigned char>(*p))) return std::nullopt;
    }

    return std::make_pair(slotNum - 1, value);
}

} // namespace hotbar
