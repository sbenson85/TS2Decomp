// cHitTrackPlayer's script interpreter (0xb33a1b): one instruction of a HIT track at a time. An instruction is an opcode
// byte and its operands: register numbers (a byte, checked by ValidRegister), bytes, or little-endian words, which need not
// be aligned. Jumps count from the start of the script file. 64-bit ids live in two registers: a register's high word is in
// the one HighWordRegister gives.
//
// The original reports a "TRACK ERROR: <command>" for a register number above 0x7f in every command. ValidRegister never
// returns one above 0x5a, so those branches can't be reached and are left out, except for the one the high word of
// SmartAdd and SmartRemove does reach.
#include "gz/HitRegisters.h"
#include "gz/cGZAny.h"
#include "gz/cHitTrackPlayer.h"
#include "gz/cHitTrackPlayerServices.h"

#include <cstdlib>
#include <cstring>

namespace {

// Named after the commands in the image's error texts (kTrackCmdLoadb and so on) where one names them; the others are
// tentative. 0x1a, 0x34 to 0x3d and everything above 0x61 are no instructions.
enum Instruction : uint8_t {
    kNoteOn = 0x01,
    kNoteOnConstant = 0x02,
    kNoteOff = 0x03,
    kLoadByte = 0x04,
    kLoadLong = 0x05,
    kSet = 0x06,
    kCall = 0x07,
    kReturn = 0x08,
    kWait = 0x09,
    kCallTrack = 0x0a,
    kWaitForChannel = 0x0b,
    kEnd = 0x0c,
    kJump = 0x0d,
    kTest = 0x0e,
    kNoOperation0f = 0x0f,
    kAdd = 0x10,
    kSub = 0x11,
    kDiv = 0x12,
    kMul = 0x13,
    kCompare = 0x14,
    kLess = 0x15,
    kGreater = 0x16,
    kNot = 0x17,
    kRandom = 0x18,
    kAbsolute = 0x19,
    kStop = 0x1b,
    kAssert = 0x1c,
    kNoOperation1d = 0x1d,
    kNoOperation1e = 0x1e,
    kGetVariable = 0x1f,
    kLoop = 0x20,
    kSetLoop = 0x21,
    kCallback = 0x22,
    kSmartAdd = 0x23,
    kSmartRemove = 0x24,
    kSmartClear = 0x25,
    kSmartSetCriterion = 0x26,
    kSmartChoose = 0x27,
    kAnd = 0x28,
    kNand = 0x29,
    kOr = 0x2a,
    kNor = 0x2b,
    kXor = 0x2c,
    kMax = 0x2d,
    kMin = 0x2e,
    kIncrement = 0x2f,
    kDecrement = 0x30,
    kPrintRegister = 0x31,
    kPlayTrack = 0x32,
    kKillTrack = 0x33,
    kJumpEqual = 0x3e,
    kJumpNotEqual = 0x3f,
    kJumpGreater = 0x40,
    kJumpLess = 0x41,
    kJumpGreaterEqual = 0x42,
    kJumpLessEqual = 0x43,
    kSmartSetList = 0x44,
    kSequenceGroupKill = 0x45,
    kSequenceGroupWait = 0x46,
    kSequenceGroupReturn = 0x47,
    kGetSourceParameter = 0x48,
    kSequenceGroupTrackId = 0x49,
    kSetLocal = 0x4a, // the same as kSet
    kSetLocalTarget = 0x4b,
    kSetTargetLocal = 0x4c,
    kWaitEqual = 0x4d,
    kWaitNotEqual = 0x4e,
    kWaitGreater = 0x4f,
    kWaitLess = 0x50,
    kWaitGreaterEqual = 0x51,
    kWaitLessEqual = 0x52,
    kDuck = 0x53,
    kUnduck = 0x54,
    kTestRange = 0x55,
    kSetLocalGlobal = 0x56,
    kSetGlobalLocal = 0x57,
    kThrow = 0x58,
    kSetSourceParameter = 0x59,
    kStopTrack = 0x5a,
    kSetChannel = 0x5b,
    kPlayChannelWithArguments = 0x5c,
    kNoOperation5d = 0x5d,
    kNoOperation5e = 0x5e,
    kSmartIndex = 0x5f,
    kSetDirect = 0x60,
    kSetIndirect = 0x61,
};

constexpr int32_t kPollTicks = 2;           // between two tries of an instruction that waits for something
constexpr uint32_t kKillFadeSpeed = 50000;  // a sequence group's old track fades out this fast
constexpr int32_t kNoHighWord = -1;
constexpr uint32_t kHighestRegister = 0x7f; // what the commands take for a register number

// The sound engine's property cache, or null.
cRZAutoRefCount<cIGZSndPropertyCache> GetPropertyCache()
{
    const SoundSystemRef soundSystem;
    cRZAutoRefCount<cIGZUnknown> cache;
    if (!soundSystem->GetPropertyCacheRef(cache.AsOut())) return {};
    return cRZAutoRefCount<cIGZSndPropertyCache>(static_cast<cIGZSndPropertyCache *>(cache.Get()));
}

} // namespace

uint32_t cHitTrackPlayer::ReadWord()
{
    uint32_t word;
    std::memcpy(&word, mProgramCounter, sizeof(word));
    mProgramCounter += sizeof(word);
    return word;
}

// ORIGINAL-BUG: the number after the last register passes too (0xb3388f); it has no property, so it reads as 0.
uint32_t cHitTrackPlayer::ValidRegister(int32_t number)
{
    constexpr int32_t kHighest = hit::kRegisterCount;
    if (number <= kHighest) return number;
    ReportError("Illegal Register Id");
    return hit::kRegArgument1;
}

// The register of a 64-bit value's high word, -1 for a register that only holds 32 bits.
// (The original also writes a text about a register without one into a string nobody reads.)
int32_t cHitTrackPlayer::HighWordRegister(int32_t number)
{
    if (number >= hit::kRegVariable1 && number <= hit::kRegVariable8)
        return number - hit::kRegVariable1 + hit::kRegVariable1High;
    if (number == hit::kRegPatch) return hit::kRegPatchHigh;
    if (number == hit::kRegHitList) return hit::kRegHitListHigh;
    return kNoHighWord;
}

void cHitTrackPlayer::ReportError(const char *text)
{
    GetCachedHitMan()->ReportError(this, text);
}

bool cHitTrackPlayer::StoreOrReport(uint32_t id, uint32_t value, const char *error)
{
    if (SetRegister(id, value, false)) return true;
    ReportError(error);
    return false;
}

void cHitTrackPlayer::JumpIf(bool condition)
{
    const uint32_t offset = ReadWord();
    if (condition) JumpTo(offset);
}

void cHitTrackPlayer::CallTo(const uint8_t *address)
{
    mReturnStack.push_front(mProgramCounter);
    mProgramCounter = address;
}

// Runs the current instruction (of that size) again after a moment.
void cHitTrackPlayer::WaitAndRepeat(uint32_t instructionSize)
{
    mProgramCounter -= instructionSize;
    mWaitTicks = kPollTicks;
}

// The script is over: the reference Start took goes back.
void cHitTrackPlayer::End()
{
    if (mRunning) {
        mRunning = false;
        Release();
    }
}

bool cHitTrackPlayer::ExecuteInstruction()
{
    switch (ReadByte()) {
    // ---- the channel ----
    case kNoteOn: {
        const uint32_t note = ReadRegisterValue();
        mNoteUpdates = ReadRegisterValue();
        if (PlayNote(note)) return true;
        ReportError("Could not set patch - file or resource not found");
        return false;
    }
    case kNoteOnConstant: return PlayNote(ReadByte());
    case kNoteOff:
        ReadByte();
        return !mChannel || mChannel->Stop();
    case kWaitForChannel:
        if (mChannelRegisters && mChannel->IsPlaying()) WaitAndRepeat(1);
        break;
    case kDuck: {
        const HitManRef hitMan;
        hitMan->Duck(this, GetRegister(hit::kDuckPriority));
        break;
    }
    case kUnduck: {
        const HitManRef hitMan;
        hitMan->Duck(this, 0);
        break;
    }
    // ORIGINAL-BUG: nothing throws (0xb33a47): after the report the instruction goes on as kSetChannel.
    case kThrow: ReportError("Track threw an exception (throw instruction)"); [[fallthrough]];
    case kSetChannel: {
        const uint32_t to = ReadRegister();
        mChannelRegisters->SetRegister(to, ReadRegisterValue(), false);
        break;
    }
    case kPlayChannelWithArguments: {
        const uint32_t d = GetRegister(hit::kArgument3);
        const uint32_t c = GetRegister(hit::kArgument2);
        const uint32_t b = GetRegister(hit::kArgument1);
        const uint32_t a = GetRegister(hit::kArgument0);
        return mChannel->UnidentifiedSlot5(a, b, c, d);
    }

    // ---- registers ----
    case kLoadByte: {
        const uint32_t to = ReadRegister();
        return StoreOrReport(to, ReadByte(), "Could not set register at kTrackCmdLoadb");
    }
    case kLoadLong: {
        const uint32_t to = ReadRegister();
        return StoreOrReport(to, ReadWord(), "Could not set register at kTrackCmdLoadl");
    }
    case kSet:
    case kSetLocal: {
        constexpr const char *kError = "Could not set local property at kTrackCmdSet";
        const uint32_t to = ReadRegister();
        const uint32_t from = ReadRegister();
        // ORIGINAL-BUG: a 64-bit register set to one that isn't stores its high word under the property -1 (0xb33d5e checks
        // only the source's number; 0xb33d77 passes the other one on).
        if (const int32_t fromHigh = HighWordRegister(from); to != 0 && fromHigh != kNoHighWord)
            StoreOrReport(HighWordRegister(to), GetRegister(fromHigh), kError);
        StoreOrReport(to, GetRegister(from), kError);
        break;
    }
    case kGetVariable: {
        const uint32_t to = ReadRegister();
        const uint32_t property = ReadRegisterValue();
        Store(to, GetRegister(property));
        break;
    }
    case kSetDirect: {
        const uint32_t to = ReadWord();
        const uint32_t from = ReadWord();
        StoreOrReport(to, GetRegister(from), "Could not set local property at kTrackCmdSetDirect");
        break;
    }
    case kSetIndirect: {
        const uint32_t to = ReadWord();
        const uint32_t from = GetRegister(ReadWord());
        StoreOrReport(to, GetRegister(from), "Could not set local property at kTrackCmdSetIndirect");
        break;
    }
    case kSetLocalTarget: {
        const uint32_t to = ReadRegister();
        const uint32_t value = ReadRegisterValue();
        if (!mTarget || mTarget->SetRegister(to, value, false)) return true;
        ReportError("Could not set register at kTrackCmdSetLocalTarget");
        return false;
    }
    // ORIGINAL-BUG: the value comes from the player's own registers, not from the target's (0xb33e9a).
    case kSetTargetLocal: {
        const uint32_t to = ReadRegister();
        StoreOrReport(to, ReadRegisterValue(), "Could not set local property at kTrackCmdSetTargetLocal");
        break;
    }
    case kSetLocalGlobal: WriteGlobal(); break;
    case kSetGlobalLocal: ReadGlobal(); break;
    case kGetSourceParameter: ReadSourceParameter(); break;
    case kSetSourceParameter: WriteSourceParameter(); break;

    // ---- arithmetic ----
    case kAdd: {
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, GetRegister(to) + GetRegister(from));
        break;
    }
    case kSub: {
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, GetRegister(to) - GetRegister(from));
        break;
    }
    case kMul: {
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, GetRegister(to) * GetRegister(from));
        break;
    }
    case kDiv: { // a division by 0 faults, as in the original
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, GetSigned(to) / GetSigned(from));
        break;
    }
    case kOr: {
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, GetRegister(to) | GetRegister(from));
        break;
    }
    case kXor: {
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, GetRegister(to) ^ GetRegister(from));
        break;
    }
    case kLess: {
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, GetSigned(to) < GetSigned(from));
        break;
    }
    case kGreater:
    case kAnd: { // ORIGINAL-BUG: And jumps into Greater's code (0xb34948) and answers whether the first one is greater
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, GetSigned(to) > GetSigned(from));
        break;
    }
    case kNand: {
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, !(GetRegister(to) && GetRegister(from)));
        break;
    }
    case kNor: {
        const uint32_t to = ReadRegister(), from = ReadRegister();
        Store(to, !(GetRegister(to) || GetRegister(from)));
        break;
    }
    case kNot: {
        const uint32_t reg = ReadRegister();
        Store(reg, !GetRegister(reg));
        break;
    }
    case kAbsolute: {
        const uint32_t reg = ReadRegister();
        Store(reg, std::abs(GetSigned(reg)));
        break;
    }
    case kIncrement: {
        const uint32_t reg = ReadRegister();
        Store(reg, GetRegister(reg) + 1);
        break;
    }
    case kDecrement: {
        const uint32_t reg = ReadRegister();
        Store(reg, GetRegister(reg) - 1);
        break;
    }
    case kMax: { // at most
        const uint32_t reg = ReadRegister();
        const int32_t limit = static_cast<int32_t>(ReadWord());
        if (GetSigned(reg) > limit) Store(reg, limit);
        break;
    }
    case kMin: { // at least
        const uint32_t reg = ReadRegister();
        const int32_t limit = static_cast<int32_t>(ReadWord());
        if (GetSigned(reg) < limit) Store(reg, limit);
        break;
    }
    case kRandom: {
        const uint32_t to = ReadRegister();
        const uint32_t low = ReadRegisterValue();
        const uint32_t high = ReadRegisterValue();
        Store(to, GetCachedHitMan()->Random(high, low));
        break;
    }

    // ---- comparisons and jumps ----
    case kTest: CompareValues(ReadRegisterValue(), 0); break;
    case kCompare: {
        const uint32_t a = ReadRegisterValue();
        CompareValues(a, ReadRegisterValue());
        break;
    }
    case kTestRange: {
        const int32_t value = static_cast<int32_t>(ReadRegisterValue());
        const int32_t low = static_cast<int32_t>(ReadRegisterValue());
        const int32_t high = static_cast<int32_t>(ReadRegisterValue());
        // ORIGINAL-BUG: the three flags are the wrong way round (0xb34544): "greater" is below the upper end, "less" above
        // the lower one, and "equal" outside of the range.
        mGreater = value < high;
        mLess = value > low;
        mEqual = value < low || value > high;
        break;
    }
    case kJump: JumpTo(ReadWord()); break;
    case kJumpEqual: JumpIf(mEqual); break;
    case kJumpNotEqual: JumpIf(!mEqual); break;
    case kJumpGreater: JumpIf(mGreater && !mEqual); break;
    case kJumpLess: JumpIf(mLess && !mEqual); break;
    case kJumpGreaterEqual: JumpIf(mGreater || mEqual); break;
    case kJumpLessEqual: JumpIf(mLess || mEqual); break;
    case kSetLoop: mLoopPoint = mProgramCounter; break;
    case kLoop: mProgramCounter = mLoopPoint; break;
    case kCall: {
        const uint32_t offset = ReadWord();
        CallTo(mCodeBase + static_cast<int32_t>(offset));
        break;
    }
    case kCallTrack: { // the script of another track; one that is unknown leaves no address to go on from
        const HitManRef hitMan;
        const uint32_t track = ReadWord();
        CallTo(hitMan->GetTrackAddress(track));
        break;
    }
    case kReturn:
        if (mReturnStack.empty()) {
            End();
        } else {
            mProgramCounter = mReturnStack.front();
            mReturnStack.pop_front();
        }
        break;

    // ---- waits ----
    case kWait: mWaitTicks = ReadRegisterValue(); break;
    case kWaitEqual: WaitUntil([](int32_t a, int32_t b) { return a == b; }); break;
    case kWaitNotEqual: WaitUntil([](int32_t a, int32_t b) { return a != b; }); break;
    case kWaitGreater: WaitUntil([](int32_t a, int32_t b) { return a > b; }); break;
    case kWaitLess: WaitUntil([](int32_t a, int32_t b) { return a < b; }); break;
    case kWaitGreaterEqual: WaitUntil([](int32_t a, int32_t b) { return a >= b; }); break;
    case kWaitLessEqual: WaitUntil([](int32_t a, int32_t b) { return a <= b; }); break;

    // ---- tracks ----
    case kEnd: End(); break;
    case kStop: Stop(); break;
    case kAssert:
        if (!ReadRegisterValue()) Stop();
        break;
    case kPlayTrack: {
        const uint32_t reg = ReadRegister();
        if (const uint32_t track = GetRegister(reg)) PlayTrack(track, GetRegister(HighWordRegister(reg)));
        else ReportError("Attempt to playtrack 0");
        break;
    }
    case kKillTrack:
        if (const uint32_t track = ReadRegisterValue()) {
            const SoundSystemRef soundSystem;
            soundSystem->ForEachUpdateTarget(&FinishTrackWithId, track, nullptr);
        } else {
            Finish();
        }
        break;
    case kStopTrack:
        if (const uint32_t track = ReadRegisterValue()) {
            const SoundSystemRef soundSystem;
            soundSystem->ForEachUpdateTarget(&StopTrackWithId, track, nullptr);
        }
        break;
    case kCallback: {
        const uint32_t a = ReadRegisterValue();
        GetCachedHitMan()->Callback(a, ReadRegisterValue());
        break;
    }
    case kSequenceGroupKill: return TakeOverSequenceGroup();
    case kSequenceGroupWait:
    case kSequenceGroupReturn: JoinSequenceGroupOrFinish(); break;
    case kSequenceGroupTrackId: return ReadSequenceGroupTrack();

    // ---- the hit list ----
    case kSmartSetList: ChooseHitList(); break;
    case kSmartAdd: EditHitList(true); break;
    case kSmartRemove: EditHitList(false); break;
    case kSmartClear: mHitList->Clear(); break;
    case kSmartSetCriterion: mHitList->SetCriterion(ReadRegisterValue()); break;
    case kSmartChoose: ChooseSound(); break;
    case kSmartIndex: IndexHitList(); break;

    case kPrintRegister: ReadRegister(); break; // the output is gone from the released game
    case kNoOperation0f:
    case kNoOperation1d:
    case kNoOperation1e:
    case kNoOperation5d:
    case kNoOperation5e: break;
    default: ReportError("Illegal Instruction"); break;
    }
    return true;
}

// Goes on once the two registers compare that way.
template <class Condition> void cHitTrackPlayer::WaitUntil(Condition condition)
{
    const int32_t a = static_cast<int32_t>(ReadRegisterValue());
    const int32_t b = static_cast<int32_t>(ReadRegisterValue());
    if (!condition(a, b)) WaitAndRepeat(3);
}

// ---- sequence groups: at most one track of a group plays ----

// Ends the group's other track first: at once when it is silent, otherwise by a fade the instruction waits for.
// ORIGINAL-BUG: the other player is never released (0xb34f42), so it leaks a reference for every try.
// DEVIATION(ub-fix): a track that is no player is called through null by the original; ours fails the instruction.
bool cHitTrackPlayer::TakeOverSequenceGroup()
{
    const uint32_t group = ReadRegisterValue();
    cIGZSnd *other = nullptr;
    GetCachedHitMan()->GetSequenceGroupTrack(group, &other);
    if (!other || other == AsSnd() || !other->IsPlaying()) {
        GetCachedHitMan()->SetSequenceGroupTrack(group, AsSnd());
        return true;
    }

    void *leaked = nullptr;
    if (!other->QueryInterface(cIHitTrackPlayer::kIid, &leaked)) return false;
    cIGZSndRegisterSet *registers = static_cast<cIHitTrackPlayer *>(leaked)->GetRegisterSet();
    if (registers->GetRegister(hit::kVolume) == 0) {
        other->Finish();
        return true;
    }
    if (!registers->GetRegister(hit::kFadeOn) || registers->GetRegister(hit::kFadeRegister) != hit::kVolume) {
        registers->SetRegister(hit::kFadeSpeed, kKillFadeSpeed, false);
        registers->SetRegister(hit::kFadeRegister, hit::kVolume, false);
        registers->SetRegister(hit::kFadeOn, 1, false);
    }
    WaitAndRepeat(2);
    return true;
}

// Joins the group, or ends this track when another one of the group plays.
// ORIGINAL-BUG: when the group's track has ended (0xb35071), this one goes on but does not become the group's.
void cHitTrackPlayer::JoinSequenceGroupOrFinish()
{
    const uint32_t group = ReadRegisterValue();
    if (group == 0) {
        ReportError("kTrackCmdSeqGroupKill: No group ID");
        return;
    }
    cIGZSnd *other = nullptr;
    GetCachedHitMan()->GetSequenceGroupTrack(group, &other);
    if (!other || other == AsSnd()) GetCachedHitMan()->SetSequenceGroupTrack(group, AsSnd());
    else if (other->IsPlaying()) Finish();
}

bool cHitTrackPlayer::ReadSequenceGroupTrack()
{
    const uint32_t groupRegister = ReadRegister();
    const uint32_t to = ReadRegister();
    const uint32_t group = GetRegister(groupRegister);
    if (group == 0) {
        ReportError("Illegal sequence group ID");
        return true;
    }
    cIGZSnd *track = nullptr;
    const bool found = GetCachedHitMan()->GetSequenceGroupTrack(group, &track);
    Store(to, found && track ? track->GetId() : 0);
    return found;
}

// ---- the hit list ----

// The list the register names, or the default one for 0.
void cHitTrackPlayer::ChooseHitList()
{
    const uint32_t reg = ReadRegister();
    if (const uint32_t list = GetRegister(reg)) {
        const int32_t high = HighWordRegister(reg);
        const uint32_t listHigh = high != kNoHighWord && HasRegister(high) ? GetRegister(high) : 0;
        mHitMan->GetHitList(list, listHigh, cIHitList::kIid, mHitList.AsPPVoid());
    } else {
        mHitList = mDefaultHitList;
    }
    if (!mHitList) ReportError("Undefined Hit List");
}

// ORIGINAL-BUG: a register without a high word is refused (0xb3516f), and the report names SmartAdd for both commands.
// DEVIATION(init): register 0 passes, with whatever the stack held as the high word (0xb3517d); ours takes 0.
void cHitTrackPlayer::EditHitList(bool add)
{
    const uint32_t reg = ReadRegister();
    const uint32_t sound = GetRegister(reg);
    uint32_t soundHigh = 0;
    if (reg != 0) {
        const uint32_t high = HighWordRegister(reg);
        if (high > kHighestRegister) {
            ReportError("TRACK ERROR: kTrackCmdSmartAdd lSrcReg");
            return;
        }
        soundHigh = GetRegister(high);
    }
    if (add) mHitList->Add(sound, soundHigh);
    else mHitList->Remove(sound, soundHigh);
}

// ORIGINAL-BUG: here and in IndexHitList a register without a high word stores it under the property -1 (0xb352c0,
// 0xb35392).
void cHitTrackPlayer::ChooseSound()
{
    const uint32_t to = ReadRegister();
    if (!mHitList) {
        ReportError("HitList is NULL");
        return;
    }
    if (mHitList->GetCount() == 0) {
        ReportError("Attempt to choose from empty hitlist");
        return;
    }
    const uint64_t sound = mHitList->Choose();
    Store(HighWordRegister(to), static_cast<uint32_t>(sound >> 32));
    Store(to, static_cast<uint32_t>(sound));
}

// The sound at an index; the last one for an index past the end. DEVIATION(init): for a negative index the list answers
// nothing and the original stores what the stack held (0xb3538c); ours stores 0.
void cHitTrackPlayer::IndexHitList()
{
    const uint32_t to = ReadRegister();
    const uint32_t indexRegister = ReadRegister();
    if (!mHitList) {
        ReportError("HitList is NULL");
        return;
    }
    if (mHitList->GetCount() == 0) {
        ReportError("Attempt to index empty hitlist");
        return;
    }
    int32_t index = GetSigned(indexRegister);
    if (index >= mHitList->GetCount()) index = mHitList->GetCount() - 1;
    uint32_t sound = 0, soundHigh = 0;
    mHitList->GetAt(index, &sound, &soundHigh);
    Store(HighWordRegister(to), soundHigh);
    Store(to, sound);
}

// ---- the game's values ----

void cHitTrackPlayer::ReadSourceParameter()
{
    const uint32_t to = ReadRegister();
    ReadRegister();
    const uint32_t parameterRegister = ReadRegister();
    const uint32_t object = GetRegister(hit::kSourceObject);
    if (object == 0) {
        ReportError("App data request has no game object id\n");
        return;
    }
    uint32_t value = 0;
    if (GetCachedHitMan()->GetSourceParameter(object, GetRegister(parameterRegister), &value)) Store(to, value);
    else ReportError("Illegal source parameter request");
}

// ORIGINAL-BUG: without an object the last operand stays unread (0xb35603), and the script goes on from it as if it were an
// instruction.
void cHitTrackPlayer::WriteSourceParameter()
{
    const uint32_t value = ReadRegisterValue();
    ReadRegister();
    const uint32_t object = GetRegister(hit::kSourceObject);
    if (object == 0) {
        ReportError("App data request has no game object id\n");
        return;
    }
    const uint32_t parameter = ReadRegisterValue();
    const auto cache = GetPropertyCache();
    if (!cache) ReportError("Could not get global property cache");
    else if (!cache->SetObjectValue(object, parameter, value)) ReportError("Could not set global property");
}

void cHitTrackPlayer::WriteGlobal()
{
    const uint32_t key = ReadRegisterValue();
    const uint32_t value = ReadRegisterValue();
    const auto cache = GetPropertyCache();
    if (!cache)
        ReportError("Could not get global property cache at kTrackCmdSetLocalGlobal");
    else if (!cache->SetGlobalValue(key, value))
        ReportError("Could not set global property at kTrackCmdSetLocalGlobal");
}

// A value that isn't there is reported and stored as 0.
void cHitTrackPlayer::ReadGlobal()
{
    const uint32_t to = ReadRegister();
    const uint32_t key = ReadWord();
    gz::AnyUint32 value(0);
    const auto cache = GetPropertyCache();
    if (!cache)
        ReportError("Could not get global property cache at kTrackCmdSetGlobalLocal");
    else if (!cache->GetGlobalValue(key, &value))
        ReportError("Could not get global property at kTrackCmdSetGlobalLocal");
    StoreOrReport(to, value.mValue, "Could not set local property at kTrackCmdSetGlobalLocal");
}
