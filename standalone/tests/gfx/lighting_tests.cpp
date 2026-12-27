// The sun's height map, lighting scripts, light settings, vertex formats and material names.
#include "tests/gfx/support.h"

#include "gz/LightingCommands.h"
#include "gz/cVertexFormat.h"
#include "rz/cRZString.h"
#include "sg/cLightSettings.h"
#include "sg/cLightingParserState.h"
#include "sg/cMaterialNameParts.h"
#include "sg/cSunHeightMap.h"

#include <cstdio>

namespace golden {
namespace {

using namespace gfx;

// One row of the map's shadow heights.
std::string Row(const nTSSG::cSunHeightMap &map, int32_t y)
{
    std::string text;
    for (int32_t x = 0; x < map.mWidth; ++x) {
        char number[32];
        std::snprintf(number, sizeof(number), "%s%g", x == 0 ? "" : " ", map.mHeights[y * map.mWidth + x]);
        text += number;
    }
    return text;
}
void EqualChanged(Test &test, const nTSSG::cSunHeightMap &map, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    test.Equal("changed left", map.mChanged[0], left);
    test.Equal("changed top", map.mChanged[1], top);
    test.Equal("changed right", map.mChanged[2], right);
    test.Equal("changed bottom", map.mChanged[3], bottom);
}

void SunShadowAlongX(Test &test)
{
    nTSSG::cSunHeightMap map;
    map.Resize(6, 1, 1.0f, 0.0f);
    map.mValues[1] = 3.0f;
    // Light along x: the shadow of the height at x = 1 falls by the light's slope, one per cell.
    const float fromLow[3] = {-1.0f, 0.0f, 1.0f};
    map.BuildShadow(fromLow);
    test.Equal("towards high x", Row(map, 0), "0 3 2 1 0 0");
    EqualChanged(test, map, 1, 0, 3, 0);
    test.Equal("not flat", map.mFlat, 0);
    // The other way round, at half the slope.
    map.Resize(6, 1, 1.0f, 0.0f);
    map.mValues[4] = 3.0f;
    const float fromHigh[3] = {2.0f, 0.0f, 1.0f};
    map.BuildShadow(fromHigh);
    test.Equal("towards low x", Row(map, 0), "1 1.5 2 2.5 3 0");
    // A cell twice as wide doubles the fall per cell; a higher value in the shadow starts its own.
    map.Resize(6, 1, 2.0f, 0.0f);
    map.mValues = {0.0f, 5.0f, 0.0f, 4.0f, 0.0f, 0.0f};
    map.BuildShadow(fromLow);
    test.Equal("wider cells", Row(map, 0), "0 5 3 4 2 0");
}

void SunShadowAlongY(Test &test)
{
    nTSSG::cSunHeightMap map;
    map.Resize(3, 4, 1.0f, 0.0f);
    map.mValues[1 * 3 + 1] = 2.0f;
    const float direction[3] = {0.0f, -1.0f, 0.5f};
    map.BuildShadow(direction);
    test.Equal("row 0", Row(map, 0), "0 0 0");
    test.Equal("row 1", Row(map, 1), "0 2 0");
    test.Equal("row 2", Row(map, 2), "0 1.5 0");
    test.Equal("row 3", Row(map, 3), "0 1 0");
    EqualChanged(test, map, 1, 1, 1, 3);
    // The same light again changes nothing.
    map.BuildShadow(direction);
    EqualChanged(test, map, -1, -1, 0, 0);
}

void SunShadowSlanted(Test &test)
{
    // Light along x and half as much along y: the shadow drifts half a row per column, shared between the rows.
    nTSSG::cSunHeightMap map;
    map.Resize(3, 3, 1.0f, 0.0f);
    map.mValues[1 * 3 + 0] = 4.0f;
    const float direction[3] = {-1.0f, -0.5f, 1.0f};
    map.BuildShadow(direction);
    test.Equal("row 0", Row(map, 0), "0 0 0");
    test.Equal("row 1", Row(map, 1), "4 1 0");
    test.Equal("row 2", Row(map, 2), "0 1 0");
}

void SunShadowOff(Test &test)
{
    nTSSG::cSunHeightMap map;
    map.Resize(4, 1, 1.0f, -5.0f);
    map.mValues[0] = 1.0f;
    const float low[3] = {-1.0f, 0.0f, 1.0f}, below[3] = {-1.0f, 0.0f, -0.1f}, overhead[3] = {0.0f, 0.0f, 1.0f};
    map.BuildShadow(low);
    test.Equal("a shadow", Row(map, 0), "1 0 -1 -2");
    map.BuildShadow(below);
    test.Equal("none with the sun below", Row(map, 0), "-5 -5 -5 -5");
    test.Equal("flat", map.mFlat, 1);
    map.BuildShadow(low);
    test.Equal("again", map.mFlat, 0);
    map.BuildShadow(overhead);
    test.Equal("none with the sun overhead", Row(map, 0), "-5 -5 -5 -5");
}

void SunHeightQueries(Test &test)
{
    nTSSG::cSunHeightMap map;
    map.Resize(3, 2, 0.5f, 0.0f);
    map.mHeights = {0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f};
    const float inside[3] = {1.2f, 0.7f, 1.5f}; // the cell (2, 1)
    test.Equal("the shadow above a point", map.HeightAbove(inside), 3.5);
    const float lit[3] = {0.5f, 0.0f, 4.0f}; // the cell (1, 0)
    test.Equal("a point above the shadow", map.HeightAbove(lit), -3.0);

    map.mBlendScale = 2.0f;
    const float a[3] = {1.0f, 0.0f, 0.0f}, b[3] = {0.0f, 0.0f, 1.0f}, none[3] = {0.0f, 0.0f, 0.0f};
    float out[3];
    map.Blend(out, a, b, 0.5f);
    Near3(test, "blend", out, 0.70710678f, 0, 0.70710678f);
    map.Blend(out, a, b, 0.0f);
    Near3(test, "no blend", out, 1, 0, 0, 0);
    map.Blend(out, none, none, 1.0f);
    Near3(test, "no direction", out, 0, 0, 0, 0);
}

using LightingParser = ParserRef<cTSLightingParserState>;

void EqualColour(Test &test, const std::string &what, const float *rgb, float r, float g, float b)
{
    test.Equal(what + " red", rgb[0], r);
    test.Equal(what + " green", rgb[1], g);
    test.Equal(what + " blue", rgb[2], b);
}

void LightingScriptLights(Test &test)
{
    LightingParser parser;
    parser.Run("version 5\n"
               "lightingState noon\n"
               "  light sun (0,3,4) (1,0.5,0.25) 1.5\n"
               "  light simFill2 (0,0,-2) (0.5,0.5,0.5)\n"
               "end\n");
    test.Equal("one state", parser->mStates.size(), 1u);
    if (parser->mStates.size() != 1) return;
    const LightingState &state = parser->mStates[0];
    test.Equal("name", state.mName.mString, "noon");
    const LightingValues &v = state.mValues;
    EqualColour(test, "sun", v.mLights[0].color, 1.0f, 0.5f, 0.25f);
    test.Equal("sun intensity", v.mLights[0].intensity, 1.5f);
    Near3(test, "sun direction, made a unit vector", v.mLights[0].direction, 0.0f, 0.6f, 0.8f);
    test.Equal("intensity when not given", v.mLights[5].intensity, 1.0f);
    Near3(test, "fill direction", v.mLights[5].direction, 0, 0, -1, 0);
    test.Equal("switched on: lights 0 and 5", v.mEnabled.to_ulong(), 0x21ul);
    EqualColour(test, "another light", v.mLights[1].color, 0, 0, 0);
}

void LightingScriptValues(Test &test)
{
    LightingParser parser;
    parser.Run("lightingState all\n"
               "  environment (1,0.5,0) 2\n"
               "  skylight (0.25,0.5,1)\n"
               "  particles (1,1,1) 0.5\n"
               "  fog (0.125,0.25,0.5) 10 50\n"
               "  flatShade (1,0.5,0.25) 2 -sims 3 -objects 4 -indoors 5\n"
               "  unlitRoomColor (0.5,0.25,0) -threshold 0.75\n"
               "  modifiers insideObjects 2 3 4 5\n"
               "  modifiers insidePortals 6 7\n"
               "  diffParam insideFloorAmbient 0.5\n"
               "  diffParam outsideAmbientColor (3,2,1)\n"
               "  lightMap 0x1234abcd -strength 2 -tint (0.5,1,0.25)\n"
               "  control -edith on -optimize off\n"
               "  portalSaturation 0.5\n"
               "  objectLightThreshold 12\n"
               "  transitionTimes 3 7\n"
               "end\n");
    test.Equal("one state", parser->mStates.size(), 1u);
    if (parser->mStates.size() != 1) return;
    const LightingValues &v = parser->mStates[0].mValues;
    EqualColour(test, "environment, scaled", v.mEnvironment, 2, 1, 0);
    EqualColour(test, "skylight", v.mSkylight, 0.25f, 0.5f, 1);
    EqualColour(test, "particles", v.mParticles, 0.5f, 0.5f, 0.5f);
    EqualColour(test, "fog", v.mFogColor, 0.125f, 0.25f, 0.5f);
    test.Equal("fog, second word", v.mFogA, 10.0f);
    test.Equal("fog, third word", v.mFogB, 50.0f);
    EqualColour(test, "flat shade", v.mFlatShade, 2, 1, 0.5f);
    test.Equal("flat shade of sims", v.mFlatShadeSims, 3.0f);
    test.Equal("flat shade of objects", v.mFlatShadeObjects, 4.0f);
    test.Equal("flat shade indoors", v.mFlatShadeIndoors, 5.0f);
    EqualColour(test, "unlit rooms", v.mUnlitRoomColor, 0.5f, 0.25f, 0);
    test.Equal("unlit rooms threshold", v.mUnlitRoomThreshold, 0.75f);
    // The second and third numbers go to the third and second fields.
    test.Equal("modifier a", v.mModifiers[4].a, 2.0f);
    test.Equal("modifier c", v.mModifiers[4].c, 3.0f);
    test.Equal("modifier b", v.mModifiers[4].b, 4.0f);
    test.Equal("modifier d", v.mModifiers[4].d, 5.0f);
    test.Equal("a modifier not given", v.mModifiers[0].b, 1.0f);
    test.Equal("inside floor ambient", v.mDiffusion.insideFloorAmbient, 0.5f);
    EqualColour(test, "outside ambient", v.mDiffusion.outsideAmbientColor, 3, 2, 1);
    test.Equal("a threshold not given", v.mDiffusion.wallThreshold, 0.137f);
    test.Equal("light map", Hex8(v.mLightMap), "1234abcd");
    EqualColour(test, "light map tint", v.mLightMapTint, 1, 2, 0.5f);
    test.Equal("portal saturation", v.mPortalSaturation, 0.5f);
    test.Equal("object threshold", v.mObjectLightThreshold, 12.0f);
    // ORIGINAL-BUG: both transition times are the first number.
    test.Equal("transition in", v.mTransitionA, 3.0f);
    test.Equal("transition out", v.mTransitionB, 3.0f);
    // skylight 7, fog 8, environment 9, particles 10, edith 12
    test.Equal("switched on", v.mEnabled.to_ulong(), 0x1780ul);
}

void LightingScriptStates(Test &test)
{
    LightingParser parser;
    parser.Run("lightingState day\n  portalSaturation 0.5\n  objectLightThreshold 7\nend\n"
               "lightingState dusk : day\n  portalSaturation 0.25\nend\n");
    test.Equal("two states", parser->mStates.size(), 2u);
    LightingState found;
    uint32_t index = 99;
    test.True("dusk is found", parser->FindState("dusk", &found, &index));
    test.Equal("its place", index, 1u);
    test.Equal("its own value", found.mValues.mPortalSaturation, 0.25f);
    test.Equal("its base's value", found.mValues.mObjectLightThreshold, 7.0f);
    test.True("names count case", !parser->FindState("Dusk", &found, &index));
    // A state that is named again keeps its values and its place.
    parser.Run("lightingState day\n  portalSaturation 2\nend\n");
    test.Equal("still two states", parser->mStates.size(), 2u);
    test.True("day is found", parser->FindState("day", &found, &index));
    test.Equal("day's place", index, 0u);
    test.Equal("changed", found.mValues.mPortalSaturation, 2.0f);
    test.Equal("kept", found.mValues.mObjectLightThreshold, 7.0f);

    parser->Reset();
    test.Equal("reset forgets the states", parser->mStates.size(), 0u);
    test.Equal("reset leaves the default room setting", parser->mRoomSettings.size(), 1u);
}

void LightingScriptErrors(Test &test)
{
    // Each script in a parser of its own: an error leaves the parser's blocks open.
    const auto error = [](const char *script) {
        LightingParser parser;
        return ErrorOf([&] { parser.Run(script); });
    };
    test.True("unknown base", Contains(error("lightingState x : nowhere\nend\n"), "'nowhere'"));
    test.True("base without a colon", Contains(error("lightingState x day\nend\n"), "':'"));
    test.True("unknown diffusion parameter", Contains(error("lightingState x\ndiffParam sideways 1\nend\n"), "'sideways'"));
    test.True("the line it is on", Contains(error("lightingState x\n\nfog 1\nend\n"), "script(3)"));
    test.Equal("oldest version", error("version 4\n"), "(no error)");
    test.True("older than that", error("version 3\n") != "(no error)");
    test.Equal("newest version", error("version 10\n"), "(no error)");
    test.True("newer than that", error("version 11\n") != "(no error)");
}

void LightSettingAttributes(Test &test)
{
    using namespace nTSSG::lightsetting;
    ParserRef<> parser;
    nTSSG::cLightSettings settings;
    settings.SetName("lamp");
    const auto parse = [&](const char *key, const char *attribute, const char *value) {
        settings.ParseAttribute(parser.Face(), key, attribute, value);
    };
    parse("bulb", "intensity", "1 + 1.5");
    parse("bulb", "color", "(1,0.5,0.25)");
    parse("bulb", "diffusionSourceMin", "(2,3)");
    parse("bulb", "diffusionSourceIsDirectional", "true");
    const auto &light = settings.FindLightValues("bulb");
    test.Equal("two light values", light.size(), 2u);
    if (light.size() != 2) return;
    test.Equal("intensity id", light[0].id, kIntensity);
    test.Equal("intensity", light[0].number, 2.5f);
    test.Equal("colour id", light[1].id, kColor);
    EqualColour(test, "colour", light[1].vector3, 1, 0.5f, 0.25f);
    const auto &diffusion = settings.FindDiffusionValues("bulb");
    test.Equal("two diffusion values", diffusion.size(), 2u);
    if (diffusion.size() != 2) return;
    test.Equal("source corner x", diffusion[0].range[0], 2.0f);
    test.Equal("source corner y", diffusion[0].range[1], 3.0f);
    test.Equal("directional", diffusion[1].flag, 1);
    test.Equal("no values under another key", settings.FindLightValues("shade").size(), 0u);
    test.Equal("keys do not count case", settings.FindLightValues("BULB").size(), 2u);

    // The object's own values ("name:key") come before the common ones.
    parse("lamp:bulb", "intensity", "9");
    test.Equal("own values", settings.FindLightValues("bulb").size(), 1u);
    test.Equal("own intensity", settings.FindLightValues("bulb")[0].number, 9.0f);
    settings.SetName("other");
    test.Equal("another object's", settings.FindLightValues("bulb").size(), 2u);

    settings.CopySettings("bulb", "spot");
    test.Equal("copied light values", settings.FindLightValues("spot").size(), 2u);
    test.Equal("copied diffusion values", settings.FindDiffusionValues("spot").size(), 2u);
    test.True("an unknown attribute is refused", ErrorOf([&] { parse("bulb", "sparkle", "1"); }) != "(no error)");
    settings.Clear();
    test.Equal("cleared", settings.FindLightValues("bulb").size(), 0u);
}

void VertexFormats(Test &test)
{
    constexpr uint32_t kPosition = 0x5b830781, kNormal = 0x3b83078b, kTexture = 0xbb8307ab, kColour = 0xdb830795;
    nGZGraphic4::cVertexFormatsManager manager;
    nGZGraphic4::cIVertexFormat *format = nullptr, *same = nullptr, *other = nullptr;
    manager.BeginFormat();
    test.True("building", manager.IsBuilding());
    manager.AddElement(0, 1, kTexture, 0); // two floats
    manager.AddElement(0, 2, kNormal, 0);  // three floats
    manager.AddElement(0, 2, kPosition, 0);
    manager.AddElement(1, 5, kColour, 0); // a packed colour in a second stream
    manager.EndFormat(&format);
    test.True("built", format != nullptr && !manager.IsBuilding());
    if (!format) return;
    test.Equal("streams", format->GetStreamCount(), 2u);
    test.Equal("elements", format->GetTotalElementCount(), 4u);
    test.Equal("stream 0 bytes", format->GetStreamSize(0), 32u);
    test.Equal("stream 1 bytes", format->GetStreamSize(1), 4u);
    // The elements are put in the standard order: position, normal, texture coordinates.
    test.Equal("position offset", format->GetOffset(0, kPosition, 0), 0u);
    test.Equal("normal offset", format->GetOffset(0, kNormal, 0), 12u);
    test.Equal("texture offset", format->GetOffsetAny(kTexture, 0), 24u);
    test.Equal("highest texture index", format->GetMaxIndex(kTexture), 0);
    test.Equal("no such usage", format->GetMaxIndex(0x1234), -1);
    nGZGraphic4::cVertexElement element;
    test.Equal("an element that is missing", format->FindElementAny(&element, kTexture, 1)->type, 6u);
    test.Equal("an element in the second stream", format->FindElementAny(&element, kColour, 0)->stream, 1);
    cRZString text;
    format->Describe(&text);
    test.Equal("description", text.mString, "id:1{0 pos0:3f norm0:3f tc0:2f}{1 col0:argb}");

    // The same elements in another order give the same format.
    manager.BeginFormat();
    manager.AddElement(1, 5, kColour, 0);
    manager.AddElement(0, 2, kPosition, 0);
    manager.AddElement(0, 1, kTexture, 0);
    manager.AddElement(0, 2, kNormal, 0);
    manager.EndFormat(&same);
    test.True("shared", same == format);
    manager.BeginFormat();
    manager.AddElement(0, 2, kPosition, 0);
    manager.EndFormat(&other);
    test.True("a new one", other != format);
    test.Equal("its id", other->GetId(), 2u);
    test.Equal("formats, the empty one counted", manager.GetFormatCount(), 3u);
    for (nGZGraphic4::cIVertexFormat *f : {format, same, other}) f->Release();
}

void MaterialNames(Test &test)
{
    const auto parts = [](const char *name) {
        nTSSG::MaterialNameLocal local(name);
        std::string text = local->IsValid() ? "" : "invalid ";
        for (uint32_t i = 0; i < nTSSG::cMaterialNameParts::kPartCount; ++i) text += "[" + local->Part(i)->mString + "]";
        return text;
    };
    test.Equal("four parts", parts("wood_red_face_left"), "[wood][red][face][left]");
    test.Equal("three parts", parts("wood_red_face"), "[wood][red][face][]");
    test.Equal("two parts: base and kind", parts("wood_face"), "[wood][][face][]");
    test.Equal("one part is no name", parts("wood"), "invalid [][][][]");
    test.Equal("nothing", parts(""), "invalid [][][][]");

    nTSSG::MaterialNameLocal name("wood_red_face_left");
    const auto joined = [&] {
        nTSSG::StringLocal text([&](cRZString *raw) { name->Join(raw); }, 0);
        return std::string(text->mString);
    };
    test.Equal("joined", joined(), "wood_red_face_left");
    test.True("the qualifier may go", name->SetPart(1, nullptr));
    test.Equal("without the qualifier", joined(), "wood_face_left");
    test.True("the base may not be emptied", name->SetPart(0, "") && name->Part(0)->mString == "wood");
    test.True("no fifth part", !name->SetPart(4, "x"));
}

} // namespace

Area LightingTests()
{
    return {"lighting and render descriptions",
            {{"sun shadow along x", SunShadowAlongX},
             {"sun shadow along y", SunShadowAlongY},
             {"sun shadow at a slant", SunShadowSlanted},
             {"no sun shadow", SunShadowOff},
             {"sun height queries", SunHeightQueries},
             {"lighting script: lights", LightingScriptLights},
             {"lighting script: values", LightingScriptValues},
             {"lighting script: states", LightingScriptStates},
             {"lighting script: errors", LightingScriptErrors},
             {"light settings", LightSettingAttributes},
             {"vertex formats", VertexFormats},
             {"material names", MaterialNames}}};
}

} // namespace golden
