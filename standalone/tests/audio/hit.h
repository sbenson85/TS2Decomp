#pragma once
// The HIT engine: scripts assembled here, run by cHitTrackPlayer over the real cHitMan, track data blocks, property sets
// and control groups.
#include "hit_world.h"

#include "audio/HitTrackProperties.h"
#include "audio/cHitControlGroup.h"
#include "audio/cHitPropertySetResource.h"
#include "audio/cHitPropertySetTrackResource.h"
#include "audio/cHitTrackDataBlock.h"
#include "audio/cTSAudioSoundManager.h" // cIGZSndCompletionFunctionObject
#include "gz/HitRegisters.h"
#include "gz/cGZAny.h"
#include "gz/cHitTrackPlayer.h"

#include <array>

namespace golden::hit {

// ---- the assembler ----

enum Op : uint8_t {
    kLoadByte = 0x04, kLoadLong = 0x05, kSet = 0x06, kCall = 0x07, kReturn = 0x08, kWait = 0x09, kEnd = 0x0c, kJump = 0x0d,
    kTest = 0x0e, kAdd = 0x10, kSub = 0x11, kDiv = 0x12, kMul = 0x13, kCompare = 0x14, kLess = 0x15, kGreater = 0x16,
    kNot = 0x17, kRandom = 0x18, kAbsolute = 0x19, kLoop = 0x20, kSetLoop = 0x21, kCallback = 0x22, kAnd = 0x28,
    kNand = 0x29, kOr = 0x2a, kNor = 0x2b, kXor = 0x2c, kMax = 0x2d, kMin = 0x2e, kIncrement = 0x2f, kDecrement = 0x30,
    kJumpEqual = 0x3e, kJumpNotEqual = 0x3f, kJumpGreater = 0x40, kJumpLess = 0x41, kJumpGreaterEqual = 0x42,
    kJumpLessEqual = 0x43, kSequenceGroupReturn = 0x47, kSequenceGroupTrackId = 0x49, kWaitEqual = 0x4d,
    kWaitGreaterEqual = 0x51, kDuck = 0x53, kUnduck = 0x54, kTestRange = 0x55,
};

// Variables 1 to 8 are registers 5 to 12.
constexpr uint8_t V1 = 5, V2 = 6, V3 = 7, V4 = 8, V5 = 9, V6 = 10, V7 = 11, V8 = 12;

struct Code {
    std::vector<uint8_t> bytes;
    uint32_t At() const { return static_cast<uint32_t>(bytes.size()); }
    Code &Op(uint8_t op, std::initializer_list<uint8_t> operands = {})
    {
        bytes.push_back(op);
        bytes.insert(bytes.end(), operands);
        return *this;
    }
    Code &Word(uint32_t word)
    {
        for (int i = 0; i < 4; ++i) bytes.push_back(static_cast<uint8_t>(word >> (8 * i)));
        return *this;
    }
    Code &Load(uint8_t reg, uint32_t value) { return Op(kLoadLong, {reg}).Word(value); }
    void Patch(uint32_t at, uint32_t word) { std::memcpy(bytes.data() + at, &word, 4); }
};

// A script file of one track per entry, registered with the manager. The bytes stay for the program's life.
inline void AddScript(uint32_t trackId, const Code &code)
{
    auto *const data = new std::vector<uint8_t>(code.bytes);
    auto *const block = new cHitTrackDataBlock;
    block->AddRef();
    block->SetData(data->data(), static_cast<uint32_t>(data->size()));
    block->AddTrack(trackId, 0);
    World().AddTrackData(block);
    block->Release();
}

class Completion final : public cIGZSndCompletionFunctionObject {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    void OnSoundComplete(cIGZUnknown *) override { Log("complete"); }
    uint32_t mRefs = 0;
};

inline cHitTrackPlayer *MakePlayer(uint32_t trackId, std::initializer_list<std::pair<uint32_t, uint32_t>> properties = {})
{
    World();
    auto *const definition = new cHitPropertySetTrackResource({cHitPropertySetTrackResource::kTextType, 1, trackId, 0});
    definition->AddRef();
    definition->SetNumber(::hit::kTrackDataSource, trackId);
    for (const auto &[property, value] : properties) definition->SetNumber(property, value);
    auto *const player = new cHitTrackPlayer;
    player->AddRef();
    Check(player->SetPropertySet(static_cast<cGZPropertySetUint32 *>(definition)), "the definition is taken");
    definition->Release();
    return player;
}

inline uint32_t Reg(cHitTrackPlayer *player, uint32_t id) { return player->GetRegister(id); }

template <size_t N> void Registers(cHitTrackPlayer *player, const uint8_t (&ids)[N], const int32_t (&expected)[N])
{
    for (size_t i = 0; i < N; ++i)
        if (static_cast<int32_t>(Reg(player, ids[i])) != expected[i]) {
            char what[32];
            std::snprintf(what, sizeof(what), "register 0x%02x", ids[i]);
            Equal(what, Reg(player, ids[i]), static_cast<uint32_t>(expected[i]));
        }
}

inline void Arithmetic()
{
    Code c;
    c.Load(V1, 100).Op(kLoadByte, {V2, 7});
    c.Op(kSet, {V3, V1}).Op(kAdd, {V3, V2});       // 107
    c.Op(kSet, {V4, V1}).Op(kSub, {V4, V2});       // 93
    c.Op(kSet, {V5, V1}).Op(kMul, {V5, V2});       // 700
    c.Op(kSet, {V6, V1}).Op(kDiv, {V6, V2});       // 14
    c.Op(kSet, {V7, V1}).Op(kXor, {V7, V2}).Op(kOr, {V7, V3}); // (100^7)|107 = 0x6b
    c.Load(V8, static_cast<uint32_t>(-40)).Op(kAbsolute, {V8}).Op(kIncrement, {V8}).Op(kIncrement, {V8})
        .Op(kDecrement, {V8}); // 41
    c.Op(kCallback, {V3, V4}).Op(kCallback, {V5, V6}).Op(kCallback, {V7, V8});
    c.Op(kMax, {V5}).Word(512).Op(kMin, {V6}).Word(20); // 512, 20
    c.Op(kSet, {V1, V2}).Op(kAnd, {V1, V3});            // ORIGINAL-BUG: And answers "greater": 7 > 107 is 0
    c.Op(kNot, {V1}).Op(kNand, {V2, V3}).Op(kNor, {V4, V1}); // 1, 0, 0
    c.Op(kSet, {V2, V5}).Op(kLess, {V2, V6}).Op(kSet, {V3, V5}).Op(kGreater, {V3, V6}); // 0, 1
    c.Load(V6, 10).Load(V7, 1000).Op(kRandom, {V8, V6, V7});
    c.Op(kEnd);
    AddScript(0x1001, c);

    gLog.clear();
    cHitTrackPlayer *const player = MakePlayer(0x1001);
    Check(player->Start(), "starts");
    player->Update(20);
    Registers(player, {V1, V2, V3, V4, V5, V8}, {1, 0, 1, 0, 512, 13});
    Text("events", gLog.c_str(), "callback 107 93;callback 700 14;callback 107 41;");
    Equal("failed", player->HasFailed(), false);
    player->Release();
}

// Every conditional jump over three comparisons, a counted loop and a call.
inline void Branches()
{
    Code c;
    c.Load(V1, 0).Load(V2, 0).Load(V3, 5);
    // The loop: V1 counts to 5, V2 sums 1..5 through a subroutine.
    c.Op(kSetLoop).Op(kIncrement, {V1});
    c.Op(kCall);
    const uint32_t call = c.At();
    c.Word(0);
    c.Op(kCompare, {V1, V3}).Op(kJumpGreaterEqual);
    const uint32_t done = c.At();
    c.Word(0).Op(kLoop);
    c.Patch(call, c.At());
    c.Op(kAdd, {V2, V1}).Op(kReturn);
    c.Patch(done, c.At());

    // For -1, 0 and 1 compared with 0, the jumps taken set bits of V4.
    c.Load(V4, 0);
    for (int32_t value = -1; value <= 1; ++value) {
        c.Load(V5, static_cast<uint32_t>(value)).Load(V6, 0);
        uint32_t bit = 0;
        for (const uint8_t jump : {kJumpEqual, kJumpNotEqual, kJumpGreater, kJumpLess, kJumpGreaterEqual, kJumpLessEqual}) {
            c.Op(kAdd, {V4, V4}).Op(kCompare, {V5, V6}).Op(jump);
            const uint32_t taken = c.At();
            c.Word(0).Op(kJump);
            const uint32_t skip = c.At();
            c.Word(0);
            c.Patch(taken, c.At());
            c.Op(kIncrement, {V4});
            c.Patch(skip, c.At());
            ++bit;
        }
    }
    // TestRange: ORIGINAL-BUG, "equal" means outside.
    c.Load(V5, 50).Load(V6, 10).Load(V7, 40).Op(kTestRange, {V5, V6, V7}).Load(V8, 0).Op(kJumpEqual);
    const uint32_t outside = c.At();
    c.Word(0).Op(kEnd);
    c.Patch(outside, c.At());
    c.Load(V8, 1).Op(kEnd);
    AddScript(0x1002, c);

    cHitTrackPlayer *const player = MakePlayer(0x1002);
    Check(player->Start(), "starts");
    player->Update(20);
    // -1: ne, lt, le = 010101; 0: eq, ge, le = 100011; 1: ne, gt, ge = 011010
    Registers(player, {V1, V2, V4, V8}, {5, 15, 0b010101'100011'011010, 1});
    player->Release();
}

// Waits count down by the update's ticks; a wait on a condition polls every two ticks.
inline void Waits()
{
    Code c;
    c.Load(V1, 0).Load(V2, 100).Load(V3, 3);
    c.Op(kCallback, {V1, V2}).Op(kWait, {V2});
    c.Op(kCallback, {V1, V3});
    c.Op(kSetLoop).Op(kIncrement, {V1}).Op(kWait, {V3}).Op(kCompare, {V1, V3}).Op(kJumpLess);
    const uint32_t again = c.At();
    c.Word(0).Op(kWaitGreaterEqual, {V4, V3}).Op(kCallback, {V1, V4}).Op(kEnd);
    c.Patch(again, c.At());
    c.Op(kLoop);
    AddScript(0x1003, c);

    gLog.clear();
    cHitTrackPlayer *const player = MakePlayer(0x1003);
    Completion completion;
    player->SetCompletionFunction(&completion);
    Check(player->Start(), "starts");
    std::string steps;
    for (int tick = 0; tick < 10; ++tick) {
        if (tick == 8) player->SetRegister(V4, 7, false);
        player->Update(tick == 1 ? 60 : 40);
        steps += std::to_string(Reg(player, V1)) + (player->IsPlaying() ? "+ " : "- ");
    }
    Text("V1 and playing after each update", steps.c_str(), "0+ 0+ 1+ 2+ 3+ 3+ 3+ 3+ 3- 3- ");
    Text("events", gLog.c_str(), "callback 0 100;callback 0 3;callback 3 7;unlisten;complete;");
    player->ClearCompletionFunction();
    Equal("completion references", completion.mRefs, 0u);
    player->Release();
}

// The script sets volume, pan and pitch; the fade registers move the volume by its speed per second.
inline void FadesAndSetters()
{
    Code c;
    c.Load(::hit::kRegExternalPan, 0x300).Load(::hit::kRegPitch, 0x1234).Load(::hit::kRegVolume, 1000);
    c.Load(0x27, 100).Load(0x28, ::hit::kVolume).Load(0x29, 1500).Op(kLoadByte, {::hit::kRegFadeOn, 1});
    c.Load(V1, 10000).Op(kWait, {V1}).Op(kEnd);
    AddScript(0x1004, c);

    cHitTrackPlayer *const player = MakePlayer(0x1004, {{::hit::kExternalVolume, 0x400}});
    Check(player->Start(), "starts");
    player->Update(0);
    std::string volumes;
    for (int i = 0; i < 8; ++i) {
        player->Update(100);
        volumes += std::to_string(Reg(player, ::hit::kRegVolume)) + (player->IsFading() ? "+ " : "- ");
    }
    Text("volume by tenths of a second", volumes.c_str(), "850+ 700+ 550+ 400+ 250+ 100+ 100- 100- ");
    Equal("pan", player->GetPan(), 0x300u);
    Equal("pitch", player->UnidentifiedSlot26(), 0x1234u);
    Equal("volume set by the caller", player->GetVolume(), 0x400u);
    player->SetVolume(77);
    player->SetPan(5);
    Equal("volume", player->GetVolume(), 77u);
    Equal("pan", player->GetPan(), 5u);
    float x, y, z;
    player->SetPosition(1.9f, -2.9f, 30.0f);
    player->GetPosition(&x, &y, &z);
    Check(x == 1.0f && y == -2.0f && z == 30.0f, "positions are whole numbers");
    player->Finish();
    Equal("fade off after finish", player->IsFading(), false);
    player->Release();

    // A fade-in starts at silence and reaches the volume after its time.
    cHitTrackPlayer *const faded = MakePlayer(0x1004, {{::hit::kVolume, 0x400}, {::hit::kFadeInTime, 500}, {::hit::kStartDelay, 100000}});
    Check(faded->Start(), "starts");
    Equal("volume at start", faded->GetRegister(::hit::kVolume), 0u);
    std::string rise;
    for (int i = 0; i < 6; ++i) {
        faded->Update(100);
        rise += std::to_string(faded->GetRegister(::hit::kVolume)) + ' ';
    }
    Text("fade in", rise.c_str(), "204 408 612 816 1020 1024 ");
    faded->Finish();
    faded->Release();
}

// A control group at volume 0 stops its tracks from starting; a script's sequence group admits one track at a time; an
// illegal instruction fails nothing but is reported.
inline void GroupsAndErrors()
{
    HitMan &man = World();
    cIHitControlGroup *const group = man.GetControlGroup(7);
    Check(group == man.GetControlGroup(7) && group != man.GetControlGroup(8), "one group per id");
    Equal("full volume", group->AsSnd()->GetVolume(), cHitControlGroup::kFullVolume);
    Check(man.AddToControlGroup(7, 42), "a number in a group");

    Code c;
    c.Load(V1, 1).Load(V2, 55).Op(kSequenceGroupReturn, {V2}).Load(V3, 2000).Op(kWait, {V3}).Op(kEnd);
    AddScript(0x1005, c);
    group->AsSnd()->SetVolume(0);
    cHitTrackPlayer *const muted = MakePlayer(0x1005, {{::hit::kControlGroup, 7}});
    Check(muted->Start() && !muted->IsPlaying(), "a muted group's track does not run");
    group->AsSnd()->SetVolume(cHitControlGroup::kFullVolume);

    cHitTrackPlayer *const first = MakePlayer(0x1005, {{::hit::kControlGroup, 7}});
    cHitTrackPlayer *const second = MakePlayer(0x1005);
    first->SetId(11);
    Check(first->Start() && second->Start(), "both start");
    first->Update(20);
    second->Update(20);
    Check(first->IsPlaying() && !second->IsPlaying(), "the group's second track ends at once");
    cIGZSnd *held = nullptr;
    Check(man.GetSequenceGroupTrack(55, &held) && held == first->AsSnd(), "the first holds the group");

    Code ask;
    ask.Load(V1, 55).Op(kSequenceGroupTrackId, {V1, V2}).Op(0x1a).Op(kEnd);
    AddScript(0x1006, ask);
    gReports.clear();
    cHitTrackPlayer *const third = MakePlayer(0x1006);
    Check(third->Start(), "starts");
    third->Update(20);
    Equal("the group's track", Reg(third, V2), first->GetId());
    Text("reports", gReports.c_str(), "Illegal Instruction;");
    first->Finish();
    man.SetSequenceGroupTrack(55, nullptr);
    muted->Release();
    first->Release();
    second->Release();
    third->Release();
}

inline void Ducking()
{
    HitMan &man = World();
    man.ClearDucking();
    cHitControlGroup *const a = new cHitControlGroup(1), *const b = new cHitControlGroup(2);
    Equal("nothing ducks", man.GetHighestDuckPriority(), 0u);
    man.Duck(a->AsSnd(), 10);
    man.Duck(b->AsSnd(), 30);
    Equal("highest", man.GetHighestDuckPriority(), 30u);
    Equal("global", man.GetGlobal(::hit::kRegDuckPriority), 30u);
    man.Duck(b->AsSnd(), 0);
    Equal("highest without the second", man.GetHighestDuckPriority(), 10u);
    Equal("first", man.GetDuckPriority(a->AsSnd()), 10u);
    man.Reset();
    Equal("cleared", man.GetGlobal(::hit::kRegDuckPriority), 0u);
    Check(man.SetGlobal(0x1234, 99), "set");
    Equal("global", man.GetGlobal(0x1234), 99u);
    Equal("unset global", man.GetGlobal(0x1235), 0u);
    delete a;
    delete b;
}

// The manager's own error handler ends the track as failed: here after 100 instructions without a wait.
inline void DefaultErrorHandler()
{
    Code c;
    for (int i = 0; i < 200; ++i) c.Op(kIncrement, {V1});
    c.Op(kEnd);
    AddScript(0x1007, c);
    HitMan &man = World();
    gReports.clear();
    cHitTrackPlayer *const reported = MakePlayer(0x1007);
    Check(reported->Start(), "starts");
    reported->Update(20);
    Equal("a recorded report does not stop it", Reg(reported, V1), 200u);
    Check(!reported->HasFailed() && !gReports.empty(), "reported");

    man.SetErrorFunction(&FailTrack);
    cHitTrackPlayer *const failed = MakePlayer(0x1007);
    Check(failed->Start(), "starts");
    failed->Update(20);
    Equal("instructions run", Reg(failed, V1), 102u);
    Check(failed->HasFailed() && !failed->IsPlaying(), "failed and stopped");
    man.SetErrorFunction(RecordReport);
    reported->Release();
    failed->Release();
}

// The track definition's text form: read, then written back.
inline void TrackResourceText()
{
    World();
    const char text[] = "TKDT,2,name,0x1234,0xabc,1,40,7,,1,4,0,50,1,200,0x55,,0x66,,10,20,30,2,3,100,900,0x3f,0,1,ETKD";
    Tape tape({text, text + sizeof(text) - 1});
    auto *const track = new cHitPropertySetTrackResource({cHitPropertySetTrackResource::kTextType, 2, 0x9999, 0});
    track->AddRef();
    Check(track->Read(tape.In(), 0, 0), "reads");
    const auto value = [&](uint32_t property) {
        gz::AnyUint32 number(0xdeaddead);
        track->GetPropertyValue(&property, &number);
        return number.mValue;
    };
    Equal("patch", value(::hit::kPatch), 0x1234u);
    Equal("script", value(::hit::kTrackDataSource), 0xabcu);
    Equal("priority", value(::hit::kPriority), 40u);
    Equal("control group", value(::hit::kControlGroup), 7u);
    Equal("positional", value(::hit::kPlayIn3D), 1u);
    Equal("environment model: the 3D default", value(::hit::kEnvironmentModel), hittrack::kSem3dDefault);
    Equal("own sound", value(hittrack::kOwnSound), 0x9999u);
    Equal("empty field stays unset", value(::hit::kUnidentified25), 0xdeaddeadu);
    Tape written;
    Check(track->Write(written.Out(), 0, 0), "writes");
    written.mBytes.push_back(0);
    Text("text form", reinterpret_cast<const char *>(written.mBytes.data()), "TKDT,2,,0x00001234,0x00000abc,1,40,7,,1,4,0x7dcded3d,50,1,200,0x00000055,,0x00000066,,10,20,30,2,3,100,900,63,0,1,,ETKD");
    track->Release();

    // A track that would play itself is refused.
    const char self[] = "TKDT,2,x,0x9999,ETKD";
    Tape again({self, self + sizeof(self) - 1});
    auto *const own = new cHitPropertySetTrackResource({cHitPropertySetTrackResource::kTextType, 2, 0x9999, 0});
    own->AddRef();
    Check(!own->Read(again.In(), 0, 0), "a self-playing track is refused");
    own->Release();
}

// A script file's table of tracks, and the manager's lookups.
inline void TrackData()
{
    HitMan &man = World();
    Code c;
    c.Op(kEnd).Op(kEnd).Op(kEnd);
    AddScript(0x2000, c);
    cIHitTrackDataBlock *block = nullptr;
    int32_t offset = -1;
    Check(man.FindTrack(0x2000, &block, &offset) && offset == 0 && block->GetSize() == 3, "found");
    Check(!man.FindTrack(0x2fff, &block, &offset), "unknown track");
    Check(man.GetTrackAddress(0x2000) == block->GetBase(), "address");
    Check(man.GetTrackAddress(0x2fff) == nullptr, "no address");
    Check(block->AddTrack(0x2001, 2), "add");
    Equal("second track", man.GetTrackAddress(0x2001) - block->GetBase(), 2);
    Check(man.RemoveTrackData(block) && !man.FindTrack(0x2000, &block, &offset), "removed");
}

inline void RunAll()
{
    Run("hit.register_arithmetic", Arithmetic);
    Run("hit.branches_loops_calls", Branches);
    Run("hit.waits_and_events", Waits);
    Run("hit.fades_volume_pan_pitch", FadesAndSetters);
    Run("hit.groups_and_errors", GroupsAndErrors);
    Run("hit.ducking_and_globals", Ducking);
    Run("hit.default_error_handler", DefaultErrorHandler);
    Run("hit.track_resource_text", TrackResourceText);
    Run("hit.track_data_lookup", TrackData);
}

} // namespace golden::hit
