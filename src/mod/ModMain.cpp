// Mod entry point: LL_REGISTER_MOD wiring (load/enable/disable).

#include <ll/api/mod/RegisterHelper.h>

#include "HotbarMod.h"

namespace hotbarlabels {

struct ModEntry {
    ll::mod::NativeMod* self_ = nullptr;
    bool load() {
        auto self = ll::mod::NativeMod::current();
        self_     = self.get();
        HotbarMod::getInstance().setSelf(self_);
        HotbarMod::getInstance().setSelfWeak(self);
        return HotbarMod::getInstance().load();
    }
    bool enable() { return HotbarMod::getInstance().enable(); }
    bool disable() { return HotbarMod::getInstance().disable(); }
};

ModEntry entry;

} // namespace hotbarlabels

LL_REGISTER_MOD(hotbarlabels::ModEntry, hotbarlabels::entry)
