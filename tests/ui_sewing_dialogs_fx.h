#pragma once
// What the tests of the sewing machine's two dialogs (lane 261224zl: tests/ui_winproc_sew_clothing_dialog.cpp,
// tests/ui_winproc_custom_clothing_dialog.cpp) add to the clothing dialogs' world (tests/ui_clothing_dialogs_fx.h): the
// machine's arguments, its collection of skins, the question whether a sim is a Servo, and the tests of what the two
// dialogs have in common.
#include "ui_clothing_dialogs_fx.h"

#include "cas/cTSBinInfo.h"
#include "ui/MotiveSimKinds.h"

namespace clothing_test {

// A collection of the Create-a-Sim catalog. fakes: nTSCASCore::cITSBinInfo
struct BinThing : Thing {
    uint32_t typeMask = 0x80;
    BinThing() : Thing("bin")
    {
        faces[nTSCASCore::cITSBinInfo::kInterfaceId] = this;
        Get(&nTSCASCore::cITSBinInfo::GetTypeMask, [this] { return typeMask; });
    }
};

inline bool gIsServo = false;
inline bool __cdecl StandIsServo(cITSPerson *person)
{
    Log("IsServo(" + Tag(person) + ")");
    return gIsServo;
}

struct SewingStands : Stands {
    shape::StandIn servo{0x54b290, &IsServo, &StandIsServo};
    ~SewingStands() { gIsServo = false; }
};

template <class KeySet> std::string KeysOf(const KeySet &keys)
{
    std::string text = "{";
    for (const Key &key : keys) text += KeyText(&key) + " ";
    return text + "}";
}

template <class T> struct SewingScene : Scene<T> {
    BinThing bin;
    OutfitThing simOutfit{"simOutfit"}, modelOutfit{"modelOutfit"};
    int16_t machine[8] = {4, 21, 77, 23, 24, 25, 26, 27}; // the machine's arguments
    uint8_t operand[16] = {};                             // what the primitive hands Bind: the first local at +0xf

    SewingScene(difftest::Context &context, int whichSide, bool directRoute, const Entry &constructor,
                const Entry &destructor)
        : Scene<T>(context, whichSide, directRoute, constructor, destructor)
    {
        const InFake inFake;
        for (Thing *t : {static_cast<Thing *>(&bin), static_cast<Thing *>(&simOutfit), static_cast<Thing *>(&modelOutfit)})
            this->Know(*t);
        this->names[this->Face(8)] = "self+8";
        this->names[this->Face(0xc)] = "self+c";
        this->model.outfit = modelOutfit.get();
        this->target.Get(&cITSObject::GetArgument, [this](const uint32_t *a) {
            if (a[0] >= std::size(machine)) Log("target.GetArgument(" + Hex(a[0]) + ")");
            return a[0] < std::size(machine) ? uint32_t(uint16_t(machine[a[0]])) : 0u;
        });
    }
    void LogTables(const std::pair<uint32_t, uint32_t> (&faces)[3]) const
    {
        const auto which = this->side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        for (const auto &[offset, table] : faces)
            Log("table " + Hex(table) + " " + N(vtpair::IsTableOf(vtpair::WordAt(this->object, offset), which, table)));
    }
    void TakeWindow() { this->d->mWindow = this->window.template As<Win>(); }
    void TakeTarget() { this->d->mTarget = this->target.template As<cTSObject>(); }
    void OwnIt(uint32_t instance)
    {
        this->Counted([&] { this->d->mOwned.insert(SkinKeyOf(instance)); });
    }
    void AddProperty()
    {
        this->Counted([this] {
            this->d->mProperties.mProperties["a property with a long name"].FromChar("and a value longer than sixteen");
        });
    }
    void BindTo(const Entry &bind, uint8_t firstLocal = 2)
    {
        operand[0xf] = firstLocal;
        this->CallVoid("Bind", bind, U(this->handle.get()), U(operand));
    }
};

// ---- Tests of what the two dialogs have in common -------------------------------------------------------------------

// QueryInterface on the object and through its other faces.
template <class S> void AskEveryFace(S &s, const Entry &entry, uint32_t iid)
{
    const auto where = [&s](const void *out) {
        return out == &s ? std::string("untouched") : Hex(U(out) - U(s.object));
    };
    void *out = &s;
    s.CallBool("QueryInterface", entry, iid, &out);
    Log(where(out));
    s.CallBool("no out", entry, iid, static_cast<void **>(nullptr));
    for (const int face : {8, 0xc}) {
        out = &s;
        const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
        std::string counts;
        for (const int slot : {1, 1, 2}) counts += Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)) + " ";
        Log("face " + N(found) + where(out) + " counts " + counts);
    }
}

// The factory's object, and that its last reference destroys it.
template <class S, class Fn> void MadeByFactory(S &s, uint32_t rva, Fn ours, uint32_t faceTable)
{
    const Fn create = s.side == 0 ? s.ctx.template Original<Fn>(rva) : ours;
    const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
    void *made = nullptr;
    s.Counted([&] { made = create(); });
    Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(made, 0), side, faceTable)));
    Log("refs " + N(int32_t(vtpair::WordAt(static_cast<uint8_t *>(made) - 8, 4))));
    s.Counted([made] {
        cc_test::CallSlot<uint32_t>(made, 1);
        cc_test::CallSlot<uint32_t>(made, 2); // the last reference
    });
}

struct ObjectDialogEntries {
    const Entry &setTarget, &markClosed, &accept, &cancelChanges;
};
// The states the cITSObjectDialog face goes through, and slots 3, 4, 7 and 12 of it.
template <class S> void WalkStates(S &s, const ObjectDialogEntries &entries)
{
    const auto face = [&s] {
        Log("state " + Hex(cc_test::CallSlot<uint32_t>(s.Face(0xc), 7)) + " target " +
            Tag(reinterpret_cast<void *>(cc_test::CallSlot<uint32_t>(s.Face(0xc), 12))));
    };
    cc_test::CallSlot<void>(s.Face(0xc), 3, 7u); // two nops
    cc_test::CallSlot<void>(s.Face(0xc), 4, 7u);
    Log("slot 26 " + N(cc_test::CallSlot<bool>(s.object, 26, 1u, 2u)));
    s.d->mState = 3;
    s.CallVoid("SetTarget", entries.setTarget, U(s.target.get()));
    face();
    s.CallVoid("MarkClosed", entries.markClosed);
    face();
    s.d->mState = 3;
    s.CallVoid("Accept without a window", entries.accept);
    face();
    s.TakeWindow();
    s.d->mState = 3;
    s.CallVoid("Accept", entries.accept);
    face();
    s.d->mState = 3;
    s.CallBool("CancelChanges", entries.cancelChanges);
    face();
    s.d->mWindow = nullptr;
    s.CallBool("CancelChanges without a window", entries.cancelChanges);
}

// GetName's static in the image and its guard, put back afterwards (never destroyed: its text is the empty one inside it).
struct NameStatic {
    uint8_t *object, *guard;
    uint8_t savedObject[0x20], savedGuard[4];
    NameStatic(difftest::Context &ctx, uint32_t objectRva, uint32_t guardRva)
        : object(ctx.image.At<uint8_t>(objectRva)), guard(ctx.image.At<uint8_t>(guardRva))
    {
        std::memcpy(savedObject, object, sizeof savedObject);
        std::memcpy(savedGuard, guard, sizeof savedGuard);
    }
    ~NameStatic()
    {
        std::memcpy(object, savedObject, sizeof savedObject);
        std::memcpy(guard, savedGuard, sizeof savedGuard);
    }
};
template <class S> void AskName(S &s, const Entry &getName)
{
    cRZString *first = s.template Call<cRZString *>(getName);
    cRZString *second = s.template Call<cRZString *>(getName);
    Log("same " + N(first == second) + " text '" + first->ToChar() + "'");
}

// IsOwned: each word of the key counts.
template <class S> void AskOwned(S &s, const Entry &isOwned)
{
    for (const uint32_t instance : {0x21u, 0x11u, 0x31u}) s.OwnIt(instance);
    for (const uint32_t instance : {0x11u, 0x21u, 0x22u, 0x30u, 0x32u}) {
        for (int word = 0; word < 4; ++word) {
            uint32_t words[4];
            const Key exact = SkinKeyOf(instance);
            std::memcpy(words, &exact, 16);
            if (word != 2) words[word] ^= 1; // instances are varied above
            Log("key " + KeyText(words) + " " + N(s.template Call<bool>(isOwned, words)));
        }
    }
}

} // namespace clothing_test
