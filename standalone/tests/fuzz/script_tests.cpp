// UI scripts that are badly formed, loaded as the game loads them (LoadUIScript) into golden_ui's runtime (which main starts).
#include "fuzz.h"

#include "tests/ui/runtime.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"

namespace golden {
namespace {

using namespace fuzz;

constexpr char kSound[] = "<LEGACY clsid=GZWin iid=IGZWin id=0x100 area=(10,20,310,220) caption=\"Panel\" >\n"
                          "<CHILDREN>\n"
                          "   <LEGACY clsid=GZWin iid=IGZWin id=0x101 area=(5,5,105,55) >\n"
                          "</CHILDREN>\n";

const std::vector<std::string> &Texts()
{
    static const std::vector<std::string> texts = {
        kSound,
        "",
        "<",
        "<LEGACY",
        "<LEGACY clsid=GZWin caption=\"unterminated",
        "<LEGACY clsid=GZWin area=(1,2",
        "<LEGACY clsid=NoSuchClass iid=NoSuchIid id=1 >",
        "<LEGACY clsid=GZWin iid=IGZWin id=0xffffffffffffffff area=(99999999999,-99999999999,0,0) >",
        "<CHILDREN></CHILDREN></CHILDREN></CHILDREN>",
        "</CHILDREN>\n<LEGACY clsid=GZWin iid=IGZWin id=2 >",
        "<LEGACY clsid=GZWin iid=IGZWin id=3 >\n<CHILDREN>\n<CHILDREN>\n<CHILDREN>",
        std::string("<LEGACY \0 clsid=GZWin >", 23),
        "<LEGACY clsid=GZWin iid=IGZWin id=4 caption=\"" + std::string(5000, 'c') + "\" >",
    };
    return texts;
}

constexpr uint32_t kDeepInstance = 90, kNoiseFirst = 100, kNoiseCount = 40, kCutFirst = 200;

std::string Deep()
{
    std::string text;
    for (int i = 0; i < 60; ++i) text += "<LEGACY clsid=GZWin iid=IGZWin id=7 area=(0,0,9,9) >\n<CHILDREN>\n";
    return text;
}

// Whether a script loads; its windows go with it.
bool Load(uint32_t instance)
{
    cIGZScriptableControlSet *set = nullptr;
    const bool loaded = LoadUIScript(instance, nullptr, nullptr, &set, false);
    if (set) {
        set->SetOwnsWindows(true);
        set->Release();
        ui::Windows().FlushDeferredDestroys();
    }
    return loaded;
}

void BrokenScripts(Test &t)
{
    t.True("a sound script loads", Load(1));
    for (uint32_t i = 1; i < Texts().size(); ++i) {
        Load(i + 1);
        t.Equal("no window stays after script " + std::to_string(i + 1), ui::CleanUp(), 0);
    }
    Load(kDeepInstance);
    t.Equal("no window stays after a deep one", ui::CleanUp(), 0);
    t.True("the sound script still loads", Load(1));
}

void DamagedScripts(Test &t)
{
    for (uint32_t length = 0; length < sizeof kSound - 1; ++length) Load(kCutFirst + length);
    t.Equal("no window stays after every cut", ui::CleanUp(), 0);
    for (uint32_t i = 0; i < kNoiseCount; ++i) Load(kNoiseFirst + i);
    t.Equal("nor after damaged copies", ui::CleanUp(), 0);
    t.True("the sound script still loads", Load(1));
}

} // namespace

const std::vector<ui::Script> &ui::Scripts()
{
    static std::vector<std::pair<uint32_t, std::string>> texts;
    static const std::vector<ui::Script> scripts = [] {
        for (uint32_t i = 0; i < Texts().size(); ++i) texts.emplace_back(i + 1, Texts()[i]);
        texts.emplace_back(kDeepInstance, Deep());
        Random random(41);
        for (uint32_t i = 0; i < kNoiseCount; ++i) {
            const Bytes damaged = random.Damage(BytesOf(kSound), 5);
            texts.emplace_back(kNoiseFirst + i, std::string(damaged.begin(), damaged.end()));
        }
        for (uint32_t length = 0; length < sizeof kSound - 1; ++length)
            texts.emplace_back(kCutFirst + length, std::string(kSound, length));
        std::vector<ui::Script> all;
        for (const auto &[instance, text] : texts) all.push_back({instance, text.c_str()});
        return all;
    }();
    return scripts;
}

Area ScriptFuzz()
{
    return {"UI scripts", {{"broken scripts", BrokenScripts}, {"cut and damaged scripts", DamagedScripts}}};
}

} // namespace golden
