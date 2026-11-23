#pragma once
// HotbarKeyLabels: client-side hotbar key labels (display only).
//
// After the HUD renders, each hotbar slot gets a short label of the key bound
// to the game's own key.hotbar.N action. The overlay does not touch packets
// or write gameplay state.

#include <array>
#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <utility>

#include <ll/api/event/ListenerBase.h>
#include <ll/api/mod/Mod.h>
#include <ll/api/mod/NativeMod.h>

namespace ll::event::inline render {
class AfterUIRenderEvent;
}

class ClientInstance;

namespace hotbarlabels {

class HotbarMod {
public:
    static HotbarMod& getInstance();

    bool load();
    bool enable();
    bool disable();

    void setSelf(ll::mod::NativeMod* mod) { mSelf = mod; }
    void setSelfWeak(std::weak_ptr<ll::mod::Mod> mod) { mSelfWeak = std::move(mod); }

    // AfterUIRenderEvent handler (render thread, never throws).
    void onAfterUiRender(ll::event::render::AfterUIRenderEvent& ev) noexcept;

private:
    HotbarMod() = default;

    // Refresh the cached key labels from the game's keybinds (render thread).
    void refreshLabels(::ClientInstance& client);

    ll::mod::NativeMod*         mSelf     = nullptr;
    std::weak_ptr<ll::mod::Mod> mSelfWeak;
    bool                        mLoaded = false;
    // Stored so disable() can explicitly removeListener().
    ll::event::ListenerPtr mUiListener;
    // Cached short labels for slots 0..8 + last refresh time. Refreshed at
    // most once per second so rebinding keys in settings shows up promptly.
    std::array<std::string, 9>                                mLabels{};
    std::chrono::steady_clock::time_point                     mLastRefresh{};
    bool                                                      mHaveLabels = false;
    // One info line when the overlay first draws (validation aid, no spam),
    // one warning when the key source fails (logged once per session).
    std::atomic<bool> mLoggedFirstDraw{false};
    std::atomic<bool> mLoggedKeySourceFailure{false};
};

} // namespace hotbarlabels
