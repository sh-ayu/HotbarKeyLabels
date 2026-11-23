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

// Best-effort options.txt fallback: read raw hotbar key codes from the
// vanilla options file and map them with the core VK table. Only used when
// the live remapping API is unavailable (null layout / throws).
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
        if (char const* appdata = std::getenv("LOCALAPPDATA")) {
            std::filesystem::path base{appdata};
            candidates.push_back(
                base / "Packages/Microsoft.MinecraftUWP_8wekyb3d8bbwe/LocalState/games/com.mojang/minecraftpe/options.txt"
            );
            candidates.push_back(
                base
                / "Packages/Microsoft.MinecraftWindowsBeta_8wekyb3d8bbwe/LocalState/games/com.mojang/minecraftpe/options.txt"
            );
        }
    } catch (...) {
        return false;
    }
    for (auto const& path : candidates) {
        try {
            std::ifstream in{path};
            if (!in.is_open()) continue;
            std::array<int, 9> codes{};
            codes.fill(0);
            bool             found = false;
            std::string      line;
            while (std::getline(in, line)) {
                auto parsed = hotbar::parseOptionsHotbarLine(line);
                if (!parsed) continue;
                codes[parsed->first] = parsed->second;
                found                = true;
            }
            if (!found) continue;
            for (int i = 0; i < 9; ++i) {
                full[i] = codes[i] == 0 ? "" : hotbar::keycodeDisplayName(codes[i]);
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
        mLoaded = true;
        mSelf->getLogger().info("HotbarKeyLabels: loaded");
        return true;
    } catch (...) {
        return false;
    }
}

bool HotbarMod::enable() {
    if (!mLoaded || !mSelf) return false;
    try {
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
        return true;
    } catch (...) {
        return false;
    }
}

bool HotbarMod::disable() {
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
    return true;
}

void HotbarMod::refreshLabels(::ClientInstance& client) {
    // Primary source: the game's own live keybinds.
    std::vector<std::string> full(9);
    bool                     ok = false;
    try {
        ::IOptionRegistry& opts = client.getOptions();
        std::shared_ptr<::KeyboardRemappingLayout> layout;
        try {
            layout = opts.getCurrentKeyboardRemapping();
        } catch (...) {
            layout.reset();
        }
        if (layout) {
            for (int i = 0; i < 9; ++i) {
                std::string        action = hotbar::hotbarActionName(i);
                ::Keymapping const& km    = layout->getKeymappingByAction(action);
                ::std::vector<int> const& keys = km.mKeys.get();
                if (keys.empty()) {
                    full[i] = ""; // unbound -> no label
                    continue;
                }
                // Raw key code -> own English name table. getMappedKeyName
                // returns localized UTF-8 text (e.g. Japanese), which the
                // 3-char shortening cuts into a single glyph.
                int key  = keys.front();
                full[i]  = key == 0 ? "" : hotbar::keycodeDisplayName(key);
            }
            // An unknown action resolves to an empty mapping (key 0); treat
            // "nothing bound at all" as an API miss and use options.txt.
            ok = std::any_of(full.begin(), full.end(), [](std::string const& s) { return !s.empty(); });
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
        if (!mLoggedKeySourceFailure.exchange(true)) {
            try {
                mSelf->getLogger().warn(
                    "HotbarKeyLabels: could not read hotbar bindings from the game or options.txt"
                );
            } catch (...) {
            }
        }
        return;
    }
    try {
        auto shortLabels = hotbar::shortenAllLabels(full);
        for (int i = 0; i < 9; ++i) mLabels[i] = shortLabels[i];
        mHaveLabels = true;
    } catch (...) {
    }
}

void HotbarMod::onAfterUiRender(ll::event::render::AfterUIRenderEvent& ev) noexcept {
    try {
        // 1) AfterUIRenderEvent fires per view. Draw only over the in-game HUD.
        try {
            if (ev.screenView().getScreenName() != "hud_screen") return;
        } catch (...) {
            return;
        }

        // 2) Require a local player in a world.
        ::ClientInstance* client = nullptr;
        try {
            auto ref = ll::service::getClientInstance();
            if (!ref.has_value()) return;
            client = &ref.value();
        } catch (...) {
            return;
        }
        if (!client) return;

        ::LocalPlayer* player = nullptr;
        try {
            player = client->getLocalPlayer();
        } catch (...) {
            return;
        }
        if (!player) return;

        bool inGame = false;
        try {
            inGame = client->getMinecraftGame().isInGame();
        } catch (...) {
            return;
        }
        if (!inGame) return;

        // 3) F1 "Hide HUD" (and Hide GUI) gating.
        try {
            if (client->getOptions().getHideHud()) return;
        } catch (...) {
            // Read failure must not hide labels permanently; continue.
        }

        // 4) Refresh the key source about once per second so rebinds show up.
        try {
            auto now = std::chrono::steady_clock::now();
            if (!mHaveLabels || (now - mLastRefresh) >= kRefreshInterval) {
                refreshLabels(*client);
                mLastRefresh = now;
            }
        } catch (...) {
            return;
        }
        bool any = false;
        for (auto const& l : mLabels)
            if (!l.empty()) {
                any = true;
                break;
            }
        if (!any) return;

        // 5) Compute positions relative to the full GUI viewport, then
        // translate them by its origin to account for the safe area.
        ::MinecraftUIRenderContext& ctx = ev.uiRenderContext();
        double                      ox = 0.0, oy = 0.0, sw = 0.0, sh = 0.0;
        try {
            ::RectangleArea full = ctx.getFullClippingRectangle();
            ox                   = static_cast<double>(static_cast<float>(full._x0));
            oy                   = static_cast<double>(static_cast<float>(full._y0));
            sw = static_cast<double>(static_cast<float>(full._x1) - static_cast<float>(full._x0));
            sh = static_cast<double>(static_cast<float>(full._y1) - static_cast<float>(full._y0));
        } catch (...) {
            return;
        }
        if (!(sw > 0.0) || !(sh > 0.0)) return;

        // 6) Draw one short label at the top-left of each bound slot.
        ::mce::Color labelColor(255, 255, 255);
        // TextMeasureData/CaretMeasureData members are const-qualified
        // storage, so they are set via aggregate initialization.
        ::TextMeasureData textData{
            static_cast<float>(hotbar::kLabelScale), // fontSize
            0.0f,                                   // linePadding
            true,                                   // renderShadow (drop shadow)
            false,                                  // showColorSymbol
            false,                                  // hideHyphen
            ::ui::TextAlignment::Left                // alignment
        };
        ::CaretMeasureData caretData{0, false};

        bool drew = false;
        try {
            float const fx = static_cast<float>(ox), fy = static_cast<float>(oy);
            for (int i = 0; i < 9; ++i) {
                if (mLabels[i].empty()) continue; // unbound -> no label
                hotbar::LabelPos p = hotbar::slotLabelPos(sw, sh, i);
                ::RectangleArea  r;
                r._x0 = static_cast<float>(p.x) + fx;
                r._y0 = static_cast<float>(p.y) + fy;
                r._x1 = static_cast<float>(p.x) + fx + kLabelBoxW;
                r._y1 = static_cast<float>(p.y) + fy + kLabelBoxH;
                ctx.drawDebugText(
                    r,
                    std::string{mLabels[i]},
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
                mSelf->getLogger().info("HotbarKeyLabels: overlay drawn (hud_screen)");
            } catch (...) {
            }
        }
    } catch (...) {
        // Never let an overlay failure disturb the game or the UI pipeline.
    }
}

} // namespace hotbarlabels
