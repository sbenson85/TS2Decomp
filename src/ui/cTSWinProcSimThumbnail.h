#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSBusinessInfo.h"

#include <cstddef>
#include <cstdint>

class cIGZWinMessageFilter;

// The cells of the grids of people in the windows of a Sim's own business (RVAs 1.18.0.187).

// cTSWinProcSimThumbnail (0x1c bytes, vtable 0xdefa0c, 27 slots): a neighbour's picture, with a button over it for a Sim
// who is on the lot and another for one who is not.
class cTSWinProcSimThumbnail : public cRZWinProc4 {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kOriginalVTable = 0xdefa0c;

    static constexpr int32_t kCommandButtonClick = 0x287259f6;
    static constexpr int32_t kCommandButtonClickR = 0x287259f0;
    // What the parent window is told of a click with either mouse button: the neighbour and the window's id, which is the
    // cell's place in the grid.
    static constexpr uint32_t kCommandNeighbor = 0x508eb165;
    static constexpr uint32_t kCommandNeighborR = 0x508eb166;

    enum Control : uint32_t {
        kPicture = 0xa3,
        kAwayButton = 0xa4,
        kOnLotButton = 0xa5,
        kPopupArea = 0xa6, // the grid of customers shows a popup while the pointer is over it
        kOnLotMark = 0xb0,
        kFollowedMark = 0xff, // the camera follows the Sim
    };

    static const void *OwnVTable();

    cTSWinProcSimThumbnail();
    ~cTSWinProcSimThumbnail() noexcept override; // 0x6f12a4 (deleting: 0x6f1460)
    cTSWinProcSimThumbnail(const cTSWinProcSimThumbnail &) = delete;
    cTSWinProcSimThumbnail &operator=(const cTSWinProcSimThumbnail &) = delete;

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6f4924: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f4ed1: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6f4cb3
    bool OnTick(ifaces::cIGZWin *window) override;                                // slot 24, 0x6f4fa7: the followed mark

    virtual void Update(); // slot 25, 0x6f3103: the buttons, by whether the Sim is on the lot
    virtual void SetNeighbor(int32_t neighborId, int32_t lotNumber); // slot 26, 0x6f340e

    void ShowPicture();              // 0x6f2e89: the neighbour's picture and name, and Update
    void SetSelected(bool selected); // 0x6f32aa: both buttons stay down
    // 0x6f1d5c and 0x6f31ed: a filter for the messages of one of the window's children; false without the child.
    bool AddChildFilter(uint32_t id, cIGZWinMessageFilter *filter);
    bool RemoveChildFilter(uint32_t id, cIGZWinMessageFilter *filter);

    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x08
    cRZAutoRefCount<cIGZBuffer> mMask;        // +0x0c: the picture the script puts there, the shape the Sim's is cut to
    int32_t mNeighborId = 0;                  // +0x10
    uint32_t mPersonDataId = 0;               // +0x14: 0 until ShowPicture
    int32_t mLotNumber = 0;                   // +0x18
};
static_assert(sizeof(cTSWinProcSimThumbnail) == cTSWinProcSimThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcSimThumbnail, mWindow) == 0x08, "layout");
static_assert(offsetof(cTSWinProcSimThumbnail, mNeighborId) == 0x10, "layout");
static_assert(offsetof(cTSWinProcSimThumbnail, mLotNumber) == 0x18, "layout");

// cTSWinProcEmployeeThumbnail (0x1c bytes, vtable 0xdefaec, 27 slots).
class cTSWinProcEmployeeThumbnail : public cTSWinProcSimThumbnail {
public:
    static constexpr uint32_t kOriginalVTable = 0xdefaec;
    static const void *OwnVTable();
    cTSWinProcEmployeeThumbnail();
};
static_assert(sizeof(cTSWinProcEmployeeThumbnail) == cTSWinProcSimThumbnail::kSize, "size");

// cTSWinProcCustomerThumbnail (0x20 bytes, vtable 0xdefa7c, 27 slots): with the stars of the customer's loyalty.
class cTSWinProcCustomerThumbnail : public cTSWinProcSimThumbnail {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kOriginalVTable = 0xdefa7c;

    // The first of each row of five stars is this plus 1.
    static constexpr int32_t kStars = 5;
    static constexpr uint32_t kBadStars = 0;
    static constexpr uint32_t kGoodStars = 0xf000;

    static const void *OwnVTable();

    cTSWinProcCustomerThumbnail();                    // 0x6f0c4c
    ~cTSWinProcCustomerThumbnail() noexcept override; // 0x6f1031 (deleting: 0x6f141f)

    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f4db4
    void Update() override;                                                       // slot 25, 0x6f306d
    void SetNeighbor(int32_t neighborId, int32_t lotNumber) override;             // slot 26, 0x6f33d7

    cRZAutoRefCount<cITSBusinessInfo> mBusiness; // +0x1c
};
static_assert(sizeof(cTSWinProcCustomerThumbnail) == cTSWinProcCustomerThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcCustomerThumbnail, mBusiness) == 0x1c, "layout");

extern "C" const uint8_t cTSWinProcSimThumbnail_Destructor;       // 0x6f12a4
extern "C" const uint8_t cTSWinProcCustomerThumbnail_Constructor; // 0x6f0c4c
extern "C" const uint8_t cTSWinProcCustomerThumbnail_Destructor;  // 0x6f1031
extern "C" const OwnedVTable ts2_cTSWinProcSimThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcEmployeeThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomerThumbnail_vftable;
inline const void *cTSWinProcSimThumbnail::OwnVTable() { return &ts2_cTSWinProcSimThumbnail_vftable; }
inline const void *cTSWinProcEmployeeThumbnail::OwnVTable() { return &ts2_cTSWinProcEmployeeThumbnail_vftable; }
inline const void *cTSWinProcCustomerThumbnail::OwnVTable() { return &ts2_cTSWinProcCustomerThumbnail_vftable; }
