#pragma once
// The fakes of the live mode's job panel (tests/ui_winproc_panel_job_fx.h): windows and controls that keep their area and
// visibility, bars and buffers as the COM makes them, a Sim with a career, a school and a major, and the UI's facts about
// that major. Results of one byte or one word come with something in the rest of eax.
//
// fakes: cITSPerson, cITSObject, cITSObjectSelector, cITSWinProcFillBar, cITSWinProcStepFillBar, cITSWinAnimatedBMP,
// fakes: cIGZBuffer, cITSUICollegeMajorInfo, cIGZMessage2Standard
#include "ui_live_panel_fx.h"

#include "gz/cIGZBuffer.h"
#include "ui/cITSWinAnimatedBMP.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace jobfx {
using namespace livefx;

inline std::string S(uint32_t v) { return N(static_cast<int32_t>(v)); }
inline std::string B(uint32_t answer) { return (answer & 0xff) != 0 ? "true" : "false"; } // a bool result: only al counts
inline uint32_t Al(bool answer) { return 0xabcdef00u | (answer ? 1u : 0u); }
inline uint32_t Ax(int16_t answer) { return 0x5a5a0000u | static_cast<uint16_t>(answer); }
inline std::string RectText(uint32_t rect)
{
    if (!rect) return "null";
    int32_t r[4];
    std::memcpy(r, reinterpret_cast<const void *>(rect), sizeof r);
    return "[" + N(r[0]) + "," + N(r[1]) + "," + N(r[2]) + "," + N(r[3]) + "]";
}
inline uint32_t HandText(uint32_t out, const std::string &text)
{
    reinterpret_cast<cIGZString *>(out)->Copy(cRZString(text));
    return 1;
}

// ---- windows ---------------------------------------------------------------------------------------------------------

struct Area {
    int32_t rect[4];
};

// The slots the panel uses that World's windows lack. They keep what is set.
inline void Equip(Win &window)
{
    const auto area = std::make_shared<Area>();
    const auto log = [&window](const std::string &what) { return Log(window.name + "." + what), 0u; };
    KeepsVisibility(window);
    window.On<85, 0>([&window, log](const uint32_t *) { return window.flags &= ~1u, log("Hide"); });
    window.On<56, 0>([&window, area](const uint32_t *) {
        *area = {{window.left, window.top, window.left + window.width, window.top + window.height}};
        return U(area->rect);
    });
    window.On<60, 1>([&window, log](const uint32_t *a) {
        window.width = static_cast<int32_t>(a[0]);
        return log("SetWidth(" + S(a[0]) + ")");
    });
    window.On<62, 2>([&window, log](const uint32_t *a) {
        window.width = static_cast<int32_t>(a[0]);
        window.height = static_cast<int32_t>(a[1]);
        return log("SetSize(" + S(a[0]) + "," + S(a[1]) + ")");
    });
    window.On<63, 1>([&window, log](const uint32_t *a) {
        int32_t r[4];
        std::memcpy(r, reinterpret_cast<const void *>(a[0]), sizeof r); // it may be the window's own
        window.left = r[0], window.top = r[1], window.width = r[2] - r[0], window.height = r[3] - r[1];
        return log("SetAreaRect(" + RectText(U(r)) + ")");
    });
    window.On<99, 1>([log](const uint32_t *a) { return log("SetUserData(" + NameOf(a[0]) + ")"); });
    window.On<104, 0>([log](const uint32_t *) { return log("SetNeedsRedraw"); });
}

struct PlainWin : Win {
    PlainWin(const std::string &label, uint32_t windowId) : Win(label, windowId)
    {
        Equip(*this);
        gen.On<3, 0>([this](const uint32_t *) { return U(this); });
    }
};

// Writes the font's id; false, with nothing written, for none.
inline uint32_t HandFont(uint32_t font, uint32_t out)
{
    if (font) std::memcpy(reinterpret_cast<void *>(out), &font, sizeof font);
    return Al(font != 0);
}

struct PanelButton : Button {
    uint32_t font = 0x5005;
    bool wraps = false;
    PanelButton(const std::string &label, uint32_t id) : Button(label, id)
    {
        Equip(window);
        On<4, 1>([this](const uint32_t *a) { return Al(a[0] == 0x40 && wraps); });
        On<12, 3>([this](const uint32_t *a) {
            return Log(name + ".SetImage(" + S(a[0]) + "," + NameOf(a[1]) + "," + RectText(a[2]) + ")"), 1u;
        });
        On<21, 1>([this](const uint32_t *a) { return HandFont(font, a[0]); });
        On<33, 0>([this](const uint32_t *) {
            window.width = 12 + static_cast<int32_t>(window.id % 7);
            window.height = 9;
            return Log(name + ".SizeToFit"), 1u;
        });
        On<49, 1>([this](const uint32_t *a) { return Log(name + ".SetCaption(" + Text(a[0]) + ")"), 1u; });
    }
};

struct PanelText : TextControl {
    uint32_t font = 0x5006;
    bool wraps = false;
    PanelText(const std::string &label, uint32_t id) : TextControl(label, id)
    {
        Equip(window);
        bottomAfterSizing = 50;
        On<6, 1>([this](const uint32_t *a) { return Al(a[0] == 2 && wraps); });
        On<20, 1>([this](const uint32_t *a) { return HandFont(font, a[0]); });
    }
};

struct PanelBitmap : Bitmap {
    PanelBitmap(const std::string &label, uint32_t id) : Bitmap(label, id) { Equip(window); }
};

// The window that plays while the semester changes.
struct Animation : Control {
    Animation(const std::string &label, uint32_t id) : Control(label, id, cITSWinAnimatedBMP::kIid)
    {
        Equip(window);
        On<16, 0>([this](const uint32_t *) { return Log(name + ".Start"), 0u; });
        On<17, 0>([this](const uint32_t *) { return Log(name + ".Stop"), 0u; });
    }
};

// ---- bars and buffers ------------------------------------------------------------------------------------------------

// A fill bar as the COM makes it: both of its interfaces are slots of one face.
struct FillBar : Obj {
    Obj proc;
    Win *host = nullptr;
    int32_t value = 0, most = 100, step = 1;
    bool changed = false;
    Obj *image = nullptr;
    explicit FillBar(const std::string &label) : Obj(label), proc(label + ".proc")
    {
        proc.On<6, 2>([this](const uint32_t *a) { return host = reinterpret_cast<Win *>(a[0]), 1u; });
        proc.On<7, 2>([](const uint32_t *) { return 1u; });
        On<3, 0>([this](const uint32_t *) { return U(&proc); });
        Note<4>("SetOrientation");
        Note<5>("SetStyle");
        Note<6>("SetMin");
        On<7, 1>([this](const uint32_t *a) {
            most = static_cast<int32_t>(a[0]);
            return Log(name + ".SetMax(" + N(most) + ")"), 0u;
        });
        On<8, 3>([this](const uint32_t *a) {
            value = static_cast<int32_t>(a[0]);
            return Log(name + ".SetValue(" + N(value) + "," + B(a[1]) + "," + B(a[2]) + ")"), 0u;
        });
        On<11, 1>([this](const uint32_t *a) {
            changed = (a[0] & 0xff) != 0;
            return Log(name + ".SetChanged(" + B(a[0]) + ")"), 0u;
        });
        On<12, 1>([this](const uint32_t *a) { return Log(name + ".SetEditable(" + B(a[0]) + ")"), 0u; });
        On<14, 1>([this](const uint32_t *a) { return Log(name + ".SetHostWindow(" + NameOf(a[0]) + ")"), 0u; });
        Get<15>(value);
        Get<17>(most);
        On<22, 0>([this](const uint32_t *) { return Al(changed); });
        On<24, 0>([this](const uint32_t *) { return U(host); });
        On<25, 1>([this](const uint32_t *a) {
            step = static_cast<int32_t>(a[0]);
            return Log(name + ".SetStep(" + N(step) + ")"), 0u;
        });
        Get<26>(step);
        GetObj<29>(image);
        On<30, 1>([this](const uint32_t *a) { return Log(name + ".SetImage(" + NameOf(a[0]) + ")"), 1u; });
    }
    template <int Slot> void Note(const char *what)
    {
        On<Slot, 1>([this, what](const uint32_t *a) { return Log(name + "." + what + "(" + S(a[0]) + ")"), 0u; });
    }
};

struct Canvas : Buffer {
    int32_t bounds[4];
    bool starts = true, locks = true;
    Canvas(const std::string &label, uint32_t w, uint32_t h)
        : Buffer(label, w, h), bounds{0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h)}
    {
        On<3, 4>([this](const uint32_t *a) {
            width = a[0], height = a[1];
            bounds[2] = static_cast<int32_t>(width), bounds[3] = static_cast<int32_t>(height);
            Log(name + ".Init(" + S(a[0]) + "," + S(a[1]) + "," + S(a[2]) + "," + S(a[3]) + ")");
            return Al(starts);
        });
        On<6, 1>([this](const uint32_t *a) { return Log(name + ".Lock(" + X(a[0]) + ")"), Al(locks); });
        On<7, 1>([this](const uint32_t *a) { return Log(name + ".Unlock(" + X(a[0]) + ")"), 1u; });
        On<12, 0>([this](const uint32_t *) { return U(bounds); });
        On<15, 1>([](const uint32_t *a) {
            const cGZColorType colors(8, 32);
            std::memcpy(reinterpret_cast<void *>(a[0]), &colors, sizeof colors);
            return a[0];
        });
        On<18, 2>([this](const uint32_t *a) {
            return Log(name + ".Fill(" + X(a[0]) + "," + RectText(a[1]) + ")"), 1u;
        });
        On<29, 4>([this](const uint32_t *a) {
            Log(name + ".Blt(" + NameOf(a[0]) + "," + RectText(a[1]) + "," + RectText(a[2]) + "," + RectText(a[3]) + ")");
            return 1u;
        });
    }
};

// ---- the Sim ---------------------------------------------------------------------------------------------------------

// An object with a guid: the career, the school, the major.
struct Info : Obj {
    uint32_t guid;
    Info(const std::string &label, uint32_t itsGuid) : Obj(label), guid(itsGuid) { Get<28>(guid); }
};

enum class Age : int16_t { kBaby = 0, kToddler = 1, kChild = 2, kTeen = 3, kAdult = 9, kElder = 51, kYoungAdult = 64 };

struct Sim : Obj {
    Obj object;
    Info career, school, major, formerJob;
    Obj *careerObj = &career, *schoolObj = &school, *majorObj = &major, *formerObj = nullptr;
    uint16_t data[256] = {};
    uint32_t objectId = 40;
    Age age = Age::kAdult;
    bool human = true;
    std::string careerName = "Medicine", schoolName = "School", schoolText = "Oak School", majorName = "Art",
                majorTask = "write a paper", title = "Nurse", titleText = "gives shots", formerText = "was a Nurse";
    // The career.
    int16_t level = 3, topLevel = 10, workStart = 9, workHours = 6, workDays = 0x3e, performance = 35, timeOff = 250,
            friendsNeeded = 5;
    int32_t salary = 0x5a5a0000 + 520; // only the low half counts
    // The school.
    int16_t schoolStart = 8, schoolHours = 7, schoolDays = 0x3e, grade = 9;
    // The studies.
    uint16_t studyFlags = 0;
    int16_t year = 2, honours = 0, gradePoints = 33, examStart = 10, examEnd = 13, finalGrade = 11, currentGrade = 8,
            passing = 500, semesters = 8, semester = 3, mostPerformance = 1000, classPerformance = 300;
    bool hasGradePoints = true;
    int16_t needs[16] = {}; // points by the low digit of the constant, 4 to 11; the major wants 100 more

    explicit Sim(const std::string &label)
        : Obj(label), object(label + ".object"), career(label + ".career", 0x1111), school(label + ".school", 0x2222),
          major(label + ".major", 0x3333), formerJob(label + ".formerJob", 0x4444)
    {
        faces[0x5a69d3d5] = this;
        for (int16_t i = 4; i < 12; ++i) needs[i] = static_cast<int16_t>(i * 100 - 300);
        AddLife();
        AddCareer();
        AddSchool();
        AddStudies();
    }
    void AddLife()
    {
        On<8, 0>([this](const uint32_t *) { return U(&object); });
        object.On<47, 0>([this](const uint32_t *) { return 0x5a5a0000u | (objectId & 0xffff); });
        On<10, 2>([this](const uint32_t *a) {
            if (a[0] >= 256 || (a[1] & 0xff) != 1) std::abort();
            return Ax(a[0] == 0x3a ? static_cast<int16_t>(age) : static_cast<int16_t>(data[a[0]]));
        });
        On<11, 3>([this](const uint32_t *a) {
            if (a[0] >= 256) std::abort();
            data[a[0]] = static_cast<uint16_t>(a[1]);
            return Log(name + ".SetPersonData(" + X(a[0]) + "," + N(static_cast<int16_t>(a[1])) + "," + S(a[2]) + ")"), 0u;
        });
        On<38, 0>([this](const uint32_t *) { return Al(human); });
        On<44, 0>([this](const uint32_t *) { return Al(age == Age::kAdult || age == Age::kYoungAdult); });
        IsAge<40>(Age::kToddler);
        IsAge<41>(Age::kChild);
        IsAge<42>(Age::kTeen);
        IsAge<43>(Age::kYoungAdult);
        IsAge<45>(Age::kElder);
    }
    void AddCareer()
    {
        On<29, 0>([this](const uint32_t *) { return Al(careerObj != nullptr); });
        On<62, 1>([this](const uint32_t *a) { return Ax(needs[a[0] & 15]); });
        Word<63>(friendsNeeded);
        Word<66>(level);
        Word<67>(topLevel);
        GetObj<68>(careerObj);
        On<69, 0>([this](const uint32_t *) { return U(title.c_str()); });
        On<70, 0>([this](const uint32_t *) { return U(titleText.c_str()); });
        Writes<71>(careerName);
        Word<72>(workHours);
        Word<73>(workStart);
        Word<74>(performance);
        Get<75>(salary);
        Word<76>(timeOff);
        Word<77>(workDays);
        GetObj<80>(formerObj);
        On<81, 0>([this](const uint32_t *) { return U(formerText.c_str()); });
    }
    void AddSchool()
    {
        Word<82>(schoolDays);
        Word<83>(grade);
        Word<84>(schoolHours);
        Word<85>(schoolStart);
        GetObj<86>(schoolObj);
        Writes<87>(schoolText);
        Writes<89>(schoolName);
    }
    void AddStudies()
    {
        Writes<90>(majorTask);
        Word<92>(examStart);
        Word<93>(examEnd);
        Word<94>(year);
        Writes<96>(majorName);
        GetObj<98>(majorObj);
        On<99, 4>([this](const uint32_t *a) {
            float scale[3];
            std::memcpy(scale, a, sizeof scale);
            char text[96];
            std::snprintf(text, sizeof text, ".InterpolatePersonData53(%g,%g,%g)", scale[0], scale[1], scale[2]);
            Log(name + text);
            std::memcpy(reinterpret_cast<void *>(a[3]), &gradePoints, sizeof gradePoints);
            return Al(hasGradePoints);
        });
        Word<100>(currentGrade);
        Word<101>(classPerformance);
        Word<102>(semesters);
        Word<103>(semester);
        Word<104>(mostPerformance);
        On<105, 1>([this](const uint32_t *a) { return Ax(static_cast<int16_t>(needs[a[0] & 15] + 100)); });
        On<106, 0>([this](const uint32_t *) { return Ax(static_cast<int16_t>(studyFlags)); });
        Word<110>(honours);
        Word<111>(finalGrade);
        Word<112>(passing);
    }
    template <int Slot> void Word(int16_t &word)
    {
        On<Slot, 0>([&word](const uint32_t *) { return Ax(word); });
    }
    template <int Slot> void IsAge(Age which)
    {
        On<Slot, 0>([this, which](const uint32_t *) { return Al(age == which); });
    }
    template <int Slot> void Writes(std::string &text)
    {
        On<Slot, 1>([&text](const uint32_t *a) { return HandText(a[0], text); });
    }
    void Watch(World &world) const
    {
        const Obj *const parts[] = {this, &object, &career, &school, &major, &formerJob};
        for (const Obj *part : parts) world.watched.push_back(part);
    }
};

// A message of the game's (cIGZMessage2Standard).
struct GameMessage : Obj {
    uint32_t type, data1;
    bool hasData1 = true;
    GameMessage(uint32_t itsType, uint32_t itsData1) : Obj("message"), type(itsType), data1(itsData1)
    {
        faces[0x65297976] = this;
        Get<4>(type);
        On<8, 0>([this](const uint32_t *) { return Al(hasData1); });
        Get<9>(data1);
    }
};

// What the UI knows about the selected Sim's major.
struct MajorInfo : Obj {
    cRZString title{"Art History"}, description{"All about pictures"};
    std::vector<std::string> courses{"Painting", "Drawing", "Seeing", "Looking", "Staring", "Blinking"};
    std::vector<uint32_t> skills{1, 0x40};
    MajorInfo() : Obj("majorInfo")
    {
        On<7, 0>([this](const uint32_t *) { return U(static_cast<cIGZString *>(&title)); });
        On<8, 0>([this](const uint32_t *) { return U(static_cast<cIGZString *>(&description)); });
        On<10, 3>([this](const uint32_t *a) {
            if (a[0] >= courses.size()) return Al(false);
            const uint32_t key[4] = {0x856ddbac, 0x499db772, 0x100 + a[0], 0};
            std::memcpy(reinterpret_cast<void *>(a[2]), key, sizeof key);
            return HandText(a[1], courses[a[0]]);
        });
        On<12, 2>([this](const uint32_t *a) {
            if (a[0] >= skills.size()) return Al(false);
            std::memcpy(reinterpret_cast<void *>(a[1]), &skills[a[0]], sizeof(uint32_t));
            return Al(true);
        });
    }
};

} // namespace jobfx
