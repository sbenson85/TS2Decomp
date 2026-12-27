// Differential tests for the descriptions of behaviour nodes with operands (src/ts/cEdithLanguageFormattersL1A.h): the text
// each appends, the strings, trees, types and wants it asks for and in which order, that it leaves nothing allocated or held,
// and that it does not write the operands. The world is tests/ts_edith_language_l1a_fixture.h's; every phrase listed with a
// test must occur in its cases.
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// all: the plain getters (an object's trees, files and groups, a type's name) are called again at each use, as at 0x43b9cc and
//   0x43bcd3; their calls are not compared.
// 0x4395a0: for the list 0x80 the original leaves the set it falls back on unset (0x43975b loads the object's address into
//   its register), so a nameless animation is looked up in the set numbered by the low half of an address. The game has no
//   such set; the fake has none either, and the question is not compared.
// 0x43b820: the original gets the table of object types (0x43b9e0) and does nothing with it; a plain getter.
// 0x441480: the original looks the type up twice in a row (0x441703 and 0x441717); it is compared as once.
// 0x443da0: the original holds the object's files counted, and first the object's own one to no use (0x443e39, 0x443e48);
//   only that nothing stays held is compared.
#include "ts_edith_language_l1a_fixture.h"

using namespace edithfx;

DIFF_TEST(EdithDescribe_DistanceTo, 0x43e250)
{
    CompareDescriber(ctx, 0x43e250, &edith::DescribeDistanceTo, 1500, {7}, {{" in 1/100ths of a tile"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) { param.Word(4) = Value(r), param.Word(8) = Value(r); });
}

DIFF_TEST(EdithDescribe_PushInteraction, 0x4462e0)
{
    CompareDescriber(ctx, 0x4462e0, &edith::DescribePushInteraction, 3000, {9, 0xc, 0xf},
                     {{"getting interaction # from "}, {" of last FBA call "}, {", use icon from "}, {"GUID in temp4/5"},
                      {"Getting Icon Index from Temp6"}, {"Icon Index is"}, {", continue as current"}, {", use name"},
                      {", Force run check tree"}, {", Passing first 4 params in"}, {", Linking to"}, {", Returing ID in "}},
                     kAnyScene);
}

DIFF_TEST(EdithDescribe_AlterBudget, 0x43acf0)
{
    CompareDescriber(ctx, 0x43acf0, &edith::DescribeAlterBudget, 3000, {5},
                     {{"amount in temp 2 and 3"}, {"test if "}, {" may be added"}, {" may be subtracted"}, {"(add "}, {"(subtract "},
                      {" Multiplied by value in Temp2"}, {" Multiplied by "}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         param.Byte(4) = static_cast<uint8_t>(r() % 5); // 0 to 2 say whose the amount is, the others leave it to byte 5
                         param.Word(6) = Value(r);
                     });
}

DIFF_TEST(EdithDescribe_NewRelationship, 0x443da0)
{
    CompareDescriber(ctx, 0x443da0, &edith::DescribeNewRelationship, 3000, {6, 9, 0xc},
                     {{"variable "}, {"Get value from "}, {"Put value into "}, {"Fail if too small"}, {", Use Neighbor IDs"}}, kAnyScene);
}

DIFF_TEST(EdithDescribe_SetMotiveDelta, 0x446ed0)
{
    CompareDescriber(ctx, 0x446ed0, &edith::DescribeSetMotiveDelta, 1500, {4, 5}, {{"clear all"}, {" per hr, stop at "}, {", Auto Clearing"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         param.Word(8) = Value(r), param.Word(0xa) = Value(r);
                         if (r() % 2) param.Byte(7) &= 0xfe;
                     });
}

DIFF_TEST(EdithDescribe_SetToNext, 0x447080)
{
    CompareDescriber(ctx, 0x447080, &edith::DescribeSetToNext, 4000, {9},
                     {{" := next "}, {"unknown["}, {" where "}, {" [including disabled objects]"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         static const uint8_t kinds[] = {4, 7, 9, 0x22, 0, 3, 5, 8, 0x0a, 0x21, 0x23, 0x7f};
                         if (r() % 8) param.Byte(8) = static_cast<uint8_t>((r() & 0x80) | kinds[r() % std::size(kinds)]);
                         if (r() % 3 == 0) param.Byte(9) = 0x0a;
                         if (r() % 2) param.Byte(0xb) = static_cast<uint8_t>(r() % 2);
                         param.Word(0xd) = Value(r), param.Word(0xf) = Value(r);
                     });
}

DIFF_TEST(EdithDescribe_TestObjectType, 0x4482f0)
{
    CompareDescriber(ctx, 0x4482f0, &edith::DescribeTestObjectType, 2000, {0xa},
                     {{"(Return GUID selected"}, {"(type of "}, {"temporary inventory token"}, {" Checking against original"},
                      {", incoming ID is a neighbor ID"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         if (r() % 4 == 0) param.Dword(4) = 0x4c7cab2b;
                         param.Word(8) = Value(r);
                     });
}

// 0x440910: without an object too, where the original allows for none (0x440b95): a string that is not the semi-globals'.
DIFF_TEST(EdithDescribe_MakeActionString, 0x440910)
{
    CompareDescriber(ctx, 0x440910, &edith::DescribeMakeActionString, 8000, {0xf},
                     {{"string Mode, "}, {"To Sub Queue, "}, {"(Propagating)"}, {"(NonPropagating)"}, {"from globals"}, {"from semiglobals"},
                      {"from privates"}, {"???"}, {" from Semiglobal"}, {" from global"}, {"SubQueue"}, {"GUID in temp2/3"}, {"unknown["},
                      {", Using object ID in "}, {"table from temp 1"}, {", Using index of "}},
                     [](XPrimParam &param, Scene &scene, std::mt19937 &r) {
                         param.Byte(0xd) = static_cast<uint8_t>(r() % 3);
                         if (r() % 2) param.Word(6) &= 0xffef; // the index is in the node
                         if (r() % 4 == 0) param.Word(6) &= 0xfff3; // the first text there is
                         if (param.Byte(0xd)) return;
                         param.Word(0x12) = Value(r);
                         scene.hasBehavior = r() % 6 != 0;
                         scene.hasObject = (param.Word(6) & 0xc) == 8 || r() % 6 != 0;
                     });
}

DIFF_TEST(EdithDescribe_ManageInventory, 0x441480)
{
    CompareDescriber(ctx, 0x441480, &edith::DescribeManageInventory, 12000, {5, 0xa, 0xe, 0x11},
                     {{"the Global "}, {"the Lot "}, {"the Family "}, {"the Neighbor "}, {"the Game-Wide "}, {"Counted Inventory"},
                      {"Singular Inventory"}, {" from ID "}, {"GUID from Stack Object"}, {"semi or global file"}, {"of GUID: "},
                      {"tokens  of GUID"}, {", Reversed."}, {"Add token of"}, {"Add to token"}, {"Remove token of"}, {"Remove to token"},
                      {"Remove all tokens of"}, {"Remove all tokens from"}, {"Find the token"}, {"Read token of"}, {"read token at"},
                      {"Set To Next token  with"}, {"tokens in this inventory into"}, {"Copy token"}, {"inventory with id "},
                      {" from the inventory. "}, {"Remove token at"}, {"Push property"}, {"Pop property"}, {"Read token into"},
                      {"Get property"}, {"Save My Temp Token"}, {"Set To Next "}, {"Store the count of the "}, {"\nToken Index "},
                      {" Assign to: Token Index "}, {"Info of Stack Object."}, {"\nCreate Object"}, {"excluding contained objects."}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         param.Byte(8) = static_cast<uint8_t>(r() % 22); // 11 and 19 are the last
                         if (r() % 3 == 0) param.Dword(9) = 0;
                         param.Word(6) = Value(r), param.Word(0xf) = Value(r), param.Word(0x12) = Value(r);
                     });
}

// 0x4395a0: every list, those between them, and the global one with and without a name.
DIFF_TEST(EdithDescribe_AnimateSim, 0x4395a0)
{
    CompareDescriber(ctx, 0x4395a0, &edith::DescribeAnimateSim, 6000, {0xd},
                     {{"(anim id in s.v. "}, {"(anim id "}, {"Global list, name: ???"}, {"Global list"}, {"Adult list"}, {"Child list"},
                      {"Social Interaction list"}, {"Toddler list"}, {"Teen list"}, {"Elder list"}, {"Cat list"}, {"Dog list"}, {"Baby list"},
                      {"Puppy list"}, {"Kitten list"}, {"Object list"}, {"Object list, name: ???"}, {", name: S: "}, {", Private Event Tree: "},
                      {", SemiGlobal Event Tree: "}, {", Global Event Tree: "}, {"No Event Tree"}, {", Interruptible"}, {", Flipped"},
                      {", Trans to Idle"}, {", No Blend in"}, {", No Blend out"}, {", Start at tag in Temp 0"}, {", Anim Speed in Temp 2"},
                      {", Flip Flag in Temp 3"}, {", Synching Anim"}, {", Using Controlling Object"}, {", Not Hurryable"}, {", high priority"},
                      {", medium priority"}, {", low priority"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         param.Word(4) = Value(r);
                         if (r() % 8) param.Byte(0xa) = static_cast<uint8_t>(0x7f + r() % 0x1d); // 0x80 to 0x9a
                         if (r() % 6 == 0) param.Byte(0xa) = 0x80;
                         param.Byte(0xb) = static_cast<uint8_t>(r() % 4);
                         if (r() % 4 == 0) param.Word(8) = 0;
                         param.Byte(0x10) = static_cast<uint8_t>(r() % 5 - 1);
                     },
                     P(&Object()) & 0xffff);
}

DIFF_TEST(EdithDescribe_LookAt, 0x440470)
{
    CompareDescriber(ctx, 0x440470, &edith::DescribeLookAt, 4000, {5},
                     {{"(STOP"}, {"(Private Event Tree: "}, {"(SemiGlobal Event Tree: "}, {"(Global Event Tree: "}, {"No Event Tree"},
                      {" Targeting Camera "}, {" Targeting ID in "}, {" using default 3/4 height"}, {" targeting slot"}, {" routing slot"},
                      {" containment slot"}, {", including Spine"}, {", using duration in temp 0"}, {", no early exit"},
                      {"turnTowardsSpeed in temp 1"}, {", turn towards speed of "}, {"turnAwaySpeed in temp 1"}, {"turnAwaySpeed in temp 2"},
                      {", turn away speed of "}, {", ignoring Room"}, {", ignoring Frustrum"}, {", Not Hurryable"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         if (r() % 2) param.Byte(4) &= 0xfe;
                         param.Byte(0xf) = static_cast<uint8_t>(r() % 4);
                         if (r() % 4 == 0) param.Word(0xd) = 0;
                         param.Byte(0x12) = static_cast<uint8_t>(r() % 5);
                     });
}

DIFF_TEST(EdithDescribe_ChangeLight, 0x43c070)
{
    CompareDescriber(ctx, 0x43c070, &edith::DescribeChangeLight, 2000, {6},
                     {{", Targeting all lights on Object"}, {", Targeting light "}, {", Targeting light ???"}, {", Fade duration in Temp 1,"},
                      {" ticks,"}, {" Intensity in Temp 0"}, {" percent"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         static const uint8_t lights[] = {0xff, 0xfe, 0x80, 0x7f, 0, 1};
                         if (r() % 2) param.Byte(0xc) = lights[r() % std::size(lights)];
                         param.Word(9) = Value(r);
                     });
}

DIFF_TEST(EdithDescribe_Effect, 0x43b820)
{
    CompareDescriber(ctx, 0x43b820, &edith::DescribeEffect, 12000, {5, 0x10},
                     {{" Soft Start Effect"}, {" Hard start effect"}, {" Soft stop effect"}, {" Hard stop effect"}, {" Soft stop all"},
                      {" Hard stop all effects on"}, {" Fire and Forget"}, {" Interrogate Bone"}, {" clear Queue"}, {" Hard stop ALL"},
                      {" Soft stop ALL"}, {" Set State 1 "}, {" Set State 4 "}, {"Passing in effect ID"}, {", Affecting default effect"},
                      {", Affecting ???"}, {" Target"}, {" Routing"}, {" Containment"}, {", getting icon value from Temp6"},
                      {"temp4/5  using default object model"}, {"temp4/5  getting model name index"}, {"from neighbor ID in "},
                      {" using sheet P:"}, {" using sheet S:"}, {" using sheet G:"}, {" using sheet ???"}, {"Icon from object in "},
                      {", putting effect in priority Queue"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         if (r() % 16) param.Byte(4) = static_cast<uint8_t>(r() % 0x11);
                         static const uint8_t effects[] = {0xff, 0xfe, 0x80, 0x7f, 0x7e, 0, 1};
                         if (r() % 2) param.Byte(8) = effects[r() % std::size(effects)];
                         param.Byte(0xd) = static_cast<uint8_t>(r() % 4);
                         // The icons, the first of which wins: each needs the ones before it off.
                         static const uint16_t icons[] = {0x1000, 0x400, 0x10, 0x20, 0x4, 0};
                         if (r() % 4) param.Word(0xe) = static_cast<uint16_t>((param.Word(0xe) & ~0x1434) | icons[r() % std::size(icons)]);
                     });
}

DIFF_TEST(EdithDescribe_NewReach, 0x4435d0)
{
    CompareDescriber(ctx, 0x4435d0, &edith::DescribeNewReach, 4000, {7},
                     {{"Drop object onto Floor "}, {"Pick up Object in "}, {"Drop onto Object in "}, {", using slot # in temp 0"},
                      {",using slot number "}, {", object anim : none"}, {", object anim : ???"}, {", object anim : S: "}, {", using Sim age"},
                      {", grasp anim : none"}, {", grasp anim : ???"}, {", grasp anim : S: "}, {", expecting handedness in temp 3"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         param.Byte(0xe) = static_cast<uint8_t>(r() % 5);
                         param.Word(8) = Value(r), param.Word(0xf) = Value(r), param.Word(0x11) = Value(r);
                     });
}

DIFF_TEST(EdithDescribe_Message, 0x443290)
{
    CompareDescriber(ctx, 0x443290, &edith::DescribeMessage, 4000, {0x13, 9, 0xd, 0x10},
                     {{" Targetting specific target in "}, {" Targeting Selectable Sims using"}, {"Sims + Neighbors"}, {"Sims + NPCS"},
                      {"Neighbors Only"}, {"Targeting NPCS Only"}, {"All Sims"}, {"Targeting Objects"}, {"Everything"}, {" Targeting  using"},
                      {"In Same Room Only"}, {" targeting rooom in "}, {"Inside building Only"}, {"On Lot"}, {"On Same Level Only"},
                      {"OutSide Building Only"}, {" using filter , getting"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         param.Byte(7) = static_cast<uint8_t>(r() % 10), param.Byte(4) = static_cast<uint8_t>(r() % 7);
                     });
}

DIFF_TEST(EdithDescribe_ChangeOutfit, 0x43c3c0)
{
    CompareDescriber(ctx, 0x43c3c0, &edith::DescribeChangeOutfit, 4000, {0xd, 5},
                     {{"(Rebuild current outfit"}, {"(Change Outfit"}, {" using Stack Object"}, {" using GUID of "}, {" Selector of missing object"},
                      {" using GUID in temp0/1"}, {" using that sims outfits"}, {"index from "}, {", clearing GUID pointers"},
                      {", writing changes"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         if (r() % 2) param.Byte(4) &= 0xef;
                         if (r() % 3 == 0) param.Byte(4) &= 0xfe;
                     });
}

DIFF_TEST(EdithDescribe_Cinematic, 0x43c7c0)
{
    CompareDescriber(ctx, 0x43c7c0, &edith::DescribeCinematic, 3000, {0xa, 0xd},
                     {{"(Using scene name index found in "}, {"(Using Scene "}, {", Flip Cinematic"}, {", Pass in Flip"},
                      {", Start Animations Now"}, {", Show Entire House"}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         param.Word(4) = Value(r);
                         if (r() % 2) param.Byte(9) &= 0xef;
                         if (r() % 3 == 0) param.Byte(9) &= 0xdf;
                     });
}

DIFF_TEST(EdithDescribe_SatisfyWant, 0x4495b0)
{
    CompareDescriber(ctx, 0x4495b0, &edith::DescribeSatisfyWant, 3000, {4, 0xb, 0xe},
                     {{"<unknown want>"}, {" with value "}, {" with person in "}, {" with object in "}, {" with skill "}, {" with career "},
                      {" and level "}},
                     [](XPrimParam &, Scene &scene, std::mt19937 &r) {
                         if (r() % 8 == 0) scene.wantType = r();
                     });
}

// 0x43f580: without trees too, where the original allows for none (0x43f66a): only an operand that needs none is read then.
DIFF_TEST(EdithDescribe_FollowSim, 0x43f580)
{
    CompareDescriber(ctx, 0x43f580, &edith::DescribeFollowSim, 2000, {4}, {{" stack object's object array: "}, {" my object array: "}},
                     [](XPrimParam &param, Scene &scene, std::mt19937 &r) {
                         if (r() % 2) param.Byte(9) = 0;
                         param.Word(0xa) = Value(r);
                         scene.hasBehavior = r() % 6 != 0;
                         if (!scene.hasBehavior) param.Byte(4) = 7;
                     });
}

DIFF_TEST(EdithDescribe_LuaScript, 0x446ae0)
{
    CompareDescriber(ctx, 0x446ae0, &edith::DescribeLuaScript, 3000, {0xa, 0xd, 0x10},
                     {{" (Global - "}, {" (Private - "}, {" (Semi-Global - "}, {"defined in objLua file"}, {"(defined in description"},
                      {", param 1 = "}, {", param 2 = "}},
                     [](XPrimParam &param, Scene &, std::mt19937 &r) {
                         param.Word(4) = Value(r), param.Word(6) = Value(r);
                         if (r() % 3 == 0) param.Byte(8) &= 0xf9;
                     });
}
