// CloneControl (src/ui/CloneControl.h). Built /O1 as the game's.
#include "ui/CloneControl.h"

#include "gz/cIGZCOM.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "ui/cIGZLegacyImage.h"

namespace {

constexpr uint32_t kButtonClass = 0x22ecfc47;
constexpr uint32_t kColorCount = 6;
constexpr uint32_t kTooltipColorCount = 3;
constexpr uint32_t kSoundCount = 3;
constexpr uint32_t kBlack = 0xff000000;

} // namespace

bool __cdecl CloneControl(cIGZWinBtn *source, uint32_t iid, void **out)
{
    if (!source) return false;
    cRZAutoRefCount<cIGZWinBtn> clone;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kButtonClass, cIGZWinBtn::kIID, clone.AsPPVoid()))) return false;

    clone->SetType(source->GetType());
    clone->SetCaption(source->GetButtonCaption());

    uint32_t alignment = 0;
    source->GetAlignment(&alignment);
    clone->SetAlignment(alignment);

    // DEVIATION(ub-fix): 0x742402 hands on an uninitialised font id when the source has none.
    uint32_t font = 0;
    source->GetFontID(&font);
    clone->SetFontID(font);

    uint32_t color = kBlack; // a colour the source has not set becomes the one before it
    for (uint32_t i = 0; i < kColorCount; ++i) {
        source->GetColorRGB(i, &color);
        clone->SetColorRGB(i, color);
    }
    for (uint32_t i = 0; i < kTooltipColorCount; ++i) {
        uint8_t red = 0;
        uint8_t green = 0;
        uint8_t blue = 0;
        source->GetTooltipColor(i, &red, &green, &blue);
        clone->SetTooltipColor(i, red, green, blue);
    }
    for (uint32_t i = 0; i < kSoundCount; ++i) clone->SetSound(i, source->GetSound(i));

    uint32_t marginLeft = 0;
    uint32_t marginTop = 0;
    source->GetMargins2(&marginLeft, &marginTop);
    clone->SetMargins2(marginLeft, marginTop);

    int32_t tooltipX = 0;
    int32_t tooltipY = 0;
    source->GetTooltipOffset(&tooltipX, &tooltipY);
    clone->SetTooltipOffset(static_cast<int16_t>(tooltipX), static_cast<int16_t>(tooltipY));

    uint32_t tooltipFlags = 0;
    source->GetTooltipFlags(&tooltipFlags);
    clone->SetTooltipFlags(tooltipFlags);

    cRZString tooltip;
    source->GetTooltip(&tooltip);
    clone->SetTooltip(&tooltip);

    cIGZLegacyImage *image = nullptr;
    source->GetImage(&image);
    if (image) clone->SetImageResource(image);

    return clone->QueryInterface(iid, out);
}
