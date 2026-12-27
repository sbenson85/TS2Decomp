#include "hook/hooks.h"
#include "ts/cTSKeyXlate.h"

namespace {

// The game's rule objects have the game's vtables, so they reach our TranslateKey through this adapter; virtual members
// are hooked through qualified calls, never their member pointers.
struct cTSKeyXlateAdapters {
    static bool __fastcall TranslateKey(cTSKeyXlate *self, void *, const cGZPersistResourceKey *from,
                                        cGZPersistResourceKey *to)
    {
        return self->cTSKeyXlate::TranslateKey(from, to);
    }
};

const HookSpec kHooks[] = {
    {"cTSKeyXlate_TranslateKey", 0x1e5770, 32, 0xcf9e32f5, reinterpret_cast<void *>(&cTSKeyXlateAdapters::TranslateKey)},
    {"InstallSegmentKeyTranslations", 0x1dab60, 32, 0xf77c872a, reinterpret_cast<void *>(&InstallSegmentKeyTranslations)},
};
REGISTER_HOOKS(kHooks);

} // namespace
