#pragma once
// HotbarKeyLabels core: standalone helpers for labeling key.hotbar.1 through
// key.hotbar.9. Game/API access lives in src/mod/HotbarMod.cpp.

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hotbar {

// ---- HUD geometry (GUI-scaled px) ----
constexpr double kHotbarWidth       = 182.0; // 9 slots * 20 + 2 border
constexpr double kSlotSize          = 20.0;
constexpr double kHotbarBottomInset = 22.0; // hotbarY = screenH - 22
constexpr double kLabelInsetX       = 4.0;  // clears the slot's left frame
constexpr double kLabelInsetY       = 2.0;
constexpr double kLabelScale        = 0.6;  // text scale
constexpr int    kSlotCount         = 9;

struct LabelPos {
    double x, y;
};

inline double hotbarX(double screenW) { return (screenW - kHotbarWidth) / 2.0; }
inline double hotbarY(double screenH) { return screenH - kHotbarBottomInset; }

// Label origin for slot i (0..8), just inside the slot's top-left corner.
inline LabelPos slotLabelPos(double screenW, double screenH, int slot) {
    return {hotbarX(screenW) + slot * kSlotSize + kLabelInsetX, hotbarY(screenH) + kLabelInsetY};
}

// Game action name for slot i (0..8), e.g. slot 0 -> "key.hotbar.1"
// (options.txt stores it as keyboard_type_N_<action>).
inline std::string hotbarActionName(int slot) { return "key.hotbar." + std::to_string(slot + 1); }

// ---- Key display names ----
//
// Both binding sources use this table to map raw key codes (Windows VK codes
// for keyboard keys; negative codes for mouse buttons) to English names.
// Returns "" when the code is unknown (caller shows no label).
std::string keycodeDisplayName(int key);

// ---- Shortening ----
//
// a) A left/right modifier ("Left Shift", "Right Ctrl", ...) is stripped
//    through the first space ("Left Shift" -> "Shift").
// b) If the result is 3 chars or fewer, it is used as-is ("1", "F1").
// c) Otherwise the first 3 chars are used ("Space" -> "Spa"), except when
//    another hotbar label shares the same 3-char prefix: then the first
//    character index where the two names differ is found and
//    substring(0, 2) + charAt(diffIndex) is returned
//    ("Numpad 1"/"Numpad 2" -> "Nu1"/"Nu2").

// Step (a) only: strip a leading "Left "/"Right " prefix.
std::string stripModifierPrefix(const std::string& name);

// Full shortening for one slot. `allNames` holds the (unstripped) full
// display names of all 9 hotbar slots; `slot` is the index being shortened.
// Empty full name -> "" (unbound, no label).
std::string shortenKeyName(const std::string& full, const std::vector<std::string>& allNames, int slot);

// Convenience: shorten all 9 slots at once.
std::vector<std::string> shortenAllLabels(const std::vector<std::string>& fullNames);

// ---- options.txt fallback parser ----
//
// Bedrock options.txt lines look like "keyboard_type_0_key.hotbar.1:49".
// Parses any line containing "hotbar.<N>:" with N in 1..9, returning
// {slotIndex (0..8), keyCode}. Returns nullopt for non-matching lines.
std::optional<std::pair<int, int>> parseOptionsHotbarLine(const std::string& line);

} // namespace hotbar
