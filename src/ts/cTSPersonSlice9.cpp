// cTSPerson, slice 9 (lane 261221x): a person's part of a saved lot. Write (primary slot 3, 0x524440), Read (primary
// slot 4, 0x51e9d0) and the skipper of the old block before the motives (0x51f7a0). The object's own part is cTSObject's
// (src/ts/cTSObjectSlice11.cpp). Facts from the disassembly of 1.18.0.187; the field map is in ts/cTSPerson.h.
//
// Every value added over the years is guarded by the save version, which the stream carries as its metadata.
#include "ts/cTSPerson.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSPerson.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "rz/cRZVariant.h"
#include "simantics/PrimPerson.h"
#include "simantics/cTSInteraction.h"
#include "ts/cITSPersistDBRecord.h"

#include <cstddef>
#include <cstdint>

namespace {

constexpr uint32_t kPersistDBRecordIid = 0x3b2271c0;

// The block before the motives: the tag, then the format number.
constexpr uint32_t kPersonBlockTag = 0xdeadbeef;
constexpr int32_t kPersonBlockFormat = 2;

constexpr int32_t kMotiveCount = 16;
constexpr int32_t kOldestSkippedFloats = 28;

// How many words of Person Data a save holds: the first row whose version the save reaches.
struct SavedPersonDataCount {
    uint32_t minVersion;
    uint32_t count;
};
constexpr SavedPersonDataCount kSavedPersonDataCounts[] = {
    {0xd8, 0xe7}, {0xd5, 0xe6}, {0xd3, 0xe5}, {0xd2, 0xe4}, {0xd1, 0xe2}, {0xd0, 0xdb}, {0xcf, 0xd8}, {0xce, 0xcc},
    {0xcc, 0xc9}, {0xc7, 0xc8}, {0xc3, 0xc7}, {0xbd, 0xc3}, {0xbc, 0xc2}, {0xba, 0xc1}, {0xb9, 0xc0}, {0xb8, 0xbd},
    {0xb7, 0xba}, {0xb3, 0xb4}, {0xb0, 0xb3}, {0xae, 0xb2}, {0xa8, 0xaa}, {0xa2, 0xa7}, {0xa0, 0xa6}, {0x9f, 0xa5},
    {0x9c, 0xa3}, {0x9a, 0xa2}, {0x99, 0xa1}, {0x97, 0x9e}, {0x8b, 0x9d}, {0x8a, 0x90}, {0x88, 0x7c}, {0x85, 0x7b},
    {0x83, 0x7a}, {0x82, 0x79}, {0x80, 0x77}, {0x7f, 0x76}, {0x7d, 0x70}, {0x7c, 0x6f}, {0x7b, 0x6b}, {0x78, 0x68},
    {0x77, 0x66}, {0x75, 0x5c}, {0x73, 0x5b}, {0x6e, 0x59}, {0x6d, 0x58}, {0x6c, 0x53}, {0x6a, 0x51}, {0x29, 0x50},
    {0, 0x40},
};

uint32_t SavedPersonDataWords(uint32_t version)
{
    const SavedPersonDataCount *row = kSavedPersonDataCounts;
    while (version < row->minVersion) ++row;
    return row->count;
}

// The motive weights a person gets when the save has none (all of them 0), in the order they are written; the same
// values as ShouldSkipReset's (src/ts/cTSPersonSlice4.cpp).
struct DefaultMotiveWeight {
    uint32_t field;
    int32_t value;
};
constexpr uint32_t kMotiveWeightFields[] = {0x5d, 0x65, 0x5e, 0x5f, 0x62, 0x63, 0x61, 0x60, 0x64, 0x6a};
constexpr DefaultMotiveWeight kDefaultMotiveWeights[] = {
    {0x5d, -400}, {0x5f, -200}, {0x60, -200}, {0x61, -100}, {0x65, -100},
    {0x62, -50},  {0x63, -100}, {0x5e, -30},  {0x64, -30},  {0x6a, -30},
};

// The Person Data reset to 0 after reading a save older than version 0x2d.
constexpr uint32_t kFieldsResetForOldSaves[] = {1, 8, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a};

uint32_t StreamVersion(cIGZIStream *stream)
{
    return *stream->GetOwner()->AsUint32Ref();
}

float *AutonomyScore(ifaces::cITSPerson *face, int32_t motive)
{
    return static_cast<float *>(face->GetAutonomyScoreTable(static_cast<uint32_t>(motive)));
}

void WriteInteractions(const RefCountedDeque &queue, ifaces::cIGZOStream *streamIface)
{
    const int32_t count = static_cast<int32_t>(queue.Size());
    As<cIGZOStream>(streamIface)->SetSint32(count);
    for (int32_t i = 0; i < count; ++i)
        static_cast<cITSInteraction *>(*queue.At(static_cast<uint32_t>(i)))->Write(streamIface);
}

// Appends the saved interactions to `queue`.
void ReadInteractions(RefCountedDeque &queue, ifaces::cIGZIStream *streamIface)
{
    int32_t count = 0;
    As<cIGZIStream>(streamIface)->GetSint32(&count);
    for (int32_t i = 0; i < count; ++i) {
        cRZAutoRefCount<cITSInteraction> interaction;
        void **const slot = interaction.AsPPVoid();
        GZCOM()->GetClassObject(cTSInteraction::kClassId, cTSInteraction::kInterfaceId, slot);
        queue.PushBack(slot);
        static_cast<cITSInteraction *>(queue.Back())->Read(streamIface);
    }
}

// Reads one of the person's own interactions, created first when the person does not have it yet.
void ReadInteraction(cRZAutoRefCount<cITSInteraction> &interaction, ifaces::cIGZIStream *streamIface)
{
    if (!interaction)
        GZCOM()->GetClassObject(cTSInteraction::kClassId, cTSInteraction::kInterfaceId, interaction.AsPPVoid());
    interaction->Read(streamIface);
}

bool HasNoMotiveWeights(ifaces::cITSPerson *face)
{
    for (const uint32_t field : kMotiveWeightFields) {
        if (face->GetPersonData(field, 1) != 0) return false;
    }
    return true;
}

} // namespace

// ---- slot 3: Write ----

bool cTSPerson::Write(ifaces::cIGZOStream *streamIface)
{
    auto *const stream = As<cIGZOStream>(streamIface);
    auto *const face = As<ifaces::cITSPerson>(&mITS);
    cTSObject::Write(streamIface);

    stream->SetSint32(static_cast<int32_t>(kPersonBlockTag));
    stream->SetSint32(kPersonBlockFormat);
    for (int32_t i = 0; i < kMotiveCount; ++i) stream->SetFloat32(*AutonomyScore(face, i));
    for (int32_t i = 0; i < kMotiveCount; ++i) stream->SetFloat32(*face->GetOldMotivePtr(i));
    for (uint32_t i = 0; i < cTSPersonITS::kPersonDataCount; ++i)
        stream->SetSint16(static_cast<int16_t>(face->GetPersonData(i, 1)));
    stream->SetSint32(0); // Read skips it

    // ORIGINAL-BUG: 0x5244d9: neither interaction is null-checked; a person on a lot always has both.
    mITS.mCurrentInteraction->Write(streamIface);
    mITS.mPreviousInteraction->Write(streamIface);
    WriteInteractions(mITS.mPendingQueue, streamIface);

    stream->SetSint32(static_cast<int32_t>(mITS.mReactions.size()));
    for (const cTSPersonObjectRecord &reaction : mITS.mReactions) reaction.Write(streamIface);

    stream->SetSint32(static_cast<int32_t>(mITS.mMotiveIncs.mLast - mITS.mMotiveIncs.mFirst));
    for (const MotiveInc *inc = mITS.mMotiveIncs.mFirst; inc != mITS.mMotiveIncs.mLast; ++inc) inc->Write(streamIface);

    stream->SetUint16(mITS.mReactionCountSelected);
    stream->SetUint16(mITS.mReactionCountCurrent);
    if (!mITS.mSelectedInteraction) {
        stream->SetSint32(0);
    } else {
        stream->SetSint32(1);
        mITS.mSelectedInteraction->Write(streamIface);
    }
    WriteInteractions(mITS.mActionQueue, streamIface);

    stream->SetGZStr(mITS.mActionName.AsInterface());
    stream->SetSint32(static_cast<int32_t>(mITS.mActionParameterA));
    stream->SetSint32(static_cast<int32_t>(mITS.mActionParameterB));
    stream->SetSint32(mITS.mActionParameterC);
    for (const int16_t word : mITS.mActionArguments) stream->SetSint16(word);
    stream->SetSint32(mITS.mUnidentified60C);
    WriteInteractions(mITS.mHistory, streamIface);
    stream->SetUint32(mITS.mExtraWord1);
    stream->SetUint32(mITS.mExtraWord2);
    return static_cast<uint8_t>(stream->GetError()) == 0;
}

// ---- slot 4: Read ----

void cTSPerson::SkipLegacyBlock(cIGZIStream *stream)
{
    const uint32_t version = StreamVersion(stream);
    int32_t skipped = 0;
    float skippedFloat = 0.0f;

    // ORIGINAL-BUG: 0x51f8e9: a save without the tag (every version below 0x3e) leaves the original's format number
    // uninitialised, yet from version 0x33 on it decides whether the strings below are there. Such a save is older than
    // any numbered format, so it is read as format 0.
    int32_t format = 0;
    if (version >= 0x3e) {
        int32_t tag = 0;
        stream->GetSint32(&tag);
        if (static_cast<uint32_t>(tag) == kPersonBlockTag) {
            stream->GetSint32(&format);
            if (format >= kPersonBlockFormat) return;
        }
    }

    if (version < 0x2f) {
        for (int i = 0; i < 3; ++i) stream->GetFloat32(&skippedFloat);
        int16_t pairCount = 0;
        stream->GetSint16(&pairCount); // same local as the next read: on a cut stream the first value survives
        stream->GetSint16(&pairCount);
        for (int32_t i = 0; i < pairCount; ++i) {
            stream->GetSint32(&skipped);
            stream->GetSint32(&skipped);
        }
    }
    if (version >= 0xd) stream->GetSint32(&skipped);

    cRZAutoRefCount<cITSPersistDBRecord> record;
    if (stream->QueryInterface(kPersistDBRecordIid, record.AsPPVoid())) {
        cRZString text;
        if (version >= 0x33 && format == 0) {
            for (int i = 0; i < 5; ++i) {
                record->GetPaddedCString(text.AsInterface());
                record->GetPaddedCString(text.AsInterface());
            }
            int32_t pairCount = 0;
            stream->GetSint32(&pairCount);
            for (int32_t i = 0; i < pairCount; ++i) {
                record->GetPaddedCString(text.AsInterface());
                record->GetPaddedCString(text.AsInterface());
            }
        }
        if (version >= 0x3b) {
            for (int i = 0; i < 3; ++i) record->GetPaddedCString(text.AsInterface());
        }
    }
    if (version >= 0x3d) {
        stream->GetSint32(&skipped);
        for (int i = 0; i < 9; ++i) stream->GetFloat32(&skippedFloat);
    }
}

bool cTSPerson::Read(ifaces::cIGZIStream *streamIface)
{
    auto *const stream = As<cIGZIStream>(streamIface);
    auto *const face = As<ifaces::cITSPerson>(&mITS);
    cTSObject::Read(streamIface);
    const uint32_t version = StreamVersion(stream);

    if (version <= 0xa) {
        float skipped = 0.0f;
        for (int32_t i = 0; i < kOldestSkippedFloats; ++i) stream->GetFloat32(&skipped);
    }
    if (version >= 3) {
        SkipLegacyBlock(stream);
        if (version >= 4) {
            for (int32_t i = 0; i < kMotiveCount; ++i) stream->GetFloat32(AutonomyScore(face, i));
        }
        for (int32_t i = 0; i < kMotiveCount; ++i) {
            float *const oldMotive = face->GetOldMotivePtr(i);
            if (version >= 8) stream->GetFloat32(oldMotive);
            else *oldMotive = 0.0f;
        }
    }

    if (version >= 0xb) {
        const uint32_t savedWords = SavedPersonDataWords(version);
        int16_t word = 0;
        for (uint32_t i = 0; i < savedWords; ++i) {
            stream->GetSint16(&word);
            face->SetPersonData(i, static_cast<uint16_t>(word), 1);
        }
        for (uint32_t i = savedWords; i < cTSPersonITS::kPersonDataCount; ++i) face->SetPersonData(i, 0, 1);
        mITS.mKnownInfluenceLevel = mITS.mPersonData[cTSPersonITS::kPersonInfluenceLevel];
        mITS.mKnownInfluence = mITS.mPersonData[cTSPersonITS::kPersonInfluence];
        if (HasNoMotiveWeights(face)) {
            for (const DefaultMotiveWeight &weight : kDefaultMotiveWeights)
                face->SetPersonData(weight.field, static_cast<uint32_t>(weight.value), 1);
        }
    }
    if (version >= 0xd) {
        int32_t skipped = 0;
        stream->GetSint32(&skipped);
    }

    if (version >= 0x2b) {
        ReadInteraction(mITS.mCurrentInteraction, streamIface);
        ReadInteraction(mITS.mPreviousInteraction, streamIface);
        ReadInteractions(mITS.mPendingQueue, streamIface);

        mITS.mReactions.clear();
        int32_t count = 0;
        if (stream->GetSint32(&count)) {
            mITS.mReactions.insert(mITS.mReactions.begin(), static_cast<size_t>(count), cTSPersonObjectRecord());
            for (cTSPersonObjectRecord &reaction : mITS.mReactions) reaction.Read(streamIface);
        }
    }
    if (version >= 0x2c) {
        mITS.mMotiveIncs.mLast = mITS.mMotiveIncs.mFirst;
        int32_t count = 0;
        if (stream->GetSint32(&count)) {
            const MotiveInc unset{};
            MotiveInc *inserted = nullptr;
            mITS.mMotiveIncs.InsertN(&inserted, mITS.mMotiveIncs.mFirst, static_cast<uint32_t>(count), &unset);
            for (MotiveInc *inc = mITS.mMotiveIncs.mFirst; inc != mITS.mMotiveIncs.mLast; ++inc) inc->Read(streamIface);
        }
    }

    if (version < 0x2d) {
        for (const uint32_t field : kFieldsResetForOldSaves) face->SetPersonData(field, 0, 1);
    }
    if (version >= 0x9b) stream->GetUint16(&mITS.mReactionCountSelected);
    if (version >= 0x9e) stream->GetUint16(&mITS.mReactionCountCurrent);
    if (version >= 0x72) {
        int32_t hasSelected = 0;
        if (stream->GetSint32(&hasSelected)) {
            if (hasSelected != 0) ReadInteraction(mITS.mSelectedInteraction, streamIface);
            ReadInteractions(mITS.mActionQueue, streamIface);
        }
    }

    if (version >= 0x9d) stream->GetGZStr(mITS.mActionName.AsInterface());
    else mITS.mActionName.Text().clear();
    if (version >= 0xa9) {
        int32_t paramA = static_cast<int32_t>(mITS.mActionParameterA);
        int32_t paramB = static_cast<int32_t>(mITS.mActionParameterB);
        stream->GetSint32(&paramA);
        stream->GetSint32(&paramB);
        mITS.mActionParameterA = static_cast<uint32_t>(paramA);
        mITS.mActionParameterB = static_cast<uint32_t>(paramB);
        stream->GetSint32(&mITS.mActionParameterC);
        for (int16_t &word : mITS.mActionArguments) stream->GetSint16(&word);
    } else {
        mITS.mActionParameterA = 0;
        mITS.mActionParameterB = 0;
        mITS.mActionParameterC = 0;
    }
    if (version >= 0xb4) stream->GetSint32(&mITS.mUnidentified60C);
    if (version >= 0xb5) {
        mITS.mHistory.Clear();
        ReadInteractions(mITS.mHistory, streamIface);
    }
    if (version >= 0xcd) {
        stream->GetUint32(&mITS.mExtraWord1);
        stream->GetUint32(&mITS.mExtraWord2);
    }
    return static_cast<uint8_t>(stream->GetError()) == 0;
}
