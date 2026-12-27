#include "ui/cRZWinKeyAcceleratorRes.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZString.h"
#include "misc/HexParse.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "ui/cRZWinKeyAccelerator.h"

#include <cctype>
#include <cstdlib>
#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cRZWinKeyAcceleratorRes_vftable=??_7cRZWinKeyAcceleratorRes@@6BcIGZWinKeyAcceleratorRes@@@")
#pragma comment(linker, "/alternatename:_ts2_cRZWinKeyAcceleratorRes_resource_vftable=??_7cRZWinKeyAcceleratorRes@@6BcGZPersistResource@@@")

namespace {

constexpr uint32_t kVkCancel = 0x03u;
constexpr uint32_t kVkBack = 0x08u;
constexpr uint32_t kVkTab = 0x09u;
constexpr uint32_t kVkReturn = 0x0du;
constexpr uint32_t kVkShift = 0x10u;
constexpr uint32_t kVkControl = 0x11u;
constexpr uint32_t kVkMenu = 0x12u;
constexpr uint32_t kVkPause = 0x13u;
constexpr uint32_t kVkCapital = 0x14u;
constexpr uint32_t kVkEscape = 0x1bu;
constexpr uint32_t kVkSpace = 0x20u;
constexpr uint32_t kVkPrior = 0x21u;
constexpr uint32_t kVkNext = 0x22u;
constexpr uint32_t kVkEnd = 0x23u;
constexpr uint32_t kVkHome = 0x24u;
constexpr uint32_t kVkLeft = 0x25u;
constexpr uint32_t kVkUp = 0x26u;
constexpr uint32_t kVkRight = 0x27u;
constexpr uint32_t kVkDown = 0x28u;
constexpr uint32_t kVkSnapshot = 0x2cu;
constexpr uint32_t kVkInsert = 0x2du;
constexpr uint32_t kVkDelete = 0x2eu;
constexpr uint32_t kVkHelp = 0x2fu;
constexpr uint32_t kVkNumpad0 = 0x60u;
constexpr uint32_t kVkMultiply = 0x6au;
constexpr uint32_t kVkAdd = 0x6bu;
constexpr uint32_t kVkSubtract = 0x6du;
constexpr uint32_t kVkDecimal = 0x6eu;
constexpr uint32_t kVkDivide = 0x6fu;
constexpr uint32_t kVkF1Base = 0x6fu; // f<n> = VK_F1 + n - 1
constexpr uint32_t kVkNumLock = 0x90u;
constexpr uint32_t kVkScroll = 0x91u;
constexpr uint32_t kVkOem1 = 0xbau;
constexpr uint32_t kVkOemPlus = 0xbbu;
constexpr uint32_t kVkOemComma = 0xbcu;
constexpr uint32_t kVkOemMinus = 0xbdu;
constexpr uint32_t kVkOemPeriod = 0xbeu;
constexpr uint32_t kVkOem2 = 0xbfu;
constexpr uint32_t kVkOem3 = 0xc0u;
constexpr uint32_t kVkOem4 = 0xdbu;
constexpr uint32_t kVkOem5 = 0xdcu;
constexpr uint32_t kVkOem6 = 0xddu;
constexpr uint32_t kVkOem7 = 0xdeu;

// Matches cRZStringTokenizer::NextToken (0x1ad676) without reinterpret-casting cRZString.
bool NextToken(cRZString &src, char delimiter, cRZString &out)
{
    std::string &text = src.mString;
    for (;;) {
        size_t found = text.find(delimiter, 0);
        if (found == std::string::npos) {
            if (text.empty()) {
                return false;
            }
            out.mString.clear();
            out.mString.swap(text);
            return true;
        }
        size_t next = text.find_first_not_of(delimiter, found);
        if (found != 0) {
            out.mString.assign(text, 0, found);
            text.erase(0, next);
            return true;
        }
        text.erase(0, next);
    }
}

struct SubstringKeyEntry {
    const char *name;
    uint32_t keyCode;
};

constexpr SubstringKeyEntry kSubstringKeys[] = {
    {"numlock", kVkNumLock},
    {"capslock", kVkCapital},
    {"scrolllock", kVkScroll},
    {"back", kVkBack},
    {"tab", kVkTab},
    {"return", kVkReturn},
    {"enter", kVkReturn},
    {"pause", kVkPause},
    {"break", kVkCancel},
    {"cancel", kVkCancel},
    {"esc", kVkEscape},
    {"space", kVkSpace},
    {"pageup", kVkPrior},
    {"pagedown", kVkNext},
    {"end", kVkEnd},
    {"home", kVkHome},
    {"left", kVkLeft},
    {"up", kVkUp},
    {"right", kVkRight},
    {"down", kVkDown},
    {"printscreen", kVkSnapshot},
    {"insert", kVkInsert},
    {"delete", kVkDelete},
    {"help", kVkHelp},
};

constexpr SubstringKeyEntry kPrefixKeys[] = {
    {"`", kVkOem3},
    {"~", kVkOem3},
    {"-", kVkOemMinus},
    {"_", kVkOemMinus},
    {"=", kVkOemPlus},
    {"+", kVkOemPlus},
    {"[", kVkOem4},
    {"{", kVkOem4},
    {"]", kVkOem6},
    {"}", kVkOem6},
    {"\\", kVkOem5},
    {"|", kVkOem5},
    {";", kVkOem1},
    {":", kVkOem1},
    {"semicolon", kVkOem1},
    {"'", kVkOem7},
    {"\"", kVkOem7},
    {",", kVkOemComma},
    {"<", kVkOemComma},
    {".", kVkOemPeriod},
    {">", kVkOemPeriod},
    {"/", kVkOem2},
    {"?", kVkOem2},
};

bool ParseNamedKey(cRZString &token, uint32_t &keyCode)
{
    const std::string &s = token.mString;

    for (const SubstringKeyEntry &entry : kSubstringKeys) {
        if (s.find(entry.name) != std::string::npos) {
            keyCode = entry.keyCode;
            return true;
        }
    }

    for (const SubstringKeyEntry &entry : kPrefixKeys) {
        if (s.find(entry.name) == 0) {
            keyCode = entry.keyCode;
            return true;
        }
    }

    if (s.find("f") == 0 && s.size() > 1 && std::isdigit(static_cast<unsigned char>(s[1])) != 0) {
        token.mString.erase(0, 1);
        rzini::TrimBoth(token);
        keyCode = static_cast<uint32_t>(std::atoi(token.mString.c_str()) + static_cast<int>(kVkF1Base));
        return true;
    }

    if (s.find("numpad") != std::string::npos) {
        token.mString.erase(0, 6);
        rzini::TrimBoth(token);
        if (!token.mString.empty()) {
            if (std::isdigit(static_cast<unsigned char>(token.mString[0])) != 0) {
                keyCode = static_cast<uint32_t>(std::atoi(token.mString.c_str()) + static_cast<int>(kVkNumpad0));
            } else if (token.mString.find("*") != std::string::npos) {
                keyCode = kVkMultiply;
            } else if (token.mString.find("+") != std::string::npos) {
                keyCode = kVkAdd;
            } else if (token.mString.find("-") != std::string::npos) {
                keyCode = kVkSubtract;
            } else if (token.mString.find(".") != std::string::npos) {
                keyCode = kVkDecimal;
            } else if (token.mString.find("/") != std::string::npos) {
                keyCode = kVkDivide;
            }
        }
        return true;
    }

    return false;
}

} // namespace

cRZWinKeyAcceleratorRes::cRZWinKeyAcceleratorRes() = default;

// +4 slot 12 deleting destructor 0x9bd36f -> 0x9bd380
cRZWinKeyAcceleratorRes::~cRZWinKeyAcceleratorRes() = default;

// 0x9bd640 (+4 thunk 0x9bd667)
bool cRZWinKeyAcceleratorRes::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZWinKeyAcceleratorRes::kIid) {
        *out = this;
        AddRef();
        return true;
    }
    return cGZPersistResource::QueryInterface(riid, out);
}

// folded 0x9a7d10 (+4 thunk 0x9a7d18)
uint32_t cRZWinKeyAcceleratorRes::AddRef()
{
    return cGZPersistResource::AddRef();
}

// 0x9bd6e0 -> 0x9b6260 (+4 thunk 0x9bd6e8)
uint32_t cRZWinKeyAcceleratorRes::Release()
{
    return cGZPersistResource::Release();
}

// 0x9bd670
bool cRZWinKeyAcceleratorRes::RegisterResources(cIGZWinKeyAccelerator *accelerator)
{
    for (const auto &entry : mAccelerators) {
        accelerator->AddKey(entry.first, entry.second);
    }
    return true;
}

// 0x9bd4c0
bool __stdcall cRZWinKeyAcceleratorRes::ReadLine(cIGZPersistDBSerialRecord *record, std::string *out)
{
    out->clear();
    char ch = 0;
    while (record->GetFieldVoid(&ch, 1)) {
        if (ch == '\r' || ch == '\n') {
            if (!out->empty()) {
                break;
            }
        } else {
            out->push_back(ch);
        }
    }
    return !out->empty();
}

// 0x9bd720
bool cRZWinKeyAcceleratorRes::Read(cIGZPersistDBSerialRecord *record)
{
    cRZString rawLine;
    cRZString line;
    cRZString keyPart;
    cRZString token;

    while (ReadLine(record, &rawLine.mString)) {
        rzini::TrimBoth(rawLine);
        line.mString.assign(rawLine.mString.c_str(), rawLine.mString.size());
        if (line.mString.empty()) {
            continue;
        }
        if (line.mString[0] == ';') {
            continue;
        }
        if (line.mString.find("//") == 0) {
            continue;
        }

        size_t hexPos = line.mString.find("0x");
        if (hexPos == std::string::npos) {
            continue;
        }
        size_t eqPos = line.mString.find('=');
        if (eqPos == std::string::npos) {
            continue;
        }

        size_t secondEq = line.mString.find('=', eqPos + 1);
        if (secondEq != std::string::npos && secondEq < hexPos) {
            keyPart.mString.assign(line.mString.c_str(), secondEq - 1);
            line.mString.erase(0, secondEq + 1);
        } else {
            if (!line.SplitAt('=', keyPart)) {
                continue;
            }
        }

        bool isKeyUp = false;
        bool hasCtrl = false;
        bool hasShift = false;
        bool hasAlt = false;
        bool hasAll = false;
        uint32_t keyCode = 0;

        while (NextToken(keyPart, ' ', token)) {
            rzini::TrimBoth(token);
            rzstring::LowerCase(token);

            if (token.mString == "down") {
                if (keyCode != 0) {
                    isKeyUp = false;
                }
                // ORIGINAL-BUG: 0x9bdafe — missing else after "down" falls through to the key-name lookup,
                // overwriting keyCode with VK_DOWN (0x28).
            }

            if (token.mString == "up" && keyCode != 0) {
                isKeyUp = true;
                continue;
            }

            if (token.mString == "control") {
                hasCtrl = true;
                continue;
            }
            if (token.mString == "shift") {
                hasShift = true;
                continue;
            }
            if (token.mString == "alt") {
                hasAlt = true;
                continue;
            }
            if (token.mString == "all") {
                hasAll = true;
                continue;
            }

            if (token.mString.size() == 1 &&
                std::isalnum(static_cast<unsigned char>(token.mString[0])) != 0) {
                rzstring::UpperCase(token);
                keyCode = static_cast<uint32_t>(static_cast<unsigned char>(token.mString[0]));
                continue;
            }

            if (token.mString.find("0x") == 0) {
                keyCode = hexparse::ParseHex32(token.mString.c_str());
                continue;
            }

            if (token.mString.find_first_not_of("0123456789") == std::string::npos) {
                keyCode = static_cast<uint32_t>(std::atoi(token.mString.c_str()));
                continue;
            }

            ParseNamedKey(token, keyCode);
        }

        size_t quotePos = line.mString.find('"');
        if (quotePos != std::string::npos) {
            line.mString.erase(quotePos);
        }

        uint32_t fields[4] = {};
        uint32_t fieldCount = 0;
        while (NextToken(line, ' ', token)) {
            char *endPtr = nullptr;
            uint32_t value = 0;
            if (token.StartsWith("-", 1, true)) {
                value = static_cast<uint32_t>(std::strtol(token.mString.c_str(), &endPtr, 0));
            } else {
                value = static_cast<uint32_t>(std::strtoul(token.mString.c_str(), &endPtr, 0));
            }
            if (fieldCount < 4 && endPtr == token.mString.c_str() + token.mString.size()) {
                fields[fieldCount++] = value;
            }
        }

        if (keyCode == 0) {
            if (hasCtrl) {
                keyCode = kVkControl;
                hasCtrl = false;
            } else if (hasShift) {
                keyCode = kVkShift;
                hasShift = false;
            } else if (hasAlt) {
                keyCode = kVkMenu;
                hasAlt = false;
            } else {
                continue;
            }
        }

        cGZMessage message{};
        message.mId = fields[0];
        message.mData1 = fields[1];
        message.mNumber = fields[2];
        message.mData3 = fields[3];

        uint32_t baseKey = isKeyUp ? (keyCode | cRZWinKeyAccelerator::kKeyUpFlag) : keyCode;
        if (!hasAll) {
            uint32_t packed = baseKey;
            if (hasCtrl) {
                packed |= cRZWinKeyAccelerator::kModifierControl;
            }
            if (hasShift) {
                packed |= cRZWinKeyAccelerator::kModifierShift;
            }
            if (hasAlt) {
                packed |= cRZWinKeyAccelerator::kModifierAlt;
            }
            mAccelerators.emplace(packed, message);
        } else {
            for (uint32_t mods = 0; mods < 8u; ++mods) {
                mAccelerators.emplace(baseKey | (mods << 16), message);
            }
        }
    }

    return true;
}

// folded 0x18a7a0
bool cRZWinKeyAcceleratorRes::Write(cIGZPersistDBSerialRecord *)
{
    return false;
}

// 0x9bd4b0 -> folded 0x18a7a0
bool cRZWinKeyAcceleratorRes::UnidentifiedSlot6(uint32_t)
{
    return false;
}

// 0x9bd490
bool cRZWinKeyAcceleratorRes::GetClassName(cIGZString *out)
{
    out->FromChar("cRZWinKeyAcceleratorRes");
    return true;
}

// 0x9bd4b0 -> folded 0x18a7a0
bool cRZWinKeyAcceleratorRes::UnidentifiedSlot8(uint32_t)
{
    return false;
}

// ---- RVA adapters (qualified calls, never virtual dispatch) ----

bool __fastcall cRZWinKeyAcceleratorResAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cRZWinKeyAcceleratorRes::QueryInterface(riid, out);
}

bool __fastcall cRZWinKeyAcceleratorResAdapters::FaceQueryInterface(cGZPersistResource *face, void *, uint32_t riid,
                                                                    void **out)
{
    [[msvc::forceinline_calls]] return Self::FromResource(face)->cRZWinKeyAcceleratorRes::QueryInterface(riid, out);
}

bool __fastcall cRZWinKeyAcceleratorResAdapters::RegisterResources(Self *self, void *,
                                                                   cIGZWinKeyAccelerator *accelerator)
{
    [[msvc::forceinline_calls]] return self->cRZWinKeyAcceleratorRes::RegisterResources(accelerator);
}

bool __fastcall cRZWinKeyAcceleratorResAdapters::Read(Self *self, void *, cIGZPersistDBSerialRecord *record)
{
    [[msvc::forceinline_calls]] return self->cRZWinKeyAcceleratorRes::Read(record);
}

bool __fastcall cRZWinKeyAcceleratorResAdapters::GetClassName(Self *self, void *, cIGZString *out)
{
    [[msvc::forceinline_calls]] return self->cRZWinKeyAcceleratorRes::GetClassName(out);
}

cRZWinKeyAcceleratorRes *__fastcall cRZWinKeyAcceleratorResAdapters::DeletingDestructor(Self *self, void *,
                                                                                        uint32_t flags)
{
    self->cRZWinKeyAcceleratorRes::~cRZWinKeyAcceleratorRes();
    if (flags & 1u) {
        ::operator delete(self, Self::kSize);
    }
    return self;
}

cRZWinKeyAcceleratorRes *__fastcall cRZWinKeyAcceleratorResAdapters::FaceDeletingDestructor(cGZPersistResource *face,
                                                                                            void *, uint32_t flags)
{
    return DeletingDestructor(Self::FromResource(face), nullptr, flags);
}
