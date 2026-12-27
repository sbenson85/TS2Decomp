// ZodiacSigns (src/ui/ZodiacSigns.h). Built /O1 as the game's.
#include "ui/ZodiacSigns.h"

#include "ui/ClothingDialogShared.h" // kUIImageGroup
#include "ui/SimEditorCodes.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSUIPaintingService.h"

#include <new>

namespace {

constexpr uint16_t kNameTable = 0x90; // the entry is the sign
constexpr uint32_t kNameGroup = 0x7f96c284;
constexpr uint32_t kImages[ZodiacSigns::kSigns] = {0xab202525, 0xab202505, 0xab202515, 0xab202540,
                                                   0xab202530, 0xab202535, 0xab202520, 0xab202545,
                                                   0xab202510, 0xab202550, 0xab202555, 0xab202500};

} // namespace

bool ZodiacSigns::Load()
{
    for (uint16_t number = 1; number <= kSigns; ++number) {
        Sign &sign = mSigns[number];
        if (!ui_image::LoadUIImageResource(kImages[number - 1], cIGZBuffer::kIid, sign.mImage.AsPPVoid(),
                                           clothing::kUIImageGroup))
            return false;
        sign.mName.Copy(*vacation_ui::TableText(kNameTable, number, kNameGroup).AsInterface());
    }
    return true;
}

cIGZBuffer *ZodiacSigns::GetImage(int16_t sign) { return IsStarSign(sign) ? mSigns[sign].mImage.Get() : nullptr; }

const cRZString *ZodiacSigns::GetName(int16_t sign) { return &mSigns[IsStarSign(sign) ? sign : 0].mName; }

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

ZodiacSigns::Sign *__fastcall ZodiacSignsAdapters::ConstructSign(void *memory) { return ::new (memory) ZodiacSigns::Sign; }
void __fastcall ZodiacSignsAdapters::DestroySign(ZodiacSigns::Sign *sign) { sign->~Sign(); }
void __fastcall ZodiacSignsAdapters::Destroy(ZodiacSigns *self) { self->~ZodiacSigns(); }
bool __fastcall ZodiacSignsAdapters::Load(ZodiacSigns *self) { return self->Load(); }
cIGZBuffer *__fastcall ZodiacSignsAdapters::GetImage(ZodiacSigns *self, void *, int16_t sign)
{
    return self->GetImage(sign);
}
const cRZString *__fastcall ZodiacSignsAdapters::GetName(ZodiacSigns *self, void *, int16_t sign)
{
    return self->GetName(sign);
}
