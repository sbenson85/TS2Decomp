// UI scripts: a script of ours loaded through the script service (LoadUIScript), the windows it makes, and those windows
// written as a script again (WriteLegacyScript).
#include "runtime.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyScriptWriter.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZWinBtn.h"
#include "ui/cIGZWinListBox.h"
#include "ui/cIGZWinSlider.h"
#include "ui/cIGZWinTextEdit.h"

namespace golden {

using namespace ui;

namespace {

constexpr uint32_t kPanelScript = 1, kControlsScript = 2, kEmptyScript = 3;

constexpr char kPanel[] = R"(<LEGACY clsid=GZWin iid=IGZWin id=0x100 area=(10,20,310,220) fillcolor=(1,2,3) caption="Panel" >
<CHILDREN>
   <LEGACY clsid=GZWin iid=IGZWin id=0x101 area=(5,5,105,55) caption="First &amp; last" winflag_visible=no >
   <LEGACY clsid=GZWin iid=IGZWin id=0x102 area=(5,60,105,110) winflag_enabled=no winflag_ignoremouse=yes >
   <CHILDREN>
      <LEGACY clsid=GZWin iid=IGZWin id=0x103 area=(1,2,3,4) wparam="0x3000001,uint32,77" >
   </CHILDREN>
</CHILDREN>
)";

constexpr char kControls[] = R"(<LEGACY clsid=GZWin iid=IGZWin id=0x200 area=(0,0,400,400) >
<CHILDREN>
   <LEGACY clsid=GZWinBtn iid=IGZWinBtn id=0x201 area=(0,0,60,20) caption="Go" style=standard toggle=yes >
   <LEGACY clsid=GZWinSlider iid=IGZWinSlider id=0x202 area=(0,30,200,50) direction=horizontal minmaxvalue=(5,25) initvalue=15 >
   <LEGACY clsid=GZWinTextEdit iid=IGZWinTextEdit id=0x203 area=(0,60,200,100) singleline=yes maxtext=5 caption="Edited" >
   <LEGACY clsid=GZWinListBox iid=IGZWinListBox id=0x204 area=(0,110,200,200) listelement="two" listelement="one" initselection=1 >
</CHILDREN>
)";

// A loaded script, whose windows go with it.
class Loaded {
public:
    explicit Loaded(uint32_t instance) { mLoaded = LoadUIScript(instance, nullptr, nullptr, &mSet, false); }
    ~Loaded()
    {
        if (!mSet) return;
        mSet->SetOwnsWindows(true);
        mSet->Release();
        Windows().FlushDeferredDestroys();
    }
    Loaded(const Loaded &) = delete;
    Loaded &operator=(const Loaded &) = delete;

    bool Ok() const { return mLoaded && mSet; }
    uint32_t Count() const { return mSet ? mSet->GetCount() : 0; }
    cIGZWin *Window(uint32_t id) const { return mSet ? Win(mSet->FindWindowById(id)) : nullptr; }
    // The control's own interface, not counted: the window keeps it.
    template <class Face> Face *As(uint32_t id, uint32_t iid) const
    {
        void *face = nullptr;
        cIGZWin *const window = Window(id);
        if (!window || !window->QueryInterface(iid, &face)) return nullptr;
        window->Release();
        return static_cast<Face *>(face);
    }

private:
    cIGZScriptableControlSet *mSet = nullptr;
    bool mLoaded = false;
};

void WindowsOfAScript(Test &t)
{
    const Loaded script(kPanelScript);
    if (!script.Ok()) return t.Fail("the script is not loaded");
    t.Equal("controls", script.Count(), 4u);
    cIGZWin *const panel = script.Window(0x100);
    cIGZWin *const hidden = script.Window(0x101);
    cIGZWin *const disabled = script.Window(0x102);
    cIGZWin *const inner = script.Window(0x103);
    if (!panel || !hidden || !disabled || !inner) return t.Fail("a window is missing");
    t.True("under the root window", panel->GetParent() == Arg(&Root()));
    t.Equal("area", AreaOf(panel), "10,20 300x200");
    t.Equal("caption", Text(*panel->GetCaption()), "Panel");
    t.Equal("nested twice", IdOf(inner->GetParent()), std::to_string(0x102));
    t.Equal("on the screen", ScreenAreaOf(inner), "16,82 2x2");
    t.Equal("entities in a caption", Text(*hidden->GetCaption()), "First & last");
    t.Equal("hidden", hidden->IsVisible(), false);
    t.True("not disabled", hidden->IsEnabled());
    t.Equal("disabled", disabled->IsEnabled(), false);
    t.True("passed over by the mouse", disabled->IsFlagSet(cGZWin::kFlagIgnoresMouse));
}

void ControlsOfAScript(Test &t)
{
    const Loaded script(kControlsScript);
    if (!script.Ok()) return t.Fail("the script is not loaded");
    auto *const button = script.As<cIGZWinBtn>(0x201, cIGZWinBtn::kIID);
    auto *const slider = script.As<cIGZWinSlider>(0x202, cIGZWinSlider::kIID);
    auto *const edit = script.As<cIGZWinTextEdit>(0x203, cIGZWinTextEdit::kIID);
    auto *const list = script.As<cIGZWinListBox>(0x204, cIGZWinListBox::kIID);
    if (!button || !slider || !edit || !list) return t.Fail("a control is missing");
    t.True("the button is on", button->IsOn()); // what the attribute "toggle" says
    t.Equal("the button's caption", Text(*button->GetButtonCaption()), "Go");
    t.Equal("the slider's range", slider->GetMin() * 100 + slider->GetMax(), 525);
    t.Equal("the slider's value", slider->GetValue(), 15);
    cRZString text;
    t.Equal("the editor's limit", edit->GetMaxText(), 5);
    t.True("a single line", edit->IsEditFlagSet(0x200));
    t.Equal("list elements", list->GetElementCount(), 2);
    t.Equal("the second is selected", list->GetInitialSelection(), 1);
    list->GetElement(1, &text, nullptr);
    t.Equal("its text", Text(text), "one");
}

std::string Written(cIGZWin *window)
{
    cRZString text;
    WriteLegacyScript(Arg(window), &text);
    return Text(text);
}

void WrittenAgain(Test &t)
{
    const Loaded script(kPanelScript);
    cIGZWin *const hidden = script.Window(0x101);
    cIGZWin *const inner = script.Window(0x103);
    if (!hidden || !inner) return t.Fail("a window is missing");
    const std::string text = Written(hidden);
    const auto has = [&](const char *attribute) { return text.find(attribute) != std::string::npos; };
    t.Equal("starts with its class", text.substr(0, 33), "<LEGACY clsid=GZWin iid=IGZWin id");
    t.True("id", has(" id=0x00000101 "));
    t.True("area", has(" area=(5,5,105,55) "));
    t.True("caption with entities", has(" caption=\"First &amp; last\" "));
    t.True("hidden", has(" winflag_visible=no "));
    t.True("enabled", has(" winflag_enabled=yes "));
    t.True("its own property", Written(inner).find("wparam=\"0x03000001,uint32,") != std::string::npos);
}

void ScriptsThatMakeNothing(Test &t)
{
    {
        const Loaded script(kEmptyScript);
        t.Equal("an empty script has no controls", script.Count(), 0u);
    }
    const Loaded missing(99);
    t.Equal("no such script", missing.Ok(), false);
    t.Equal("no windows", ChildIds(Root()), "");
}

} // namespace

const std::vector<Script> &ui::Scripts()
{
    static const std::vector<Script> scripts = {
        {kPanelScript, kPanel}, {kControlsScript, kControls}, {kEmptyScript, "# nothing\n"}};
    return scripts;
}

Area ScriptTests()
{
    return {"UI scripts",
            {{"windows of a script", WindowsOfAScript},
             {"controls of a script", ControlsOfAScript},
             {"written as a script again", WrittenAgain},
             {"scripts that make nothing", ScriptsThatMakeNothing}}};
}

} // namespace golden
