#include "ui/cTSUIPropertyTable.h"

#include "gz/cIGZWin.h"
#include "misc/HexParse.h"
#include "rz/RZTextParse.h"

#include <cstdlib>
#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSUIPropertyTable_vftable=??_7cTSUIPropertyTable@@6B@")
#pragma comment(linker, "/alternatename:_cTSUIPropertyTable_Constructor=??0cTSUIPropertyTable@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIPropertyTable_Destructor=??1cTSUIPropertyTable@@UAE@XZ")

cTSUIPropertyTable::cTSUIPropertyTable() = default;
cTSUIPropertyTable::~cTSUIPropertyTable() = default;

void cTSUIPropertyTable::SetProperty(const char *key, const char *value)
{
    if (key == nullptr || value == nullptr) return;
    mProperties[key] = value;
}

bool cTSUIPropertyTable::Has(const char *key) const
{
    return key != nullptr && mProperties.find(key) != mProperties.end();
}

const char *cTSUIPropertyTable::GetText(const char *key) const
{
    if (key == nullptr) return nullptr;
    const auto found = mProperties.find(key);
    return found == mProperties.end() ? nullptr : found->second.ToChar();
}

int32_t cTSUIPropertyTable::GetInt(const char *key) const
{
    const char *const text = GetText(key);
    return text == nullptr ? 0 : std::atoi(text);
}

float cTSUIPropertyTable::GetFloat(const char *key) const
{
    const char *const text = GetText(key);
    return text == nullptr ? 0.0f : static_cast<float>(rztext::ParseDouble(text));
}

uint32_t cTSUIPropertyTable::GetNumber(const char *key, bool hex) const
{
    const char *const text = GetText(key);
    if (text == nullptr) return 0;
    return hex ? hexparse::ParseHex32(text) : static_cast<uint32_t>(std::atoi(text));
}

bool cTSUIPropertyTable::GetBool(const char *key) const
{
    const char *const text = GetText(key);
    return text != nullptr && _stricmp(text, "true") == 0;
}

bool cTSUIPropertyTable::LoadFromWindow(cIGZWin *window)
{
    return window != nullptr && window->VisitChildren(cIGZWin::kIid, &AddCaptionProperty, this);
}

bool cTSUIPropertyTable::LoadFromChild(cIGZWin *window, uint32_t childId)
{
    if (window == nullptr) return false;
    return LoadFromWindow(reinterpret_cast<cIGZWin *>(window->GetChildWindowFromIDRecursive(childId)));
}

// A child whose caption reads `key=value` sets that pair; every other child is skipped. Only a missing child or
// context stops the walk.
bool __cdecl cTSUIPropertyTable::AddCaptionProperty(cIGZWin *, uint32_t, void *child, void *context)
{
    if (child == nullptr || context == nullptr) return false;
    auto *const table = static_cast<cTSUIPropertyTable *>(context);
    cRZString caption(*static_cast<cIGZWin *>(child)->GetCaption());
    cRZString key;
    if (caption.SplitAt('=', key)) {
        table->SetProperty(key.ToChar(), caption.ToChar());
    }
    return true;
}

namespace cTSUIPropertyTableAdapters {
bool __fastcall Has(cTSUIPropertyTable *self, void *, const char *key) { return self->Has(key); }
const char *__fastcall GetText(cTSUIPropertyTable *self, void *, const char *key) { return self->GetText(key); }
int32_t __fastcall GetInt(cTSUIPropertyTable *self, void *, const char *key) { return self->GetInt(key); }
float __fastcall GetFloat(cTSUIPropertyTable *self, void *, const char *key) { return self->GetFloat(key); }
uint32_t __fastcall GetNumber(cTSUIPropertyTable *self, void *, const char *key, uint32_t hex)
{
    return self->GetNumber(key, static_cast<uint8_t>(hex) != 0);
}
bool __fastcall GetBool(cTSUIPropertyTable *self, void *, const char *key) { return self->GetBool(key); }
bool __fastcall LoadFromWindow(cTSUIPropertyTable *self, void *, cIGZWin *window) { return self->LoadFromWindow(window); }
bool __fastcall LoadFromChild(cTSUIPropertyTable *self, void *, cIGZWin *window, uint32_t id)
{
    return self->LoadFromChild(window, id);
}
} // namespace cTSUIPropertyTableAdapters
