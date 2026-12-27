#pragma once
// A scene for the difftests of the pet dialogs (lane 261226o): a dialog bound to an object, whose window comes and goes.
// Showing the dialog and closing it are cTSWinProcBaseObjectDialog's, tested in tests/ui_game_hub_bases.cpp.
#include "ui_pet_dialogs_fx.h"

#include "ts/cTSObject.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <memory>
#include <string>
#include <utility>

namespace clothing_test {

template <class T> struct DialogScene : PetScene<T> {
    TSObjectWordArray array; // the bound object's, that the dialogs read and write
    bool hasArray = true;
    std::unique_ptr<TallTable> boundTable;
    static inline DialogScene *sSelf = nullptr;

    DialogScene(difftest::Context &context, int whichSide, bool directRoute, const Entry &constructor, const Entry &destructor,
                void (*before)(World &) = nullptr) // what the constructor asks for
        : PetScene<T>(context, whichSide, directRoute, destructor)
    {
        sSelf = this;
        {
            const InFake inFake;
            using Fn = void *(__fastcall *)(void *, void *, int32_t);
            const Fn getArray = [](void *, void *, int32_t which) -> void * {
                Log("GetCinematicTarget(" + N(int16_t(which)) + ")");
                return sSelf->hasArray ? &sSelf->array : nullptr;
            };
            boundTable = std::make_unique<TallTable>(
                this->boundObject, std::initializer_list<std::pair<int, void *>>{
                                       {SlotOf(&cITSObject::GetCinematicTarget), reinterpret_cast<void *>(getArray)}});
            this->names[&array] = "array";
            if (before != nullptr) before(*this);
        }
        this->Make(constructor);
    }
    ~DialogScene() { sSelf = nullptr; }
    void Finish()
    {
        std::string text = "array";
        for (const int16_t id : array) text += " " + N(id);
        Log(text);
        TSObjectWordArray().swap(array);
        PetScene<T>::Finish();
    }

    void BindTo(Thing *object, Thing *target)
    {
        this->d->mObject = object != nullptr ? object->get() : nullptr;
        this->d->mTarget = target != nullptr ? reinterpret_cast<cTSObject *>(target->get()) : nullptr;
    }
    void Comes(const Entry &onGenMessage5)
    {
        WindowMessage message = Message(0);
        this->CallBool("comes", onGenMessage5, this->window.get(), &message);
    }
    void Send(const char *what, const Entry &entry, uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0, uint32_t param3 = 0)
    {
        WindowMessage message = Message(id, param1, param2, param3);
        this->CallBool(what, entry, this->window.get(), &message);
    }
    std::string DialogText() const
    {
        return "window " + Tag(this->d->mWindow.mObject) + " state " + N(this->d->mState) + " target " +
               Tag(this->d->mTarget) + " object " + Tag(this->d->mObject);
    }
};

// A dialog's three vtables, its interfaces and its script.
template <class S> void AskDialog(S &s, const Entry &query, const Entry &script, uint32_t iid, int face)
{
    using T = std::remove_pointer_t<decltype(s.d)>;
    LogTables(s, {{0u, T::kOriginalVTable},
                  {0xcu, T::kOriginalObjectDialogVTable},
                  {uint32_t(face), T::kOriginalFaceVTable}});
    for (const uint32_t asked : {1u, iid, cITSObjectDialog::kIID, 0xdeadbeefu})
        AskInterface(s, query, asked, {0xc, face}, asked != 1);
    Log("script " + Hex(s.template Call<uint32_t>(script)));
}

// The factory: the face with the dialog's own interface, not counted.
template <class T, class Face> void Creates(difftest::Context &ctx, uint32_t rva, Face *(__cdecl *create)(), int face)
{
    EachSide(ctx, "Create", [&](World &world, Pets &) {
        const auto side = world.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        auto *const made = reinterpret_cast<uint8_t *>(SideOf(world, rva, create)()) - face;
        for (const auto &[offset, table] : {std::pair{0u, T::kOriginalVTable}, {0xcu, T::kOriginalObjectDialogVTable},
                                            {uint32_t(face), T::kOriginalFaceVTable}})
            Log("table " + Hex(table) + " " + N(vtpair::IsTableOf(vtpair::WordAt(made, offset), side, table)));
        Log("counted " + N(int32_t(vtpair::WordAt(made, 4))));
        cc_test::CallSlot<uint32_t>(made, 1);
        cc_test::CallSlot<uint32_t>(made, 2); // the last one gives it back
        Log("counts " + world.CountsText());
    });
}

} // namespace clothing_test
