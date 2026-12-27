#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSUserToolUndoable;

// Sound key globals initialized by StaticInit.cpp (ui_undo, ui_redo, ui_object_buy, ui_object_sell).
TS2_OWNED_STATIC(uint32_t, 10de544); // ui_undo
TS2_OWNED_STATIC(uint32_t, 10de548); // ui_redo
TS2_OWNED_STATIC(uint32_t, 10de5d4); // ui_object_buy
TS2_OWNED_STATIC(uint32_t, 10de5d8); // ui_object_sell

// cITSUserToolUndoManager (vtable 0xdfb7d4, 11 slots, iid 0xa9a7399b).
class cITSUserToolUndoManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xa9a7399b;

    virtual void CreateUndoable(uint32_t clsid, cITSUserToolUndoable **out) = 0; // 3 (0x77478d, ret 8)
    virtual void PushAndDo(cITSUserToolUndoable *undoable) = 0;                  // 4 (0x774994, ret 4)
    virtual void Undo() = 0;                                                     // 5 (0x774aa7, ret 0)
    virtual void Redo() = 0;                                                     // 6 (0x774893, ret 0)
    virtual void ClearAll() = 0;                                                 // 7 (0x7747b3, ret 0)
    virtual bool CanUndo() = 0;                                                  // 8 (0x774783, ret 0)
    virtual bool CanRedo() = 0;                                                  // 9 (0x774779, ret 0)
    virtual ~cITSUserToolUndoManager() = default;                                // 10 (0x77475a, ret 4)
};

// cTSUserToolUndoManager (vtable 0xdfb7d4, 11 slots, 0x20 bytes): manages the Build/Buy undo & redo stacks.
class cTSUserToolUndoManager : public cITSUserToolUndoManager {
public:
    static constexpr uint32_t kVTable = 0xdfb7d4; // 11 slots

    cTSUserToolUndoManager();           // 0x7746ed
    ~cTSUserToolUndoManager() override; // 0x774712 (deleting dtor slot 10: 0x77475a)

    // cIGZUnknown (slots 0..2)
    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0x774861
    uint32_t AddRef() override;                             // 1: shared 0x148fb0
    uint32_t Release() override;                            // 2: shared 0x1aafb0

    // cITSUserToolUndoManager (slots 3..9)
    void CreateUndoable(uint32_t clsid, cITSUserToolUndoable **out) override; // 3: 0x77478d
    void PushAndDo(cITSUserToolUndoable *undoable) override;                  // 4: 0x774994
    void Undo() override;                                                     // 5: 0x774aa7
    void Redo() override;                                                     // 6: 0x774893
    void ClearAll() override;                                                 // 7: 0x7747b3
    bool CanUndo() override;                                                  // 8: 0x774783
    bool CanRedo() override;                                                  // 9: 0x774779

    // Private helpers (0x7747c3, 0x774914, 0x774954)
    void PostUndoMessage(uint32_t eventKind, uint32_t actionType, uint32_t subType); // 0x7747c3
    void ClearRedoStack();                                                           // 0x774914
    void ClearUndoStack();                                                           // 0x774954

    uint32_t mRefCount;                              // +0x04
    std::vector<cITSUserToolUndoable *> mUndoStack;  // +0x08
    std::vector<cITSUserToolUndoable *> mRedoStack;  // +0x14
};
static_assert(offsetof(cTSUserToolUndoManager, mRefCount) == 0x04, "mRefCount offset");
static_assert(offsetof(cTSUserToolUndoManager, mUndoStack) == 0x08, "mUndoStack offset");
static_assert(offsetof(cTSUserToolUndoManager, mRedoStack) == 0x14, "mRedoStack offset");
static_assert(sizeof(cTSUserToolUndoManager) == 0x20, "cTSUserToolUndoManager size");

struct cTSUserToolUndoManagerAdapters {
    static cTSUserToolUndoManager *__fastcall Construct(cTSUserToolUndoManager *self, void *);
    static void __fastcall Destruct(cTSUserToolUndoManager *self, void *);
    static cTSUserToolUndoManager *__fastcall DeletingDestructor(cTSUserToolUndoManager *self, void *,
                                                                 uint32_t flags);
    static bool __fastcall QueryInterface(cTSUserToolUndoManager *self, void *, uint32_t iid, void **out);
    static void __fastcall CreateUndoable(cTSUserToolUndoManager *self, void *, uint32_t clsid,
                                          cITSUserToolUndoable **out);
    static void __fastcall PushAndDo(cTSUserToolUndoManager *self, void *, cITSUserToolUndoable *undoable);
    static void __fastcall Undo(cTSUserToolUndoManager *self, void *);
    static void __fastcall Redo(cTSUserToolUndoManager *self, void *);
    static void __fastcall ClearAll(cTSUserToolUndoManager *self, void *);
    static bool __fastcall CanUndo(cTSUserToolUndoManager *self, void *);
    static bool __fastcall CanRedo(cTSUserToolUndoManager *self, void *);
};
