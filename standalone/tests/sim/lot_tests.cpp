// Lots: what a lot is (cTSBaseLotInfo) and where it stands in the neighbourhood (cTSLotInfo).
#include "areas.h"
#include "model_world.h"
#include "stream_bytes.h"

#include "rz/cRZString.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"

#include <string>
#include <utility>

namespace golden {
namespace {

constexpr uint32_t kChanged = 0x20, kNew = 0x2000;
constexpr uint32_t kApartments = 8; // a lot type

std::string Text(const int32_t (&rect)[4])
{
    std::string text;
    for (const int32_t edge : rect) text += std::to_string(edge) + " ";
    return text;
}

std::string SizeOf(cITSBaseLotInfo &lot)
{
    int32_t width = 0, depth = 0;
    lot.GetSize(&width, &depth);
    return std::to_string(width) + "x" + std::to_string(depth);
}
std::string InnerSizeOf(cITSBaseLotInfo &lot)
{
    int32_t width = 0, depth = 0;
    lot.GetInnerSize(&width, &depth);
    return std::to_string(width) + "x" + std::to_string(depth);
}

// One height for each corner of a grid of width x depth tiles.
LotHeightVector Slope(int32_t width, int32_t depth)
{
    LotHeightVector heights;
    for (int32_t i = 0; i < (width + 1) * (depth + 1); ++i) heights.push_back(static_cast<float>(i) * 0.25f);
    return heights;
}

void LotShape(Test &t)
{
    ModelWorld world;
    const Counted<cITSBaseLotInfo> lot = Hold(cTSBaseLotInfo::Create());
    t.Equal("a new lot's flags", Hex(lot->GetFlags()), Hex(kNew));
    lot->SetSize(5, 4);
    t.Equal("a change marks it", Hex(lot->GetFlags()), Hex(kNew | kChanged));
    t.Equal("without roads", InnerSizeOf(*lot), "5x4");
    lot->SetRoadOnSide(0, true);
    t.Equal("a road on side 0", InnerSizeOf(*lot), "4x4");
    lot->SetRoadOnSide(1, true);
    lot->SetRoadOnSide(3, true);
    t.Equal("roads on sides 0, 1 and 3", InnerSizeOf(*lot), "4x2");
    lot->SetRoadOnSide(1, false);
    t.Equal("no road on side 1", lot->HasRoadOnSide(1), false);
    t.Equal("a road on side 3", lot->HasRoadOnSide(3), true);
    t.Equal("roads on sides 0 and 3", InnerSizeOf(*lot), "4x3");
    t.Equal("the size itself", SizeOf(*lot), "5x4");

    LotHeightVector heights;
    t.Equal("no heights yet", lot->GetHeights(&heights), false);
    t.Equal("too few heights", lot->SetHeights(Slope(4, 4)), false);
    t.Equal("a height for each corner", lot->SetHeights(Slope(5, 4)), true);
    t.Equal("the heights", lot->GetHeights(&heights) && heights == Slope(5, 4), true);
    lot->SetSize(6, 4);
    t.Equal("another size, no heights that fit", lot->GetHeights(&heights), false);

    // The class of a lot (what its Sims earn): one set for good only gives way to another.
    lot->SetLotClass(1, false);
    lot->SetLotClass(2, false);
    t.Equal("the class", lot->GetLotClass(), 2);
    lot->SetLotClass(3, true);
    lot->SetLotClass(1, false);
    t.Equal("a class set for good", lot->GetLotClass(), 3);
    lot->ResetLotClass();
    lot->SetLotClass(1, false);
    t.Equal("the class after a reset", lot->GetLotClass(), 1);
    lot->SetLotType(kApartments);
    lot->SetLotClass(2, true);
    t.Equal("apartments keep the class they had", lot->GetLotClass(), 1);

    lot->SetLotType(5);
    t.Equal("a hidden type is shown as", lot->GetLotType(), 1);
    world.SetOptions(0x400);
    t.Equal("with the option that shows it", lot->GetLotType(), 5);
    lot->ClearFlags(kChanged);
    t.Equal("no longer changed", lot->HasFlags(kChanged), false);
}

void FillLot(cITSBaseLotInfo &lot)
{
    lot.SetSize(3, 2);
    lot.SetLotType(kApartments);
    lot.SetRoadOnSide(2, true);
    lot.SetRotation(1);
    lot.SetNameText("Lot \"A\"");
    lot.SetDescription(*cRZString("Two lines\nof text").AsInterface());
    lot.SetHeights(Slope(3, 2));
    lot.SetRoadHeight(312.5f);
    lot.SetExtraFlags(0x41);
    lot.SetApartmentCount(6);
    lot.SetRentHigh(900);
    lot.SetRentLow(150);
}

void CheckLot(Test &t, const std::string &name, cITSBaseLotInfo &lot)
{
    t.Equal(name + "the size", SizeOf(lot), "3x2");
    t.Equal(name + "the type", lot.GetLotType(), kApartments);
    for (uint32_t side = 0; side < 4; ++side)
        t.Equal(name + "a road on side " + std::to_string(side), lot.HasRoadOnSide(side), side == 2);
    t.Equal(name + "the rotation", lot.GetRotation(), 1);
    t.Equal(name + "the name", lot.GetName()->ToChar(), "Lot \"A\"");
    t.Equal(name + "the description", lot.GetDescription()->ToChar(), "Two lines\nof text");
    LotHeightVector heights;
    t.Equal(name + "the heights", lot.GetHeights(&heights) && heights == Slope(3, 2), true);
    t.Equal(name + "the road's height", lot.GetRoadHeight(), 312.5f);
    t.Equal(name + "the extra flags", lot.GetExtraFlags(), 0x41);
    t.Equal(name + "the apartments", lot.GetApartmentCount(), 6);
    t.Equal(name + "the highest rent", lot.GetRentHigh(), 900);
    t.Equal(name + "the lowest rent", lot.GetRentLow(), 150);
}

void LotSaved(Test &t)
{
    ModelWorld world;
    const Counted<cITSBaseLotInfo> lot = Hold(cTSBaseLotInfo::Create());
    FillLot(*lot);
    const Bytes bytes = Saved(*lot->AsSerializable());
    const Counted<cITSBaseLotInfo> loaded = Hold(cTSBaseLotInfo::Create());
    if (!t.True("Read", Load(*loaded->AsSerializable(), bytes))) return;
    CheckLot(t, "loaded: ", *loaded);
    t.True("written again, the same bytes", Saved(*loaded->AsSerializable()) == bytes);

    const Counted<cITSBaseLotInfo> copy(lot->Clone()); // it comes with the references of the original: one
    lot->SetSize(9, 9);
    lot->SetNameText("Another");
    CheckLot(t, "copied: ", *copy);

    // Version 4: size, type, roads, rotation and heights only.
    const Counted<cITSBaseLotInfo> old = Hold(cTSBaseLotInfo::Create());
    const Bytes record = {4, 0, 1, 0, 0, 0, 1, 0, 0, 0, 2, 0b1001, 3, 4, 0, 0, 0, //
                          0, 0, 0x80, 0x3f, 0, 0, 0, 0x40, 0, 0, 0x40, 0x40, 0, 0, 0x80, 0x40};
    if (!t.True("read version 4", Load(*old->AsSerializable(), record))) return;
    t.Equal("version 4: the size", SizeOf(*old), "1x1");
    t.Equal("version 4: the type", old->GetLotType(), 2);
    t.Equal("version 4: a road on side 3", old->HasRoadOnSide(3), true);
    t.Equal("version 4: no road on side 1", old->HasRoadOnSide(1), false);
    t.Equal("version 4: the flags", old->GetFlags(), 0);
    LotHeightVector heights;
    t.Equal("version 4: the heights", old->GetHeights(&heights) && heights == LotHeightVector{1, 2, 3, 4}, true);
}

void LotPlace(Test &t)
{
    ModelWorld world;
    const Counted<cITSBaseLotInfo> base = Hold(cTSBaseLotInfo::Create());
    base->SetSize(5, 3);
    base->SetRoadOnSide(0, true);
    base->SetRoadOnSide(1, true);
    base->SetRotation(1);
    const Counted<cITSLotInfo> lot = Hold(cTSLotInfo::Create());
    lot->SetBaseLotInfo(base.get());
    lot->SetOrigin(20, 30);

    // The lot turned by quarters; the bounds are left, top, right and bottom.
    struct Case {
        uint8_t rotation;
        int relative;
        const char *bounds, *inner, *strip;
    };
    const Case cases[] = {
        {1, 0, "20 30 25 33 ", "21 30 25 32 ", "20 32 21 33 "},
        {2, 1, "20 30 23 35 ", "20 30 22 34 ", "22 34 23 35 "},
        {3, 2, "20 30 25 33 ", "20 31 24 33 ", "24 30 25 31 "},
        {0, 3, "20 30 23 35 ", "21 31 23 35 ", "20 30 21 31 "},
    };
    for (const Case &c : cases) {
        const std::string name = "rotation " + std::to_string(c.rotation) + ": ";
        lot->SetRotation(c.rotation);
        t.Equal(name + "against the lot's own", lot->GetRelativeRotation(), c.relative);
        int32_t rect[4] = {};
        lot->GetBounds(rect);
        t.Equal(name + "the bounds", Text(rect), c.bounds);
        lot->GetInnerBounds(rect);
        t.Equal(name + "without the roads", Text(rect), c.inner);
        lot->GetEdgeStrip(rect);
        t.Equal(name + "where the roads meet", Text(rect), c.strip);
    }
}

void Apartments(Test &t)
{
    ModelWorld world;
    const Counted<cITSLotInfo> lot = Hold(cTSLotInfo::Create());
    auto &base = *static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    base.SetLotType(2);
    t.Equal("a house takes no apartment", lot->AddConnection(1, 1) != 0, false);
    base.SetLotType(kApartments);
    base.SetApartmentCount(9);
    t.Equal("the apartments while none is let", lot->GetCappedBaseByte(), 9);

    // Apartment lot and the family in it.
    base.ClearFlags(kChanged);
    for (const auto &[apartment, family] : {std::pair{101, 5}, {102, 6}, {103, 5}}) lot->AddConnection(apartment, family);
    t.Equal("the lot changed", base.HasFlags(kChanged), true);
    t.Equal("the apartments let", lot->GetConnectionCount(), 3);
    t.Equal("the apartments once some are let", lot->GetCappedBaseByte(), 4);
    t.Equal("an apartment's family gets a word", lot->SetConnectionUnidentified2(6, 77) != 0, true);
    t.Equal("a family without apartment does not", lot->SetConnectionUnidentified2(9, 77) != 0, false);
    t.Equal("the word", lot->GetConnectionUnidentified2(1), 77);
    t.Equal("a family moves out", lot->RemoveConnectionBySecond(5) != 0, true);
    t.Equal("of its first apartment only", lot->GetConnectionUnidentified0(1), 103);
    t.Equal("an apartment is given up", lot->RemoveConnectionByFirst(102) != 0, true);
    t.Equal("it is gone", lot->RemoveConnectionByFirst(102) != 0, false);
    t.Equal("the apartment left", lot->GetConnectionUnidentified0(0), 103);
    t.Equal("the family left", lot->GetConnectionUnidentified1(0), 5);
}

void PlaceSaved(Test &t)
{
    ModelWorld world;
    const Counted<cITSLotInfo> lot = Hold(cTSLotInfo::Create());
    FillLot(*static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()));
    lot->SetOrigin(64, -3);
    lot->SetElevation(300.25f);
    lot->SetLotNumber(17);
    lot->SetRotation(2);
    cRZString description("Corner lot");
    lot->SetDescription(description.AsInterface());
    lot->SetLotId(4711);
    lot->AddConnection(201, 8);
    lot->AddConnection(202, 9);
    lot->SetConnectionUnidentified3(9, -4);
    Bytes bytes = Saved(*lot->AsSerializable());
    // The record ends with the values of other lots for this one: none here. Add two.
    bytes.resize(bytes.size() - 4);
    for (const uint8_t byte : {2, 0, 0, 0, 5, 0, 120, 0, 9, 0, 40, 0}) bytes.push_back(byte);

    const Counted<cITSLotInfo> loaded = Hold(cTSLotInfo::Create());
    if (!t.True("Read", Load(*loaded->AsSerializable(), bytes))) return;
    CheckLot(t, "the lot itself: ", *static_cast<cITSBaseLotInfo *>(loaded->GetBaseLotInfo()));
    int32_t x = 0, y = 0;
    loaded->GetOrigin(&x, &y);
    t.Equal("x", x, 64);
    t.Equal("y", y, -3);
    t.Equal("the elevation", loaded->GetElevation(), 300.25f);
    t.Equal("the lot's number", loaded->GetLotNumber(), 17);
    t.Equal("the rotation", loaded->GetRotation(), 2);
    t.Equal("the description", loaded->GetDescription()->ToChar(), "Corner lot");
    t.Equal("the lot's id", loaded->GetLotId(), 4711);
    if (t.Equal("the apartments let", loaded->GetConnectionCount(), 2)) {
        t.Equal("the second apartment", loaded->GetConnectionUnidentified0(1), 202);
        t.Equal("its family", loaded->GetConnectionUnidentified1(1), 9);
        t.Equal("its last word", loaded->GetConnectionUnidentified3(1), -4);
    }
    t.Equal("the value for 5", loaded->GetMappedValue(5), 120);
    t.Equal("the value for 9", loaded->GetMappedValue(9), 40);
    t.Equal("the value for one without", loaded->GetMappedValue(6), 100);
    t.True("written again, the same bytes", Saved(*loaded->AsSerializable()) == bytes);
}

} // namespace

Area LotTests()
{
    return {"lots",
            {{"size, roads, heights and class", &LotShape},
             {"a lot through its record, and copied", &LotSaved},
             {"a lot turned in its place", &LotPlace},
             {"apartments", &Apartments},
             {"a lot's place through its record", &PlaceSaved}}};
}

} // namespace golden
