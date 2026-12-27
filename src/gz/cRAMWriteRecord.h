#pragma once
#include "game/owned.h"
#include "gz/cGZPersistDBSerialRecord.h"

#include <cstddef>
#include <cstdint>
#include <vector>

struct cGZPersistResourceKey;

// cRAMWriteRecord (`.?AVcRAMWriteRecord@?A0xf1cc72b3@@`, anonymous namespace): a DB serial record that collects what is written
// to it in memory. The thumbnail writer 0xb71120 has the image library write a JPEG into one, then copies the bytes to the
// real record. RTTI: cGZPersistDBSerialRecord. 0x58 bytes; vtables 0xe896b0 (+0, 62 slots), 0xe897ac (+4, 21), 0xe89804
// (+0x20, 24), 0xe89868 (+0x30, 24). RVAs 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md), but hybrid in effect: the original's constructor is inlined in 0xb71120, the only
// code that names the vtables and still the game's. So in the hybrid build no record is made by our constructor: each carries the
// game's vtables, and our bodies are reached by hooking the slots' functions (cRAMWriteRecordAdapters). Our constructor runs in
// the tests only, until 0xb71120 is ours. Folded bodies shared with other classes, never hooked: GetPosition 0x1e0950 and
// GetError 0x1c05f0.
class cRAMWriteRecord : public cGZPersistDBSerialRecord {
public:
    static constexpr uint32_t kVTable = 0xe896b0;
    static constexpr uint32_t kRecordVTable = 0xe897ac;  // +4
    static constexpr uint32_t kOStreamVTable = 0xe89804; // +0x20
    static constexpr uint32_t kIStreamVTable = 0xe89868; // +0x30
    static constexpr uint32_t kSize = 0x58;
    // Ours, one per face (vtable pairs, tests/vt_pairs.cpp).
    static const void *OwnVTable();
    static const void *OwnRecordVTable();
    static const void *OwnOStreamVTable();
    static const void *OwnIStreamVTable();

    explicit cRAMWriteRecord(const cGZPersistResourceKey *key); // no function of its own: inlined in 0xb71120
    ~cRAMWriteRecord() noexcept(false) override; // the deleting destructor is 0xb705c0

    bool GetFieldVoid(void *dst, uint32_t n) override;       // slot 27, 0xb70b80
    bool SetFieldVoid(const void *src, uint32_t n) override; // slot 51, 0xb70c40
    uint32_t GetSize() override;                             // slot 52, 0xb70be0
    bool SetSize(uint32_t size) override;                    // slot 53, 0xb70d50
    uint32_t GetPosition() override;                         // slot 54 (0x1e0950, shared)
    uint32_t GetError() override;                            // both stream faces' slot 18 (0x1c05f0, shared)

    // Public: the differential tests seed and compare them directly.
    std::vector<char> mData; // +0x44
    uint32_t mPosition;      // +0x50: where the next read or write starts
    uint8_t mError;          // +0x54: 1 once a read asked for more than there is
};
static_assert(offsetof(cRAMWriteRecord, mData) == 0x44, "cRAMWriteRecord: vector at +0x44");
static_assert(offsetof(cRAMWriteRecord, mPosition) == 0x50, "cRAMWriteRecord: position at +0x50");
static_assert(offsetof(cRAMWriteRecord, mError) == 0x54, "cRAMWriteRecord: error flag at +0x54");
static_assert(sizeof(cRAMWriteRecord) == cRAMWriteRecord::kSize, "cRAMWriteRecord: 0x58 bytes");

extern "C" const OwnedVTable ts2_cRAMWriteRecord_vftable;
extern "C" const OwnedVTable ts2_cRAMWriteRecord_record_vftable;
extern "C" const OwnedVTable ts2_cRAMWriteRecord_ostream_vftable;
extern "C" const OwnedVTable ts2_cRAMWriteRecord_istream_vftable;
inline const void *cRAMWriteRecord::OwnVTable() { return &ts2_cRAMWriteRecord_vftable; }
inline const void *cRAMWriteRecord::OwnRecordVTable() { return &ts2_cRAMWriteRecord_record_vftable; }
inline const void *cRAMWriteRecord::OwnOStreamVTable() { return &ts2_cRAMWriteRecord_ostream_vftable; }
inline const void *cRAMWriteRecord::OwnIStreamVTable() { return &ts2_cRAMWriteRecord_istream_vftable; }

// The hook rows' entry points: each runs our member, qualified, on the object it is given.
struct cRAMWriteRecordAdapters {
    using R = cRAMWriteRecord;
    static R *__fastcall DeletingDestructor(R *self, void *, uint32_t flags);
    static bool __fastcall GetFieldVoid(R *self, void *, void *dst, uint32_t n);
    static bool __fastcall SetFieldVoid(R *self, void *, const void *src, uint32_t n);
    static uint32_t __fastcall GetSize(R *self, void *);
    static bool __fastcall SetSize(R *self, void *, uint32_t size);
};
