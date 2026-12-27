#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cIGZMessageServer;

// cIGZWinKeyAccelerator (IID 0xe2c1b3c4): maps packed virtual-key + modifier + key-up combinations to
// cGZMessage payloads and dispatches matching window key events to the message server.
//
// Packed key bit layout:
//   bits  0..15: Win32 virtual key code (e.g. VK_RETURN = 0x0d, 'A' = 0x41, VK_F1 = 0x70)
//   bit  16    : Shift modifier   (0x00010000)
//   bit  17    : Control modifier (0x00020000)
//   bit  18    : Alt modifier     (0x00040000)
//   bit  28    : Key-up flag      (0x10000000; 0 = key-down, 1 = key-up)
//
// Slot order matches cRZWinKeyAccelerator's vtable 0xe5acf0 (16 slots; slot 15 is the deleting destructor).
class cIGZWinKeyAccelerator : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xe2c1b3c4;

    virtual bool Init() = 0;                                                                   // slot 3
    virtual bool Shutdown() = 0;                                                               // slot 4
    virtual bool AddKey(uint32_t keyCombination, const cGZMessage &message) = 0;               // slot 5
    virtual bool AddKeyMessageId(uint32_t keyCombination, uint32_t messageId) = 0;             // slot 6
    virtual bool RemoveKey(uint32_t keyCombination) = 0;                                       // slot 7
    virtual bool IsKeyAccelerated(uint32_t keyCombination, bool matchModifiers,
                                  bool matchKeyUp) = 0;                                        // slot 8
    virtual bool TranslateKeyToMessage(uint32_t keyCode, uint32_t modifiers, bool isKeyDown,
                                       cGZMessage *outMessage) = 0;                            // slot 9
    virtual bool TranslateKeyToMessageId(uint32_t keyCode, uint32_t modifiers, bool isKeyDown,
                                         uint32_t *outMessageId) = 0;                          // slot 10
    virtual bool TranslateMessageToMessage(const WindowMessage &inMessage,
                                           cGZMessage *outMessage) = 0;                        // slot 11
    virtual bool TranslateMessageToMessageId(const WindowMessage &inMessage,
                                             uint32_t *outMessageId) = 0;                      // slot 12
    virtual uint32_t GetKeysForMessage(uint32_t messageId, uint32_t *outKeys,
                                       uint32_t *inOutCount) = 0;                              // slot 13
    virtual bool ProcessKeyMessage(const WindowMessage &inMessage) = 0;                        // slot 14
    virtual ~cIGZWinKeyAccelerator() = default;                                                // slot 15
};

// cRZWinKeyAccelerator (standalone shape, 0x18 bytes, /O1, game vtable 0xe5acf0, CLSID 0x42e967be).
// Created only by COM factory 0x92f7ac (registered in COMDirectorData.cpp), which constructs via 0x96ef85.
// Hooking 0x92f7ac to Create() puts our vtable on every live instance; the original constructor, destructor,
// DeleteSelf helper (0x96efd5), and all 15 own vtable slots are unreachable and trapped.
class cRZWinKeyAccelerator : public cIGZWinKeyAccelerator {
public:
    static constexpr uint32_t kOriginalVTable = 0xe5acf0;
    static constexpr uint32_t kClsid = 0x42e967be;
    static constexpr uint32_t kSize = 0x18;

    static constexpr uint32_t kModifierShift = 0x00010000u;
    static constexpr uint32_t kModifierControl = 0x00020000u;
    static constexpr uint32_t kModifierAlt = 0x00040000u;
    static constexpr uint32_t kModifierMask = 0x00070000u;
    static constexpr uint32_t kKeyUpFlag = 0x10000000u;

    static const void *OwnVTable();

    cRZWinKeyAccelerator();           // 0x96ef85
    ~cRZWinKeyAccelerator() override; // 0x96efa6; slot 15 deleting destructor 0x96efb6

    cRZWinKeyAccelerator(const cRZWinKeyAccelerator &) = delete;
    cRZWinKeyAccelerator &operator=(const cRZWinKeyAccelerator &) = delete;

    // 0x92f7ac (__cdecl): COM class factory for CLSID 0x42e967be.
    static cRZWinKeyAccelerator *__cdecl Create();

    bool QueryInterface(uint32_t riid, void **out) override;                                   // slot 0, 0x96f11b
    uint32_t AddRef() override;                                                                // slot 1, folded 0x148fb0
    uint32_t Release() override;                                                               // slot 2, 0x96f1b6
    bool Init() override;                                                                      // slot 3, 0x96f04f
    bool Shutdown() override;                                                                  // slot 4, 0x96f1cb
    bool AddKey(uint32_t keyCombination, const cGZMessage &message) override;                  // slot 5, 0x96f153
    bool AddKeyMessageId(uint32_t keyCombination, uint32_t messageId) override;                // slot 6, 0x96f18f
    bool RemoveKey(uint32_t keyCombination) override;                                          // slot 7, 0x96f2fb
    bool IsKeyAccelerated(uint32_t keyCombination, bool matchModifiers,
                          bool matchKeyUp) override;                                           // slot 8, 0x96f084
    bool TranslateKeyToMessage(uint32_t keyCode, uint32_t modifiers, bool isKeyDown,
                               cGZMessage *outMessage) override;                               // slot 9, 0x96f28e
    bool TranslateKeyToMessageId(uint32_t keyCode, uint32_t modifiers, bool isKeyDown,
                                 uint32_t *outMessageId) override;                             // slot 10, 0x96f252
    bool TranslateMessageToMessage(const WindowMessage &inMessage,
                                   cGZMessage *outMessage) override;                           // slot 11, 0x96f222
    bool TranslateMessageToMessageId(const WindowMessage &inMessage,
                                     uint32_t *outMessageId) override;                         // slot 12, 0x96f1ec
    uint32_t GetKeysForMessage(uint32_t messageId, uint32_t *outKeys,
                               uint32_t *inOutCount) override;                                 // slot 13, 0x96efe8
    bool ProcessKeyMessage(const WindowMessage &inMessage) override;                           // slot 14, 0x96f0d7

    // 0x96efd5: called by Release() when the refcount reaches 0; calls Shutdown() and delete this.
    void DeleteSelf();

    uint32_t mRefCount = 0;                           // +0x04
    bool mInitialized = false;                        // +0x08
    std::map<uint32_t, cGZMessage> mAccelerators;     // +0x0c
    cIGZMessageServer *mMessageServer = nullptr;      // +0x14
};

static_assert(sizeof(cRZWinKeyAccelerator) == cRZWinKeyAccelerator::kSize, "cRZWinKeyAccelerator size");
static_assert(offsetof(cRZWinKeyAccelerator, mRefCount) == 0x04, "cRZWinKeyAccelerator::mRefCount offset");
static_assert(offsetof(cRZWinKeyAccelerator, mInitialized) == 0x08, "cRZWinKeyAccelerator::mInitialized offset");
static_assert(offsetof(cRZWinKeyAccelerator, mAccelerators) == 0x0c, "cRZWinKeyAccelerator::mAccelerators offset");
static_assert(offsetof(cRZWinKeyAccelerator, mMessageServer) == 0x14, "cRZWinKeyAccelerator::mMessageServer offset");

extern "C" const OwnedVTable ts2_cRZWinKeyAccelerator_vftable;
inline const void *cRZWinKeyAccelerator::OwnVTable() { return &ts2_cRZWinKeyAccelerator_vftable; }
