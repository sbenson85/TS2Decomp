#pragma once
// cGZSndEa3d: a cGZSndEa with a place in the world (class 0x8b0446df), the sound the game makes for nearly everything it
// plays. From where it is and where the sound renderer has the listener it works out the direction the mixer pans it to and
// how much of its volume is left. RVAs 1.18.0.187; /O1.
//
// The volume falls off along each axis of the listener on its own: within the minimum distance nothing is lost, beyond the
// maximum the sound is silent, and the sound's extent along the axis (times the renderer's factor for it) says how fast it
// goes in between, 0 for not at all. The three are multiplied.
#include "gz/cGZSndEa.h"

class cGZSndEa3d : public cGZSndEa, public gzsnd::cIGZSnd3D, public cIGZSndEa3d {
public:
    static cIGZSnd *__cdecl Create(); // 0xb12bb4: the factory

    cGZSndEa3d();           // 0xb155a8
    ~cGZSndEa3d() override; // 0xb15637; deleting 0xb15680

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xb15817
    uint32_t AddRef() override { return cGZSndEa::AddRef(); }
    uint32_t Release() override { return cGZSndEa::Release(); }

    // ---- cGZSndEa ----
    void ApplySettings() override;             // 38, 0xb15eac
    bool ApplyVolume(int32_t volume) override; // 41, 0xb15e8e: what is left of it at the distance
    void Update(uint32_t now) override;        // cIGZSndUpdateTarget slot 3, 0xb15a58

    // ---- cIGZSnd3D (+0x1b0) ----
    cIGZSnd *AsSnd() override { return this; }                                                      // 3, 0xb156ed
    void GetPosition(float *x, float *y, float *z) override;                                        // 4, 0xb15781
    bool SetPosition(float x, float y, float z) override;                                           // 5, 0xb159a6
    void UnidentifiedSlot6(float *x, float *y, float *z) override;                                  // 6, 0xb157ed
    bool UnidentifiedSlot7(float x, float y, float z) override;                                     // 7, 0xb159ec
    void UnidentifiedSlot8(float *x, float *y, float *z, float *vx, float *vy, float *vz) override; // 8, 0xb156f4
    bool UnidentifiedSlot9(float x, float y, float z, float vx, float vy, float vz) override;       // 9, 0xb15901
    void UnidentifiedSlot10(float *) override {}                                                    // 10 (folded 0x300a0)
    void GetMinDistance(float *distance) override;                                                  // 11, 0xb15771
    bool SetMinDistance(float distance) override;                                                   // 12, 0xb15992
    void GetMaxDistance(float *distance) override;                                                  // 13, 0xb15761
    bool SetMaxDistance(float distance) override;                                                   // 14, 0xb1597e
    bool UnidentifiedSlot15(uint32_t headRelative) override;                                        // 15, 0xb15972
    bool UnidentifiedSlot16() override { return mHeadRelative; }                                    // 16

    // ---- cIGZSndEa3d (+0x1b4) ----
    void UpdateForListener() override;                                     // 3, 0xb15a16
    void SetExtent(float width, float height, float scaled) override;      // 4, 0xb1594a
    void GetExtent(float *width, float *height, float *scaled) override;   // 5, 0xb15743
    void SetUniformExtent(float extent) override;                          // 6, 0xb159d0
    void GetExtentLength(float *length) override;                          // 7, 0xb157ab

private:
    friend struct cGZSndEaLayout;

    void UpdateSpatial(const cGZSndVec3 &position);       // 0xb15aea
    float Attenuate(float distance, float rolloff) const; // 0xb15a83

    cGZSndVec3 mPosition{};              // +0x1b8 (DEVIATION(init): 0xb155a8 leaves it and the velocity)
    // UNKNOWN: not set by the constructor (0xb155a8), and no function of the class uses these 12 bytes.
    uint8_t mUnidentified1c4[12]{};      // +0x1c4
    cGZSndVec3 mVelocity{};              // +0x1d0: kept for its getters only
    // UNKNOWN: not set by the constructor (0xb155a8), and no function of the class uses these 36 bytes.
    uint8_t mUnidentified1dc[36]{};      // +0x1dc
    float mMinDistance = 0;              // +0x200
    float mMaxDistance = 0;              // +0x204
    float mAttenuation = 1.0f;           // +0x208: the share of the volume that is left
    cGZSndVec3 mExtent{1.0f, 1.0f, 1.0f}; // +0x20c: along the listener's three axes
    bool mHeadRelative = false;          // +0x218: the position is the offset from the listener already
    bool mMoved = false;                 // +0x219: worked out again on the next Update
};
static_assert(sizeof(cGZSndEa3d) == 0x220);
