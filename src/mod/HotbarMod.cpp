// HotbarKeyLabels: read the game's key bindings and draw text on the HUD.

#include "HotbarMod.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <ll/api/event/EventBus.h>
#include <ll/api/event/render/UIRenderEvent.h>
#include <ll/api/service/TargetedBedrock.h>

#include <mc/client/game/ClientInstance.h>
#include <mc/client/game/IMinecraftGame.h>
#include <mc/client/gui/CaretMeasureData.h>
#include <mc/client/gui/TextAlignment.h>
#include <mc/client/gui/TextMeasureData.h>
#include <mc/client/gui/controls/UIRenderContext.h>
#include <mc/client/gui/screens/ScreenView.h>
#include <mc/client/input/Keymapping.h>
#include <mc/client/input/KeyboardRemappingLayout.h>
#include <mc/client/input/RemappingLayout.h>
#include <mc/client/options/IOptionRegistry.h>
#include <mc/client/player/LocalPlayer.h>
#include <mc/client/renderer/screen/MinecraftUIRenderContext.h>
#include <mc/deps/core/math/Color.h>
#include <mc/deps/input/RectangleArea.h>

#include "core/hotbar_labels.h"
#include "mod/BplBridge.h"

namespace hotbarlabels {
namespace {

// Label text color: white at alpha 0xCC (spec: ARGB 0xCCFFFFFF), with the
// context's drop shadow (TextMeasureData::renderShadow).
constexpr float kLabelAlpha = 0.80f; // 0xCC / 255
// drawDebugText layout box per label (generous so short labels never clip).
constexpr float kLabelBoxW = 40.0f;
constexpr float kLabelBoxH = 14.0f;
// Key labels are re-read at most once per second so settings rebinds show up.
constexpr std::chrono::seconds kRefreshInterval{1};
// Longer backoff when both live keybinds and options.txt fail.
constexpr std::chrono::seconds kFailureBackoff{5};

bool startsWithPrefix(std::string const& s, char const* prefix) {
    size_t const n = std::char_traits<char>::length(prefix);
    return s.size() >= n && s.compare(0, n, prefix) == 0;
}

// Best-effort options.txt fallback: read raw hotbar key codes from the
// vanilla options file and map them with the core VK table. Only used when
// the live remapping API is unavailable (null layout / throws / unknown actions).
// Prioritizes keyboard_type_0_ entries so keyboard_type_1_ never overwrites them.
bool loadOptionsTxtFullNames(std::vector<std::string>& full /* size 9 */) {
    std::vector<std::filesystem::path> candidates;
    try {
        // LeviLauncher instances: <cwd>/Minecraft Bedrock/Users/<id>/games/com.mojang/minecraftpe/options.txt
        std::filesystem::path users = std::filesystem::current_path() / "Minecraft Bedrock" / "Users";
        std::error_code       ec;
        if (std::filesystem::is_directory(users, ec)) {
            for (auto const& e : std::filesystem::directory_iterator(users, ec)) {
                auto p = e.path() / "games" / "com.mojang" / "minecraftpe" / "options.txt";
                if (std::filesystem::is_regular_file(p, ec)) candidates.push_back(p);
            }
        }
    } catch (...) {
    }
    try {
        // Use wide-char _wgetenv so non-ASCII (e.g. Japanese) Windows usernames are preserved.
        if (wchar_t const* appdata = ::_wgetenv(L"LOCALAPPDATA")) {
            std::filesystem::path base{appdata};
            candidates.push_back(
                base / L"Packages/Microsoft.MinecraftUWP_8wekyb3d8bbwe/LocalState/games/com.mojang/minecraftpe/options.txt"
            );
            candidates.push_back(
                base
                / L"Packages/Microsoft.MinecraftWindowsBeta_8wekyb3d8bbwe/LocalState/games/com.mojang/minecraftpe/options.txt"
            );
        }
    } catch (...) {
        return false;
    }
    for (auto const& path : candidates) {
        try {
            std::ifstream in{path};
            if (!in.is_open()) continue;
            std::array<int, 9>  codesType0{};
            std::array<bool, 9> hasType0{};
            std::array<int, 9>  codesOther{};
            std::array<bool, 9> hasOther{};
            bool                found = false;
            std::string         line;
            while (std::getline(in, line)) {
                auto parsed = hotbar::parseOptionsHotbarLine(line);
                if (!parsed) continue;
                int const slot = parsed->first;
                int const code = parsed->second;
                if (startsWithPrefix(line, "keyboard_type_0_")) {
                    codesType0[slot] = code;
                    hasType0[slot]   = true;
                    found            = true;
                } else if (!hasType0[slot] && !hasOther[slot]) {
                    codesOther[slot] = code;
                    hasOther[slot]   = true;
                    found            = true;
                }
            }
            if (!found) continue;
            for (int i = 0; i < 9; ++i) {
                int code = hasType0[i] ? codesType0[i] : (hasOther[i] ? codesOther[i] : 0);
                full[i]  = code == 0 ? "" : hotbar::keycodeDisplayName(code);
            }
            return true;
        } catch (...) {
            continue;
        }
    }
    return false;
}

} // namespace

HotbarMod& HotbarMod::getInstance() {
    static HotbarMod instance;
    return instance;
}

bool HotbarMod::load() {
    try {
        mLoaded.store(true, std::memory_order_release);
        if (auto self = mSelfWeak.lock()) {
            self->getLogger().info("HotbarKeyLabels: loaded");
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool HotbarMod::enable() {
    auto self = mSelfWeak.lock();
    if (!mLoaded.load(std::memory_order_acquire) || !self) return false;
    try {
        mShutdown.store(false, std::memory_order_release);
        if (!mUiListener) {
            auto& bus = ll::event::EventBus::getInstance();
            mUiListener = bus.emplaceListener<ll::event::render::AfterUIRenderEvent>(
                [](ll::event::render::AfterUIRenderEvent& ev) {
                    try {
                        getInstance().onAfterUiRender(ev);
                    } catch (...) {
                    }
                },
                ll::event::EventPriority::Normal,
                mSelfWeak
            );
        }
        return mUiListener != nullptr;
    } catch (...) {
        return false;
    }
}

bool HotbarMod::disable() {
    mShutdown.store(true, std::memory_order_release);
    ll::event::ListenerPtr listener;
    if (mUiListener) {
        listener = std::move(mUiListener);
        mUiListener.reset();
    }
    if (listener) {
        try {
            ll::event::EventBus::getInstance().removeListener(listener);
        } catch (...) {
        }
    }
    // Explicitly clear BPL source 2 on disable so the recorder never keeps stale labels.
    bplClearNow();
    {
        std::lock_guard lock(mMutex);
        mLabels.fill("");
        mHaveLabels   = false;
        mTriedRefresh = false;
        mLastRefresh  = {};
    }
    return true;
}

void HotbarMod::refreshLabels(::ClientInstance& client, std::chrono::steady_clock::time_point now) {
    // Primary source: the game's own live keybinds.
    std::vector<std::string> full(9);
    bool                     ok = false;
    try {
        ::IOptionRegistry&                         opts = client.getOptions();
        std::shared_ptr<::KeyboardRemappingLayout> layout;
        try {
            layout = opts.getCurrentKeyboardRemapping();
        } catch (...) {
            layout.reset();
        }
        if (layout) {
            bool anyActionRecognized = false;
            for (int i = 0; i < 9; ++i) {
                std::string               action = hotbar::hotbarActionName(i);
                ::Keymapping const&       km     = layout->getKeymappingByAction(action);
                if (km.mAction.get() == action) {
                    anyActionRecognized = true;
                }
                ::std::vector<int> const& keys = km.mKeys.get();
                if (keys.empty()) {
                    full[i] = ""; // unbound -> no label
                    continue;
                }
                // Raw key code -> own English name table. getMappedKeyName
                // returns localized UTF-8 text (e.g. Japanese), which the
                // 3-char shortening cuts into a single glyph.
                int key = keys.front();
                full[i] = key == 0 ? "" : hotbar::keycodeDisplayName(key);
            }
            // If the live remapping API recognized the hotbar actions (even if all 9
            // slots are intentionally unbound), trust it instead of re-reading options.txt.
            bool anyBound = std::any_of(full.begin(), full.end(), [](std::string const& s) { return !s.empty(); });
            ok            = anyActionRecognized || anyBound;
        }
    } catch (...) {
        ok = false;
    }
    if (!ok) {
        // Fallback: raw codes from options.txt + the core VK name table.
        try {
            ok = loadOptionsTxtFullNames(full);
        } catch (...) {
            ok = false;
        }
    }
    if (!ok) {
        {
            std::lock_guard lock(mMutex);
            mLastRefresh  = now;
            mTriedRefresh = true;
        }
        if (!mLoggedKeySourceFailure.exchange(true)) {
            try {
                if (auto self = mSelfWeak.lock()) {
                    self->getLogger().warn(
                        "HotbarKeyLabels: could not read hotbar bindings from the game or options.txt"
                    );
                }
            } catch (...) {
            }
        }
        return;
    }
    try {
        auto shortLabels = hotbar::shortenAllLabels(full);
        std::lock_guard lock(mMutex);
        for (int i = 0; i < 9; ++i) mLabels[i] = shortLabels[i];
        mLastRefresh  = now;
        mHaveLabels   = true;
        mTriedRefresh = true;
    } catch (...) {
    }
}

void HotbarMod::onAfterUiRender(ll::event::render::AfterUIRenderEvent& ev) noexcept {
    try {
        if (mShutdown.load(std::memory_order_acquire)) return;

        // 1) Require a local player in a world, with no menu/container/pause screen showing.
        ::ClientInstance* client = nullptr;
        try {
            auto ref = ll::service::getClientInstance();
            if (!ref.has_value()) {
                bplClearIfActive();
                return;
            }
            client = &ref.value();
        } catch (...) {
            bplClearIfActive();
            return;
        }
        if (!client) {
            bplClearIfActive();
            return;
        }

        ::LocalPlayer* player = nullptr;
        try {
            player = client->getLocalPlayer();
        } catch (...) {
            bplClearIfActive();
            return;
        }
        if (!player) {
            bplClearIfActive();
            return;
        }

        bool inGame = false;
        try {
            inGame = client->getMinecraftGame().isInGame();
        } catch (...) {
            bplClearIfActive();
            return;
        }
        if (!inGame) {
            bplClearIfActive();
            return;
        }

        // Gate out pause/container/inventory/chat/menu screens so labels never draw over them.
        bool hudInteractive = false;
        try {
            hudInteractive = client->isInWorldAndNotShowingAnyMenuScreens();
        } catch (...) {
            hudInteractive = false;
        }
        if (!hudInteractive) {
            bplClearIfActive();
            return;
        }

        // 2) F1 "Hide HUD" gating.
        try {
            if (client->getOptions().getHideHud()) {
                bplClearIfActive();
                return;
            }
        } catch (...) {
            // Read failure must not hide labels permanently; continue.
        }

        // 3) Per-view screen check: only draw over hud_screen.
        // If the top screen itself is not hud_screen, clear BPL source 2;
        // if top screen IS hud_screen and this event is an auxiliary layer (e.g. toast),
        // return without clearing hud_screen's active submission.
        try {
            std::string const screen = ev.screenView().getScreenName();
            if (screen != "hud_screen") {
                try {
                    if (client->getTopScreenName() != "hud_screen") {
                        bplClearIfActive();
                    }
                } catch (...) {
                }
                return;
            }
            try {
                if (client->getTopScreenName() != "hud_screen") {
                    bplClearIfActive();
                    return;
                }
            } catch (...) {
            }
        } catch (...) {
            return;
        }

        // 4) Refresh the key source periodically (throttled even when unbound or failing).
        auto const now = std::chrono::steady_clock::now();
        bool       shouldRefresh = false;
        {
            std::lock_guard lock(mMutex);
            if (!mTriedRefresh) {
                shouldRefresh = true;
            } else {
                auto const interval = mHaveLabels ? kRefreshInterval : kFailureBackoff;
                if ((now - mLastRefresh) >= interval) {
                    shouldRefresh = true;
                }
            }
        }
        if (shouldRefresh) {
            try {
                refreshLabels(*client, now);
            } catch (...) {
                return;
            }
        }

        // Take a thread-safe snapshot of the cached labels.
        std::array<std::string, 9> labels{};
        {
            std::lock_guard lock(mMutex);
            labels = mLabels;
        }
        bool any = false;
        for (auto const& l : labels) {
            if (!l.empty()) {
                any = true;
                break;
            }
        }
        if (!any) {
            bplClearIfActive();
            return;
        }

        // 5) Compute positions relative to the full GUI viewport, then
        // translate them by its origin to account for the safe area.
        ::MinecraftUIRenderContext& ctx = ev.uiRenderContext();
        double                      ox = 0.0, oy = 0.0, sw = 0.0, sh = 0.0;
        try {
            ::RectangleArea full = ctx.getFullClippingRectangle();
            ox                   = static_cast<double>(static_cast<float>(full._x0));
            oy                   = static_cast<double>(static_cast<float>(full._y0));
            sw                   = static_cast<double>(static_cast<float>(full._x1) - static_cast<float>(full._x0));
            sh                   = static_cast<double>(static_cast<float>(full._y1) - static_cast<float>(full._y0));
        } catch (...) {
            return;
        }
        if (!(sw > 0.0) || !(sh > 0.0)) {
            bplClearIfActive();
            return;
        }

        // 6) Opt-in Clean recording handoff (simpRec / BedrockPackLab source 2).
        // Skip local drawDebugText ONLY when BplSubmitOverlayV1 returns 1.
        {
            BplOverlayItemV1 items[kBplMaxItems]{};
            uint32_t         count = 0;
            for (int i = 0; i < 9 && count < kBplMaxItems; ++i) {
                if (labels[i].empty()) continue;
                hotbar::LabelPos  p  = hotbar::slotLabelPos(sw, sh, i);
                double const      px = p.x + ox;
                double const      py = p.y + oy;
                BplOverlayItemV1& it = items[count++];
                it.x0                = static_cast<float>(px);
                it.y0                = static_cast<float>(py);
                it.x1                = static_cast<float>(px + static_cast<double>(kLabelBoxW));
                it.y1                = static_cast<float>(py + static_cast<double>(kLabelBoxH));
                it.size              = 8.0f * static_cast<float>(hotbar::kLabelScale);
                it.rgba              = kBplLabelRgba;
                it.kind              = kBplKindText;
                bplCopyText(it.text, labels[i]);
            }
            if (count > 0) {
                float const guiW = static_cast<float>(ox + sw);
                float const guiH = static_cast<float>(oy + sh);
                float const cx0  = static_cast<float>(ox);
                float const cy0  = static_cast<float>(oy);
                float const cx1  = static_cast<float>(ox + sw);
                float const cy1  = static_cast<float>(oy + sh);
                if (bplSubmit(guiW, guiH, cx0, cy0, cx1, cy1, items, count)) {
                    if (!mLoggedBpl.exchange(true)) {
                        try {
                            if (auto self = mSelfWeak.lock()) {
                                self->getLogger().info(
                                    "HotbarKeyLabels: BPL overlay accepted (source 2), local draw suppressed"
                                );
                            }
                        } catch (...) {
                        }
                    }
                    return;
                }
            }
        }

        // 7) Fallback local draw: one short label at the top-left of each bound slot.
        ::mce::Color labelColor(255, 255, 255);
        // TextMeasureData/CaretMeasureData members are const-qualified
        // storage, so they are set via aggregate initialization.
        ::TextMeasureData textData{
            static_cast<float>(hotbar::kLabelScale), // fontSize
            0.0f,                                    // linePadding
            true,                                    // renderShadow (drop shadow)
            false,                                   // showColorSymbol
            false,                                   // hideHyphen
            ::ui::TextAlignment::Left                // alignment
        };
        ::CaretMeasureData caretData{0, false};

        bool drew = false;
        try {
            float const fx = static_cast<float>(ox), fy = static_cast<float>(oy);
            for (int i = 0; i < 9; ++i) {
                if (labels[i].empty()) continue; // unbound -> no label
                hotbar::LabelPos p = hotbar::slotLabelPos(sw, sh, i);
                ::RectangleArea  r;
                r._x0 = static_cast<float>(p.x) + fx;
                r._y0 = static_cast<float>(p.y) + fy;
                r._x1 = static_cast<float>(p.x) + fx + kLabelBoxW;
                r._y1 = static_cast<float>(p.y) + fy + kLabelBoxH;
                ctx.drawDebugText(
                    r,
                    std::string{labels[i]},
                    labelColor,
                    kLabelAlpha,
                    ::ui::TextAlignment::Left,
                    textData,
                    caretData
                );
                drew = true;
            }
            if (drew) ctx.flushText(0.016f, std::nullopt);
        } catch (...) {
            return;
        }
        if (drew && !mLoggedFirstDraw.exchange(true)) {
            try {
                if (auto self = mSelfWeak.lock()) {
                    self->getLogger().info("HotbarKeyLabels: overlay drawn (hud_screen)");
                }
            } catch (...) {
            }
        }
    } catch (...) {
        // Never let an overlay failure disturb the game or the UI pipeline.
    }
}

} // namespace hotbarlabels
