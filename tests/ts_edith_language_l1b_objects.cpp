// Differential tests for the node describers of src/ts/cEdithLanguageFormattersL1B1.cpp (animations, looks, places, new
// objects, timers): the text each appends, the strings it asks for and in which order, and that it leaves nothing allocated.
//
// Narrowings, besides those of tests/ts_edith_language_l1b.h:
// 0x438b70, 0x439fc0: for a global animation the original goes on to a set numbered by a variable it never set (0x438e50 and
//   0x43a2a8; the registers hold the low word of the object or the operands there). Nobody has that set, and the question is
//   not compared.
#include "ts_edith_language_l1b.h"

using namespace edithl1b;

namespace {

// The animation lists there are, and others around them.
const uint8_t kLists[] = {0x80, 0x81, 0x82, 0x83, 0x84, 0x86, 0x88, 0x89, 0x8a, 0x8b, 0x8c,
                          0x8d, 0x8e, 0x90, 0x91, 0x92, 0x98, 0x99, 0x9a, 0x9b, 0,    0x7f};

} // namespace

DIFF_TEST(EdithDescribe_AnimateObject, 0x438500)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        param.Word(8) = Value(r);
        PutVariable(param, 0xa, r);
        param.Byte(0xd) = static_cast<uint8_t>(r() % 4);
    };
    CompareDescriber(ctx, 0x438500, Replacement<edith::DescribeAnimateObject>(), shape,
                     {"anim id ", "in s.v.", "S: ", "???", ", Private", ", SemiGlobal", ", Global", "No Event Tree", "Interruptible",
                      "Flipped", "tag in", "Loop Count", "Blend in", "Blend out", "Temp2", "Flip Flag", "Sync", "Align", "Hurryable"});
}

DIFF_TEST(EdithDescribe_AnimateOverlay, 0x438b70)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        param.Word(8) = Value(r);
        PutVariable(param, 0xa, r);
        param.Byte(0xd) = kLists[r() % std::size(kLists)];
        param.Byte(0xf) = static_cast<uint8_t>(r() % 4);
        param.Byte(0x12) = static_cast<uint8_t>(r() % 4);
    };
    Options options;
    options.seeds = 3000;
    options.prepare = [](World &world, const XPrimParam &param) {
        if (param.Byte(0xd) == 0x80) world.ignoredSet = static_cast<uint16_t>(P(&F(kObject)));
    };
    CompareDescriber(ctx, 0x438b70, Replacement<edith::DescribeAnimateOverlay>(), shape,
                     {"in s.v.", "Global list", "Adult", "Child", "Social", "Object list", "Toddler", "Teen", "Elder", "Cat", "Dog",
                      "Baby", "Puppy", "Kitten", "S: ", "???", "No Event Tree", "Interruptible", "Flipped", "tag in", "Loop Count",
                      "Blend in", "Blend out", "Temp 2", "Flip Flag", "Sync", "Align", "owners", "Hurryable", "low", "medium", "high"},
                     options);
}

DIFF_TEST(EdithDescribe_AnimateStop, 0x439fc0)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        PutVariable(param, 7, r);
        param.Byte(0xa) = kLists[r() % std::size(kLists)];
        param.Byte(0xb) = static_cast<uint8_t>(r() % 2 ? 0 : r() % 14);
        param.Byte(0xc) = static_cast<uint8_t>(r() % 5);
    };
    Options options;
    options.seeds = 4000;
    options.prepare = [](World &world, const XPrimParam &param) {
        if (param.Byte(0xb) == 0 && param.Byte(0xa) == 0x80) world.ignoredSet = static_cast<uint16_t>(P(&param));
    };
    CompareDescriber(ctx, 0x439fc0, Replacement<edith::DescribeAnimateStop>(), shape,
                     {"in s.v.", "Global list", "Kitten list", "Object list", "S: ", "???", "All Overlay", "All Full", "All Anim",
                      "Carry", "(Idle", "Gesture", "Reaction", "Normal", "Facial Anim", "Facial Idle", "Receptivity", "Unknown",
                      "Flipped", ", blended", "short", "Flip Flag", "Stopping", "Any", "Low", "Medium", "High"},
                     options);
}

DIFF_TEST(EdithDescribe_MaterialChange, 0x4428e0)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        if (r() % 2) param.Byte(6) &= static_cast<uint8_t>(r());
        param.Word(7) = Value(r);
        PutVariable(param, 9, r);
        PutVariable(param, 0xc, r);
        if (r() % 4) param.Byte(0x11) &= ~2;
    };
    Options options;
    options.seeds = 4000;
    CompareDescriber(ctx, 0x4428e0, Replacement<edith::DescribeMaterialChange>(), shape,
                     {"snap shot", "in obj in", "in me", "Name index from", "material index from", "Name index 6", "material index 6",
                      "to: ???", "mesh found", "mesh group index from", "mesh group index -", "all model", "Mesh Group: ",
                      "Mesh Group: ???"},
                     options);
}

DIFF_TEST(EdithDescribe_DirectionTo, 0x43e0d0)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        param.Word(6) = static_cast<uint16_t>(r() % 0x38);
        PutVariable(param, 9, r);
    };
    CompareDescriber(ctx, 0x43e0d0, Replacement<edith::DescribeDirectionTo>(), shape, {":= dir from", "in degrees"});
}

DIFF_TEST(EdithDescribe_FindGoodLocation, 0x43f060)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Byte(4) = static_cast<uint8_t>(r() % 8 ? r() % 10 : r());
        PutVariable(param, 8, r);
        PutVariable(param, 0xb, r);
        param.Word(0xe) = Value(r);
    };
    Options options;
    options.seeds = 3000;
    CompareDescriber(ctx, 0x43f060, Replacement<edith::DescribeFindGoodLocation>(), shape,
                     {", find", "(find", ", start", "(start", "stack var", "local var", "literal", "global routing", " N", " NE", " E",
                      " SE", " S", " SW", " W", " NW", "editable", "prefer empty", "level", "border", "in front", "line of"},
                     options);
}

DIFF_TEST(EdithDescribe_GotoRoutingSlot, 0x43fe10)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) { param.Word(4) = Value(r), param.Word(6) = Value(r); };
    CompareDescriber(ctx, 0x43fe10, Replacement<edith::DescribeGotoRoutingSlot>(), shape,
                     {"(in ", "Slot index in Temp 0", "(#", "(#-", "global: #", "??? ", "failure", "footprint", "altitudes"});
}

DIFF_TEST(EdithDescribe_SnapInto, 0x4475a0)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) { PutVariable(param, 4, r), PutVariable(param, 7, r); };
    CompareDescriber(ctx, 0x4475a0, Replacement<edith::DescribeSnapInto>(), shape,
                     {"slot #", "slot number", "TEST ONLY", "Reset root"});
}

DIFF_TEST(EdithDescribe_RayTrace, 0x4467f0)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        if (r() % 2) param.Byte(4) = 0;
        PutVariable(param, 5, r);
        param.Byte(8) = static_cast<uint8_t>(r() % 5);
        PutVariable(param, 0xc, r);
        param.Byte(0xf) = static_cast<uint8_t>(r() % 5);
    };
    CompareDescriber(ctx, 0x4467f0, Replacement<edith::DescribeRayTrace>(), shape,
                     {"3/4", "targeting", "routing", "containment", "To Object", "into the world", "Windows"});
}

DIFF_TEST(EdithDescribe_CreateObject, 0x43ca60)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        if (r() % 4) param.Byte(8) = static_cast<uint8_t>(r() % 12);
        if (r() % 2) param.Byte(9) &= 0x3b; // the GUID is an operand
    };
    Options options;
    options.seeds = 3000;
    CompareDescriber(ctx, 0x43ca60, Replacement<edith::DescribeCreateObject>(), shape,
                     {"neighbor in", "Inventory Token", "temp0/1", "unknown[", "stack objs slot", "temp 0's slot", "object ids",
                      "pass temp", "duplicate", "fail if", "Moving", "copying"},
                     options);
}

DIFF_TEST(EdithDescribe_MakeNewCharacter, 0x440f30)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        PutVariable(param, 0xa, r);
        PutVariable(param, 7, r);
        param.Byte(0xd) = static_cast<uint8_t>(r());
    };
    CompareDescriber(ctx, 0x440f30, Replacement<edith::DescribeMakeNewCharacter>(), shape,
                     {"using ID", "using Neighbor", "1 and ID", "1 and Neighor", "(age in", "temp0/1", "temp Token", "from Bin",
                      "temp2/3", "unknown["});
}

DIFF_TEST(EdithDescribe_OnTimer, 0x445c20)
{
    const auto shape = [](XPrimParam &param, std::mt19937 &r) {
        param.Word(4) = Value(r);
        param.Byte(6) = static_cast<uint8_t>(r() % 4);
        param.Word(7) = Value(r);
        for (const uint32_t offset : {0xa, 0xd, 0x10}) PutVariable(param, offset, r);
        param.Byte(0x13) = static_cast<uint8_t>(r() % 4);
    };
    CompareDescriber(ctx, 0x445c20, Replacement<edith::DescribeOnTimer>(), shape,
                     {"( Start", "( Modify", "( Delete", "from temp 1", "Ticks till fire ", "Private", "SemiGlobal", "Global",
                      "No Event Tree", "Looping", "current params", "found in", "Reset Timer"});
}
