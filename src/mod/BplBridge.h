#pragma once

// Opt-in BedrockPackLab / simpRec overlay handoff (BplSubmitOverlayV1), source 2 (Hotbar).
//
// Agreed C ABI (verbatim, do not widen):
//   extern "C" int __cdecl BplSubmitOverlayV1(
//       uint32_t source, float guiW, float guiH,
//       float clipX0, float clipY0, float clipX1, float clipY1,
//       const BplOverlayItemV1* items, uint32_t count) noexcept;
//
// Item field order: float x0,y0,x1,y1,size; uint32_t rgba,kind; char text[48].
// sizeof == 76. Source == 2 (Hotbar), kind == 1 (text + shadow).
// RGBA packs R in the low byte and A in the high byte.
// Coordinates are absolute GUI units; size is font height in GUI units;
// text is UTF-8 NUL-terminated (truncated on a codepoint boundary to <=47 bytes).
// At most 9 items per batch for source 2; count == 0 with null items clears
// regardless of dims.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace hotbarlabels {

struct BplOverlayItemV1 {
    float    x0;
    float    y0;
    float    x1;
    float    y1;
    float    size;
    uint32_t rgba;
    uint32_t kind;
    char     text[48];
};
static_assert(sizeof(BplOverlayItemV1) == 76, "BplOverlayItemV1 ABI size must be 76");
static_assert(offsetof(BplOverlayItemV1, x0) == 0, "BPL field order x0");
static_assert(offsetof(BplOverlayItemV1, y0) == 4, "BPL field order y0");
static_assert(offsetof(BplOverlayItemV1, x1) == 8, "BPL field order x1");
static_assert(offsetof(BplOverlayItemV1, y1) == 12, "BPL field order y1");
static_assert(offsetof(BplOverlayItemV1, size) == 16, "BPL field order size");
static_assert(offsetof(BplOverlayItemV1, rgba) == 20, "BPL field order rgba");
static_assert(offsetof(BplOverlayItemV1, kind) == 24, "BPL field order kind");
static_assert(offsetof(BplOverlayItemV1, text) == 28, "BPL field order text");

using BplSubmitFn = int(__cdecl*)(
    uint32_t,
    float,
    float,
    float,
    float,
    float,
    float,
    BplOverlayItemV1 const*,
    uint32_t
) noexcept;

inline constexpr uint32_t kBplSourceHotbar   = 2;
inline constexpr uint32_t kBplKindText       = 1;
inline constexpr uint32_t kBplMaxItems       = 9;
// White at alpha 0xCC (R in low byte, A in high byte).
inline constexpr uint32_t kBplLabelRgba      = 0xCCFFFFFFu;

// Copy UTF-8 text, truncating on a codepoint boundary to <=47 bytes + NUL.
// Never throws.
inline void bplCopyText(char (&dst)[48], std::string const& src) noexcept {
    std::size_t len = src.size();
    if (len > 47) {
        len = 47;
        while (len > 0 && (static_cast<unsigned char>(src[len]) & 0xC0) == 0x80) --len;
    }
    std::memset(dst, 0, sizeof(dst));
    if (len > 0) std::memcpy(dst, src.data(), len);
}

// Offer a hotbar overlay batch (source 2) to simpRec / BedrockPackLab.
// Returns true ONLY when the call returns 1 (accepted, Clean recording active).
// Lazy GetModuleHandleW + GetProcAddress per call (never LoadLibrary), pinned
// via GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS). Never throws.
bool bplSubmit(
    float                   guiW,
    float                   guiH,
    float                   clipX0,
    float                   clipY0,
    float                   clipX1,
    float                   clipY1,
    BplOverlayItemV1 const* items,
    uint32_t                count
) noexcept;

// Explicitly clear source 2 (count == 0, items == nullptr) if a batch was
// previously accepted and not yet cleared. Never throws.
void bplClearIfActive() noexcept;

// Unconditionally clear source 2 if the recorder module is loaded (used on disable).
// Never throws.
void bplClearNow() noexcept;

} // namespace hotbarlabels
