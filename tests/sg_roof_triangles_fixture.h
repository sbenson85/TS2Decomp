#pragma once
// The fakes for the roof triangles' tests (tests/sg_roof_triangles.cpp, row LT3i): the owner, a cIIndexedMeshBuilder face
// {vtable, vbptr} whose virtual base (a cIGZUnknown) counts AddRef and Release, its slots 28 (MarkUnknown), 29
// (CommitGroup), 35 / 36 / 37 (the index lists) logging the receiver and the arguments; a triangle vtable whose slots 0-2
// log; and the height grid the base constructors read (a buffer of drawn floats, the record's end set apart from it).
// For the gables' slots (tests/sg_roof_triangles_slots.cpp): a gable vtable whose slots 3-16 log and return drawn values,
// and the draws of the facing components, the counts and the grid sizes.
#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace roof_tri {

struct Call {
    int slot;
    const void *self;
    uint32_t a, b;
    uint32_t c = 0;
    bool operator==(const Call &o) const
    {
        return slot == o.slot && self == o.self && a == o.a && b == o.b && c == o.c;
    }
};
inline std::vector<Call> gCalls;

// ---- the owner ----
struct VirtualBase {
    void *const *vtable;
    int32_t refs;
};
struct Face {
    void *const *vtable;      // +0: the cIIndexedMeshBuilder face's vtable
    const int32_t *vbtable;   // +4: {-4, offset of the virtual base from +4}
    uint8_t pad[0x18];
    VirtualBase base;         // +0x20
};
inline const int32_t kVbTable[2] = {-4, 0x1c};
inline void *gFaceVT[48];
inline void *gBaseVT[3];
inline Face gFace;

inline uint32_t __fastcall BaseQuery(VirtualBase *self, void *, uint32_t, void **)
{
    gCalls.push_back({1000, self, 0, 0});
    return 0;
}
inline uint32_t __fastcall BaseAddRef(VirtualBase *self, void *)
{
    gCalls.push_back({1001, self, 0, 0});
    return static_cast<uint32_t>(++self->refs);
}
inline uint32_t __fastcall BaseRelease(VirtualBase *self, void *)
{
    gCalls.push_back({1002, self, 0, 0});
    return static_cast<uint32_t>(--self->refs);
}
inline void __fastcall FaceMarkUnknown(Face *self, void *) { gCalls.push_back({28, self, 0, 0}); }
inline void __fastcall FaceCommitGroup(Face *self, void *) { gCalls.push_back({29, self, 0, 0}); }
inline void __fastcall FacePosition(Face *self, void *, uint32_t v) { gCalls.push_back({35, self, v, 0}); }
inline void __fastcall FaceNormal(Face *self, void *, uint32_t v) { gCalls.push_back({36, self, v, 0}); }
inline void __fastcall FaceTexCoord(Face *self, void *, uint32_t v, uint32_t set) { gCalls.push_back({37, self, v, set}); }

inline void InstallFace()
{
    gBaseVT[0] = reinterpret_cast<void *>(&BaseQuery);
    gBaseVT[1] = reinterpret_cast<void *>(&BaseAddRef);
    gBaseVT[2] = reinterpret_cast<void *>(&BaseRelease);
    gFaceVT[28] = reinterpret_cast<void *>(&FaceMarkUnknown);
    gFaceVT[29] = reinterpret_cast<void *>(&FaceCommitGroup);
    gFaceVT[35] = reinterpret_cast<void *>(&FacePosition);
    gFaceVT[36] = reinterpret_cast<void *>(&FaceNormal);
    gFaceVT[37] = reinterpret_cast<void *>(&FaceTexCoord);
    gFace.vtable = gFaceVT;
    gFace.vbtable = kVbTable;
    gFace.base.vtable = gBaseVT;
    gFace.base.refs = 1;
}

// ---- a triangle's own slots 0-2 (Emit's calls) ----
inline void __fastcall TriSlot0(void *self, void *) { gCalls.push_back({100, self, 0, 0}); }
inline void __fastcall TriSlot1(void *self, void *) { gCalls.push_back({101, self, 0, 0}); }
inline void __fastcall TriSlot2(void *self, void *) { gCalls.push_back({102, self, 0, 0}); }
inline void *gTriangleVT[17];
inline void InstallTriangle()
{
    gTriangleVT[0] = reinterpret_cast<void *>(&TriSlot0);
    gTriangleVT[1] = reinterpret_cast<void *>(&TriSlot1);
    gTriangleVT[2] = reinterpret_cast<void *>(&TriSlot2);
}

// ---- the heights ----
constexpr int32_t kGridSize = 16384, kGridMiddle = 8192;
inline float gGrid[kGridSize];
struct Grid {
    const float *begin;
    const float *end;
};

inline float DrawHeight(std::mt19937 &rng)
{
    uint32_t bits;
    switch (rng() % 16) {
    case 0: case 1: bits = 0x7fc00000u | (rng() & 0x3fffffu) | (rng() & 0x80000000u); break; // quiet NaN, any payload
    case 2: bits = 0x7f800001u | (rng() & 0x3ffffeu) | (rng() & 0x80000000u); break;          // signalling NaN
    case 3: bits = 0x7f800000u | (rng() & 0x80000000u); break;                                 // +-infinity
    case 4: bits = rng() & 0x80000000u; break;                                                 // +-0
    case 5: bits = (rng() & 0x807fffffu); break;                                               // denormal
    case 6: bits = rng(); break;                                                               // any bits
    default: {
        float f = static_cast<float>(static_cast<int32_t>(rng() % 4000) - 2000) / 64.0f;
        std::memcpy(&bits, &f, 4);
    }
    }
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

inline void FillGrid(std::mt19937 &rng)
{
    for (float &h : gGrid) h = DrawHeight(rng);
}

// ---- a gable's own slots 3-16 (the slots' calls to one another): each logs its receiver and arguments (slot + 100);
// 13 and 14 return gMarkedRet / gRaisedRet, 15 the whole of gPairRet (the callers read its low byte), 16 gSpanRet ----
inline int32_t gMarkedRet, gRaisedRet;
inline uint32_t gPairRet;
inline float gSpanRet;
inline uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
inline void __fastcall GableSlot3(void *self, void *, float x, float y, float z)
{
    gCalls.push_back({103, self, Bits(x), Bits(y), Bits(z)});
}
inline void __fastcall GableSlot4(void *self, void *) { gCalls.push_back({104, self, 0, 0}); }
// The pick slots' third argument is a byte the callers push as a whole word: the upper bytes are not compared.
template <int kSlot> void __fastcall GablePick(void *self, void *, int32_t marked, int32_t raised, uint32_t both)
{
    gCalls.push_back({kSlot, self, static_cast<uint32_t>(marked), static_cast<uint32_t>(raised), both & 0xffu});
}
template <int kSlot> void __fastcall GableCorners(void *self, void *) { gCalls.push_back({kSlot, self, 0, 0}); }
inline int32_t __fastcall GableSlot13(void *self, void *)
{
    gCalls.push_back({113, self, 0, 0});
    return gMarkedRet;
}
inline int32_t __fastcall GableSlot14(void *self, void *)
{
    gCalls.push_back({114, self, 0, 0});
    return gRaisedRet;
}
inline uint32_t __fastcall GableSlot15(void *self, void *)
{
    gCalls.push_back({115, self, 0, 0});
    return gPairRet;
}
inline float __fastcall GableSlot16(void *self, void *)
{
    gCalls.push_back({116, self, 0, 0});
    return gSpanRet;
}
// The hipped triangles' own slots 17-19 (lane 261126ad): 17 logs and returns gHipsRet, 18 and 19 log.
inline int32_t gHipsRet;
inline int32_t __fastcall GableSlot17(void *self, void *)
{
    gCalls.push_back({117, self, 0, 0});
    return gHipsRet;
}
inline void __fastcall GableSlot18(void *self, void *) { gCalls.push_back({118, self, 0, 0}); }
inline void __fastcall GableSlot19(void *self, void *) { gCalls.push_back({119, self, 0, 0}); }
inline void *gGableVT[20];
inline void InstallGable()
{
    InstallTriangle();
    for (int i = 0; i < 3; ++i) gGableVT[i] = gTriangleVT[i];
    gGableVT[3] = reinterpret_cast<void *>(&GableSlot3);
    gGableVT[4] = reinterpret_cast<void *>(&GableSlot4);
    gGableVT[5] = reinterpret_cast<void *>(&GablePick<105>);
    gGableVT[6] = reinterpret_cast<void *>(&GablePick<106>);
    gGableVT[7] = reinterpret_cast<void *>(&GablePick<107>);
    gGableVT[8] = reinterpret_cast<void *>(&GablePick<108>);
    gGableVT[9] = reinterpret_cast<void *>(&GableCorners<109>);
    gGableVT[10] = reinterpret_cast<void *>(&GableCorners<110>);
    gGableVT[11] = reinterpret_cast<void *>(&GableCorners<111>);
    gGableVT[12] = reinterpret_cast<void *>(&GableCorners<112>);
    gGableVT[13] = reinterpret_cast<void *>(&GableSlot13);
    gGableVT[14] = reinterpret_cast<void *>(&GableSlot14);
    gGableVT[15] = reinterpret_cast<void *>(&GableSlot15);
    gGableVT[16] = reinterpret_cast<void *>(&GableSlot16);
    gGableVT[17] = reinterpret_cast<void *>(&GableSlot17);
    gGableVT[18] = reinterpret_cast<void *>(&GableSlot18);
    gGableVT[19] = reinterpret_cast<void *>(&GableSlot19);
}

// A facing component: around the two thresholds (+-0.1 and their neighbours) most of the time, else any height.
inline float DrawFacing(std::mt19937 &rng)
{
    const uint32_t kNear[] = {0x3dcccccdu, 0x3dccccccu, 0x3dccccceu, 0xbdcccccdu, 0xbdccccccu, 0xbdccccceu};
    switch (rng() % 8) {
    case 0: case 1: {
        float f;
        const uint32_t bits = kNear[rng() % 6];
        std::memcpy(&f, &bits, 4);
        return f;
    }
    case 2: return static_cast<float>(static_cast<int32_t>(rng() % 41) - 20) / 100.0f;
    case 3: return (rng() % 2 ? -1.0f : 1.0f) * static_cast<float>(rng() % 1000) / 4096.0f;
    default: return DrawHeight(rng);
    }
}

// A count the slots compare against 1 and 2.
inline int32_t DrawCount(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return static_cast<int32_t>(rng());
    case 1: return -1;
    case 2: return 3;
    default: return static_cast<int32_t>(rng() % 3);
    }
}

// A grid size the spans halve or step down: the extremes, small values, any.
inline uint32_t DrawSize(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return rng() % 4;
    case 1: return 0xffffffffu - rng() % 4;
    case 2: return 0x80000000u + rng() % 4 - 2;
    case 3: return 0x01000000u + rng() % 8 - 4; // where a float stops holding every integer
    case 4: return rng();
    default: return rng() % 300;
    }
}

} // namespace roof_tri
