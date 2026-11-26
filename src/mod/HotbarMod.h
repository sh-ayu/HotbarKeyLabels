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
#include <mutex>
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

    void setSelfWeak(std::weak_ptr<ll::mod::Mod> mod) { mSelfWeak = std::move(mod); }

    // AfterUIRenderEvent handler (render thread, never throws).
    void onAfterUiRender(ll::event::render::AfterUIRenderEvent& ev) noexcept;

private:
    HotbarMod() = default;

    // Refresh the cached key labels from the game's keybinds (render thread).
    void refreshLabels(::ClientInstance& client, std::chrono::steady_clock::time_point now);

    std::weak_ptr<ll::mod::Mod> mSelfWeak;
    std::atomic<bool>           mLoaded{false};
    std::atomic<bool>           mShutdown{false};
    // Stored so disable() can explicitly removeListener().
    ll::event::ListenerPtr mUiListener;

    // Protects mLabels, mLastRefresh, mHaveLabels, mTriedRefresh.
    std::mutex                            mMutex;
    std::array<std::string, 9>            mLabels{};
    std::chrono::steady_clock::time_point mLastRefresh{};
    bool                                  mHaveLabels   = false;
    bool                                  mTriedRefresh = false;

    // One-shot diagnostic log flags (no per-frame spam).
    std::atomic<bool> mLoggedFirstDraw{false};
    std::atomic<bool> mLoggedBpl{false};
    std::atomic<bool> mLoggedKeySourceFailure{false};
};

} // namespace hotbarlabels
