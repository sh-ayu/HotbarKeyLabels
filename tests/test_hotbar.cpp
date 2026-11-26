// Standalone unit tests for HotbarKeyLabels core (no LeviLamina/game dependency).
// Build: xmake build hotbar_tests ; run: xmake run hotbar_tests (or the exe).
// Exit code: 0 = all pass, 1 = any failure.

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "core/hotbar_labels.h"
#include "mod/BplBridge.h"

namespace {

int gFail = 0;
int gPass = 0;

void check(bool cond, char const* name, char const* detail = "") {
    if (cond) {
        ++gPass;
        std::printf("PASS %s\n", name);
    } else {
        ++gFail;
        std::printf("FAIL %s %s\n", name, detail);
    }
}

bool near(double a, double b, double eps = 1e-9) { return std::fabs(a - b) <= eps; }

// Nine empty names: no slot should produce a label.
std::vector<std::string> nineEmpty() { return std::vector<std::string>(9, ""); }

void testStripModifier() {
    check(hotbar::stripModifierPrefix("Left Shift") == "Shift", "strip: Left Shift -> Shift");
    check(hotbar::stripModifierPrefix("Right Ctrl") == "Ctrl", "strip: Right Ctrl -> Ctrl");
    check(hotbar::stripModifierPrefix("Left Alt") == "Alt", "strip: Left Alt -> Alt");
    check(hotbar::stripModifierPrefix("Shift") == "Shift", "strip: bare Shift unchanged");
    check(hotbar::stripModifierPrefix("Space") == "Space", "strip: Space unchanged");
    check(hotbar::stripModifierPrefix("Left") == "Left", "strip: 'Left' without space unchanged");
    check(hotbar::stripModifierPrefix("") == "", "strip: empty unchanged");
    check(hotbar::stripModifierPrefix("Leftover") == "Leftover", "strip: 'Leftover' not a modifier");
}

void testShortBasic() {
    auto others = nineEmpty();
    check(hotbar::shortenKeyName("1", others, 0) == "1", "short: digit as-is");
    check(hotbar::shortenKeyName("F1", others, 0) == "F1", "short: F1 as-is");
    check(hotbar::shortenKeyName("F12", others, 1) == "F12", "short: F12 as-is (len 3)");
    check(hotbar::shortenKeyName("Space", others, 0) == "Spa", "short: Space -> Spa");
    check(hotbar::shortenKeyName("Escape", others, 0) == "Esc", "short: Escape -> Esc");
    check(hotbar::shortenKeyName("Tab", others, 0) == "Tab", "short: Tab as-is");
    check(hotbar::shortenKeyName("", others, 0) == "", "short: empty -> empty (unbound)");
}

void testShortModifierStrip() {
    auto others = nineEmpty();
    check(hotbar::shortenKeyName("Left Shift", others, 0) == "Shi", "short: Left Shift -> Shi");
    check(hotbar::shortenKeyName("Right Shift", others, 1) == "Shi", "short: Right Shift -> Shi");
    check(hotbar::shortenKeyName("Left Control", others, 2) == "Con", "short: Left Control -> Con");
}

void testShortNumpadConflict() {
    // The spec example: "Numpad 1"/"Numpad 2" -> "Nu1"/"Nu2".
    std::vector<std::string> names = {"Numpad 1", "Numpad 2", "", "", "", "", "", "", ""};
    check(hotbar::shortenKeyName(names[0], names, 0) == "Nu1", "short: Numpad 1 vs Numpad 2 -> Nu1");
    check(hotbar::shortenKeyName(names[1], names, 1) == "Nu2", "short: Numpad 2 vs Numpad 1 -> Nu2");
    auto all = hotbar::shortenAllLabels(names);
    check(all[0] == "Nu1" && all[1] == "Nu2", "short: shortenAllLabels keeps the pair distinct");
}

void testShortNoConflict() {
    // Same 3-char start but no actual conflict must keep the plain prefix.
    std::vector<std::string> names = {"Space", "1", "2", "3", "4", "5", "6", "7", "8"};
    check(hotbar::shortenKeyName(names[0], names, 0) == "Spa", "short: Space alone -> Spa");
}

void testShortThreeWayConflict() {
    std::vector<std::string> names = {"Numpad 1", "Numpad 2", "Numpad 10", "", "", "", "", "", ""};
    auto all = hotbar::shortenAllLabels(names);
    check(all[0] == "Nu1", "short: 3-way Numpad 1 -> Nu1");
    check(all[1] == "Nu2", "short: 3-way Numpad 2 -> Nu2");
    check(all[2] == "Nu0", "short: 3-way Numpad 10 -> Nu0");
    check(all[0] != all[1] && all[1] != all[2] && all[0] != all[2], "short: 3-way labels all distinct");

    // Reordered 3-way conflict must still produce distinct labels.
    std::vector<std::string> reordered = {"Numpad 2", "Numpad 10", "Numpad 1", "", "", "", "", "", ""};
    auto allR = hotbar::shortenAllLabels(reordered);
    check(allR[0] == "Nu2" && allR[1] == "Nu0" && allR[2] == "Nu1", "short: reordered 3-way distinct");

    // 3-way collision with Num Lock must avoid trailing space ("Nu ") and keep all 3 distinct.
    std::vector<std::string> withNumLock = {"Numpad 1", "Num Lock", "Numpad 2", "", "", "", "", "", ""};
    auto allNL = hotbar::shortenAllLabels(withNumLock);
    check(allNL[0] == "Nu1", "short: Numpad 1 with Num Lock -> Nu1");
    check(allNL[1] == "NuL", "short: Num Lock avoids trailing space -> NuL");
    check(allNL[2] == "Nu2", "short: Numpad 2 with Num Lock -> Nu2");

    // Adversarial 3-way collision where primary diff char collides (Numpad 1 vs Numpad 11).
    std::vector<std::string> sameEnd = {"Numpad 1", "Numpad 10", "Numpad 11", "", "", "", "", "", ""};
    auto allSE = hotbar::shortenAllLabels(sameEnd);
    check(allSE[0] != allSE[1] && allSE[1] != allSE[2] && allSE[0] != allSE[2],
          "short: Numpad 1/10/11 all distinct");
}

void testShortSpaceAvoidanceAndSides() {
    auto others = nineEmpty();
    check(hotbar::shortenKeyName("Up Arrow", others, 0) == "UpA", "short: Up Arrow avoids trailing space");

    std::vector<std::string> shifts = {"Left Shift", "Right Shift", "", "", "", "", "", "", ""};
    auto sh = hotbar::shortenAllLabels(shifts);
    check(sh[0] == "LSh" && sh[1] == "RSh", "short: Left/Right Shift distinguished");

    std::vector<std::string> alts = {"Left Alt", "Right Alt", "", "", "", "", "", "", ""};
    auto al = hotbar::shortenAllLabels(alts);
    check(al[0] == "LAl" && al[1] == "RAl", "short: Left/Right Alt distinguished");

    std::vector<std::string> ctrls = {"Left Control", "Right Control", "", "", "", "", "", "", ""};
    auto ct = hotbar::shortenAllLabels(ctrls);
    check(ct[0] == "LCo" && ct[1] == "RCo", "short: Left/Right Control distinguished");
}

void testShortIdenticalNames() {
    // Two slots bound to the same key: identical names cannot disambiguate,
    // both fall back to the plain 3-char prefix (no crash, no garbage).
    std::vector<std::string> names = {"Space", "Space", "", "", "", "", "", "", ""};
    check(hotbar::shortenKeyName(names[0], names, 0) == "Spa", "short: identical pair falls back to Spa");
    check(hotbar::shortenKeyName(names[1], names, 1) == "Spa", "short: identical pair (other slot) -> Spa");
}

void testShortConflictWithModifier() {
    // "Shift" (stripped from "Left Shift") conflicts with a bare "Shift"?
    // Identical after stripping -> plain prefix for both.
    std::vector<std::string> names = {"Left Shift", "Shift", "", "", "", "", "", "", ""};
    check(hotbar::shortenKeyName(names[0], names, 0) == "Shi", "short: Left Shift vs Shift -> Shi");
}

void testShortLongNames() {
    auto others = nineEmpty();
    check(hotbar::shortenKeyName("Page Down", others, 0) == "Pag", "short: Page Down -> Pag");
    check(hotbar::shortenKeyName("Caps Lock", others, 0) == "Cap", "short: Caps Lock -> Cap");
    check(hotbar::shortenKeyName("Backspace", others, 0) == "Bac", "short: Backspace -> Bac");
}

void testKeycodeDigitsLetters() {
    check(hotbar::keycodeDisplayName(49) == "1", "key: VK 49 -> 1");
    check(hotbar::keycodeDisplayName(48) == "0", "key: VK 48 -> 0");
    check(hotbar::keycodeDisplayName(65) == "A", "key: VK 65 -> A");
    check(hotbar::keycodeDisplayName(90) == "Z", "key: VK 90 -> Z");
}

void testKeycodeFunction() {
    check(hotbar::keycodeDisplayName(112) == "F1", "key: VK 112 -> F1");
    check(hotbar::keycodeDisplayName(123) == "F12", "key: VK 123 -> F12");
    check(hotbar::keycodeDisplayName(124) == "F13", "key: VK 124 -> F13");
    check(hotbar::keycodeDisplayName(135) == "F24", "key: VK 135 -> F24");
    check(hotbar::keycodeDisplayName(136) == "", "key: VK 136 -> empty");
}

void testKeycodeNumpad() {
    check(hotbar::keycodeDisplayName(96) == "Numpad 0", "key: VK 96 -> Numpad 0");
    check(hotbar::keycodeDisplayName(105) == "Numpad 9", "key: VK 105 -> Numpad 9");
}

void testKeycodeSpecial() {
    check(hotbar::keycodeDisplayName(32) == "Space", "key: VK 32 -> Space");
    check(hotbar::keycodeDisplayName(27) == "Escape", "key: VK 27 -> Escape");
    check(hotbar::keycodeDisplayName(9) == "Tab", "key: VK 9 -> Tab");
    check(hotbar::keycodeDisplayName(160) == "Left Shift", "key: VK 160 -> Left Shift");
    check(hotbar::keycodeDisplayName(161) == "Right Shift", "key: VK 161 -> Right Shift");
    check(hotbar::keycodeDisplayName(162) == "Left Control", "key: VK 162 -> Left Control");
    check(hotbar::keycodeDisplayName(164) == "Left Alt", "key: VK 164 -> Left Alt");
}

void testKeycodeMouse() {
    check(hotbar::keycodeDisplayName(-99) == "Left Click", "key: -99 -> Left Click");
    check(hotbar::keycodeDisplayName(-98) == "Right Click", "key: -98 -> Right Click");
    check(hotbar::keycodeDisplayName(-97) == "Middle Click", "key: -97 -> Middle Click");
    check(hotbar::keycodeDisplayName(-100) == "Mouse 4", "key: -100 -> Mouse 4");
    check(hotbar::keycodeDisplayName(-101) == "Mouse 5", "key: -101 -> Mouse 5");
    check(hotbar::keycodeDisplayName(-96) == "", "key: -96 guarded -> empty");
    check(hotbar::keycodeDisplayName(-1) == "", "key: -1 guarded -> empty");
    check(hotbar::keycodeDisplayName(std::numeric_limits<int>::min()) == "", "key: INT_MIN guarded -> empty");
}

void testKeycodeUnknown() {
    check(hotbar::keycodeDisplayName(9999) == "", "key: unknown -> empty (no label)");
    check(hotbar::keycodeDisplayName(0) == "", "key: 0 -> empty (unbound)");
}

void testActionNames() {
    check(hotbar::hotbarActionName(0) == "key.hotbar.1", "action: slot 0 -> key.hotbar.1");
    check(hotbar::hotbarActionName(8) == "key.hotbar.9", "action: slot 8 -> key.hotbar.9");
}

void testGeometry() {
    // Reference screen 800x600 (GUI-scaled): hotbarX=(800-182)/2=309, hotbarY=600-22=578.
    check(near(hotbar::hotbarX(800.0), 309.0), "geom: hotbarX(800) == 309");
    check(near(hotbar::hotbarY(600.0), 578.0), "geom: hotbarY(600) == 578");
    auto p0 = hotbar::slotLabelPos(800.0, 600.0, 0);
    check(near(p0.x, 313.0) && near(p0.y, 580.0), "geom: slot 0 label at (313,580)");
    auto p8 = hotbar::slotLabelPos(800.0, 600.0, 8);
    check(near(p8.x, 309.0 + 8 * 20.0 + 4.0) && near(p8.y, 580.0), "geom: slot 8 label at hotbarX+160+4");
    // Slots are 20px apart; labels stay inside the 182px hotbar.
    auto p4 = hotbar::slotLabelPos(800.0, 600.0, 4);
    check(near(p4.x - p0.x, 80.0), "geom: 20px slot stride");
    check(p8.x < 309.0 + 182.0, "geom: last label inside hotbar width");
}

void testParseOptionsLine() {
    auto a = hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.1:49");
    check(a.has_value() && a->first == 0 && a->second == 49, "opts: hotbar.1:49 -> slot 0, key 49");
    auto b = hotbar::parseOptionsHotbarLine("keyboard_type_1_key.hotbar.9:90");
    check(b.has_value() && b->first == 8 && b->second == 90, "opts: hotbar.9 -> slot 8");
    auto c = hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.3:-99");
    check(c.has_value() && c->first == 2 && c->second == -99, "opts: negative mouse code parsed");
    check(!hotbar::parseOptionsHotbarLine("keyboard_type_0_key.jump:32").has_value(), "opts: non-hotbar line rejected");
    check(!hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.0:49").has_value(), "opts: hotbar.0 rejected");
    check(!hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.10:49").has_value(), "opts: hotbar.10 rejected");
    check(!hotbar::parseOptionsHotbarLine("").has_value(), "opts: empty line rejected");
    check(!hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.2:").has_value(), "opts: missing value rejected");
    check(!hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.2:abc").has_value(), "opts: non-numeric value rejected");
    check(!hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.1:99999999999999").has_value(),
          "opts: positive overflow rejected");
    check(!hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.1:-99999999999999").has_value(),
          "opts: negative overflow rejected");
    check(!hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.1:49abc").has_value(),
          "opts: trailing garbage rejected");
    auto crlf = hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.4:52\r");
    check(crlf.has_value() && crlf->first == 3 && crlf->second == 52, "opts: CRLF line accepted");
    auto plus = hotbar::parseOptionsHotbarLine("keyboard_type_0_key.hotbar.5:+53");
    check(plus.has_value() && plus->first == 4 && plus->second == 53, "opts: leading plus accepted");
}

void testBplAbi() {
    check(sizeof(hotbarlabels::BplOverlayItemV1) == 76, "bpl: item size is 76 bytes");
    char buf[48];
    hotbarlabels::bplCopyText(buf, "Nu1");
    check(std::string(buf) == "Nu1", "bpl: ascii text copy");
    // 16 x 3-byte UTF-8 chars = 48 bytes; must truncate to 15 chars = 45 bytes on codepoint boundary.
    std::string jp;
    for (int i = 0; i < 16; ++i) jp += "\xE3\x81\x82";
    hotbarlabels::bplCopyText(buf, jp);
    check(std::string(buf).size() == 45, "bpl: utf8 boundary truncation");
}

} // namespace

int main() {
    testStripModifier();
    testShortBasic();
    testShortModifierStrip();
    testShortNumpadConflict();
    testShortNoConflict();
    testShortThreeWayConflict();
    testShortSpaceAvoidanceAndSides();
    testShortIdenticalNames();
    testShortConflictWithModifier();
    testShortLongNames();
    testKeycodeDigitsLetters();
    testKeycodeFunction();
    testKeycodeNumpad();
    testKeycodeSpecial();
    testKeycodeMouse();
    testKeycodeUnknown();
    testActionNames();
    testGeometry();
    testParseOptionsLine();
    testBplAbi();
    std::printf("%d passed, %d failed\n", gPass, gFail);
    return gFail == 0 ? 0 : 1;
}
