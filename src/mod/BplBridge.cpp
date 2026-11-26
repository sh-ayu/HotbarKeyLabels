#include "mod/BplBridge.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>

namespace hotbarlabels {
namespace {

std::atomic<bool> gBplActive{false};

// Lazy, no-LoadLibrary resolution. Returns null when the recorder is absent.
BplSubmitFn bplResolve() noexcept {
    try {
        HMODULE mod = ::GetModuleHandleW(L"simpRec.dll");
        if (!mod) mod = ::GetModuleHandleW(L"BedrockPackLab.dll");
        if (!mod) return nullptr;
        return reinterpret_cast<BplSubmitFn>(::GetProcAddress(mod, "BplSubmitOverlayV1"));
    } catch (...) {
        return nullptr;
    }
}

// Call the recorder ONLY while holding a pinned module reference obtained via
// GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS). If pinning fails
// (!pinned || !held), NEVER invoke fn.
int bplCallPinned(
    BplSubmitFn             fn,
    uint32_t                source,
    float                   guiW,
    float                   guiH,
    float                   clipX0,
    float                   clipY0,
    float                   clipX1,
    float                   clipY1,
    BplOverlayItemV1 const* items,
    uint32_t                count
) noexcept {
    if (!fn) return -1;
    HMODULE held   = nullptr;
    BOOL    pinned = FALSE;
    try {
        pinned = ::GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
            reinterpret_cast<LPCWSTR>(reinterpret_cast<void const*>(fn)),
            &held
        );
    } catch (...) {
        pinned = FALSE;
        held   = nullptr;
    }
    if (!pinned || !held) {
        return -1;
    }
    int rc = -1;
    try {
        rc = fn(source, guiW, guiH, clipX0, clipY0, clipX1, clipY1, items, count);
    } catch (...) {
        rc = -1;
    }
    try {
        ::FreeLibrary(held);
    } catch (...) {
    }
    return rc;
}

} // namespace

bool bplSubmit(
    float                   guiW,
    float                   guiH,
    float                   clipX0,
    float                   clipY0,
    float                   clipX1,
    float                   clipY1,
    BplOverlayItemV1 const* items,
    uint32_t                count
) noexcept {
    try {
        if (count > kBplMaxItems) return false;
        BplSubmitFn fn = bplResolve();
        if (!fn) {
            gBplActive.store(false, std::memory_order_release);
            return false;
        }
        int rc = bplCallPinned(fn, kBplSourceHotbar, guiW, guiH, clipX0, clipY0, clipX1, clipY1, items, count);
        if (rc == 1) {
            gBplActive.store(true, std::memory_order_release);
            return true;
        }
        gBplActive.store(false, std::memory_order_release);
        return false;
    } catch (...) {
        return false;
    }
}

void bplClearIfActive() noexcept {
    try {
        if (!gBplActive.exchange(false, std::memory_order_acq_rel)) return;
        BplSubmitFn fn = bplResolve();
        if (!fn) return;
        bplCallPinned(fn, kBplSourceHotbar, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, nullptr, 0);
    } catch (...) {
        gBplActive.store(false, std::memory_order_release);
    }
}

void bplClearNow() noexcept {
    try {
        gBplActive.store(false, std::memory_order_release);
        BplSubmitFn fn = bplResolve();
        if (!fn) return;
        bplCallPinned(fn, kBplSourceHotbar, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, nullptr, 0);
    } catch (...) {
        gBplActive.store(false, std::memory_order_release);
    }
}

} // namespace hotbarlabels
