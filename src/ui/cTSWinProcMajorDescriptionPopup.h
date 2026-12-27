#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cITSUICollegeMajorInfo;

// cITSWinProcMajorDescriptionPopup (iid 0x6ea9d920): the +0x90 face, by which the popup is known.
class cITSWinProcMajorDescriptionPopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6ea9d920;

    virtual cITSWinProcPopup *AsPopup() = 0; // slot 3, folded 0x5d723b (never hooked)
};

// cTSWinProcMajorDescriptionPopup (0x98 bytes; RVAs 1.18.0.187): the popup of the live mode's job panel that tells about
// the major of the selected student: its name and description, its courses and the skills it wants.
//   +0x00 cTSWinProcPopup (the game's vtable 0xde5ea4, 30 slots)
//   +0x08 cITSWinProcPopup (0xde5f20, 21 slots)
//   +0x90 cITSWinProcMajorDescriptionPopup (0xde5f78, 4 slots)
class cTSWinProcMajorDescriptionPopup : public cTSWinProcPopup, public cITSWinProcMajorDescriptionPopup {
public:
    static constexpr uint32_t kSize = 0x98;
    static constexpr uint32_t kDefaultScriptInstance = 0x4906502f;
    static constexpr uint32_t kOriginalVTable = 0xde5ea4;
    static constexpr uint32_t kOriginalPopupVTable = 0xde5f20;
    static constexpr uint32_t kOriginalMajorVTable = 0xde5f78;
    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnMajorVTable();

    enum Control : uint32_t {
        kName = 0xa1,
        kDescription = 0xa2,
        kFirstBelowDescription = 0xa3, // what makes room when the description is longer
        kFirstCourse = 0xa5,
        kLastCourse = 0xaa,
        kFirstSkill = 0xb2,
        kLastSkill = 0xb5,
        kLastBelowDescription = kLastSkill,
    };

    explicit cTSWinProcMajorDescriptionPopup(uint32_t scriptInstance = 0); // 0x655064
    ~cTSWinProcMajorDescriptionPopup() override; // 0x6551c1 (deleting: 0x655330)
    cTSWinProcMajorDescriptionPopup(const cTSWinProcMajorDescriptionPopup &) = delete;
    cTSWinProcMajorDescriptionPopup &operator=(const cTSWinProcMajorDescriptionPopup &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x655c96
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override // slot 6, folded 0x5d8650 (never hooked)
    {
        return cTSWinProcPopup::OnGenMessage5(window, message);
    }
    uint32_t GetScriptInstance() override; // slot 25, 0x6556c8
    void OnBeforeShow() override;          // slot 26, 0x6556ed: filled for the Sim that is selected now

    cITSWinProcPopup *AsPopup() override { return this; }

    uint32_t mScriptInstance; // +0x94: 0 for the default

private:
    // Each fills a part of the window and answers by how much the window has to grow.
    int32_t ShowDescription(cITSUICollegeMajorInfo &major);
    void ShowCourses(cITSUICollegeMajorInfo &major);
    int32_t ShowSkills(cITSUICollegeMajorInfo &major);
};
static_assert(sizeof(cTSWinProcMajorDescriptionPopup) == cTSWinProcMajorDescriptionPopup::kSize, "size");
static_assert(offsetof(cTSWinProcMajorDescriptionPopup, mScriptInstance) == 0x94, "layout");

extern "C" const uint8_t cTSWinProcMajorDescriptionPopup_Constructor; // 0x655064
extern "C" const uint8_t cTSWinProcMajorDescriptionPopup_Destructor;  // 0x6551c1

extern "C" const OwnedVTable ts2_cTSWinProcMajorDescriptionPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMajorDescriptionPopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMajorDescriptionPopup_major_vftable;
inline const void *cTSWinProcMajorDescriptionPopup::OwnVTable() { return &ts2_cTSWinProcMajorDescriptionPopup_vftable; }
inline const void *cTSWinProcMajorDescriptionPopup::OwnPopupVTable()
{
    return &ts2_cTSWinProcMajorDescriptionPopup_popup_vftable;
}
inline const void *cTSWinProcMajorDescriptionPopup::OwnMajorVTable()
{
    return &ts2_cTSWinProcMajorDescriptionPopup_major_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcPanelJob.cpp): each runs the member qualified.
struct cTSWinProcMajorDescriptionPopupAdapters {
    using Self = cTSWinProcMajorDescriptionPopup;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static void __fastcall OnBeforeShow(Self *self);
};
