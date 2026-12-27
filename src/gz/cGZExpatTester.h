#pragma once
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cIGZExpatXmlParser.h"

#include <cstddef>
#include <cstdint>

// cGZExpatTester (0x1c bytes; RVAs 1.18.0.187): the framework's own try-out of its expat parser: a handler of every kind that
// takes whatever it is given into a string, does nothing with it and lets the parser go on. A class of
// cGZExpatCOMDirector's table; nothing in the game asks for it.
//
// Faces (RTTI order): the content handler at +0 (vtable 0xda2484, 14 slots: the interface's 12, the deleting destructor and
// one of its own), comment +4 (0xda24c0), default +8 (0xda24d4), DTD +0xc (0xda24e8), external entity reference +0x10
// (0xda24fc), processing instruction +0x14 (0xda2510).
class cGZExpatTester : public cIGZExpatContentHandler,
                       public cIGZExpatCommentHandler,
                       public cIGZExpatDefaultHandler,
                       public cIGZExpatDtdHandler,
                       public cIGZExpatExternalEntityReferenceHandler,
                       public cIGZExpatProcessingInstructionHandler {
public:
    static constexpr uint32_t kVTable = 0xda2484;
    static constexpr uint32_t kCommentVTable = 0xda24c0;
    static constexpr uint32_t kDefaultVTable = 0xda24d4;
    static constexpr uint32_t kDtdVTable = 0xda24e8;
    static constexpr uint32_t kExternalEntityVTable = 0xda24fc;
    static constexpr uint32_t kProcessingInstructionVTable = 0xda2510;
    static constexpr uint32_t kSize = 0x1c;

    static const void *OwnVTable();
    static const void *OwnCommentVTable();
    static const void *OwnDefaultVTable();
    static const void *OwnDtdVTable();
    static const void *OwnExternalEntityVTable();
    static const void *OwnProcessingInstructionVTable();

    // What QueryInterface knows besides cIGZUnknown.
    static constexpr uint32_t kContentHandlerIid = 0x4b6b9c9b;
    static constexpr uint32_t kCommentHandlerIid = 0x6b6b9ca9;
    static constexpr uint32_t kDefaultHandlerIid = 0x6b6b9ca6;
    static constexpr uint32_t kDtdHandlerIid = 0x4b6b9ca3;
    static constexpr uint32_t kExternalEntityHandlerIid = 0x4b6b9c9f;
    static constexpr uint32_t kProcessingInstructionHandlerIid = 0x6b6b9cad;

    // 0x1ab28e: the COM class factory; null when the allocation fails.
    static cIGZExpatContentHandler *__cdecl Create();

    cGZExpatTester(); // 0x1ab1d0
    cGZExpatTester(const cGZExpatTester &) = delete;
    cGZExpatTester &operator=(const cGZExpatTester &) = delete;

    // cIGZUnknown, shared by the six faces.
    bool QueryInterface(uint32_t riid, void **ppv) override;     // 0, 0x1ac1d1
    uint32_t AddRef() override { return ++mRefCount; }           // 1 (folded 0x165e30)
    uint32_t Release() override;                                 // 2, 0x1ac25a

    // cIGZExpatContentHandler (+0).
    bool StartElement(const char *name, const char **attributes, uint32_t attributeCount,
                      uint32_t specifiedAttributeCount) override;                          // 3, 0x1ac165
    bool EndElement(const char *name) override;                                            // 4, 0x1ac0ad
    bool CharacterData(const char *text, uint32_t length) override;                        // 5, 0x1ac085
    bool StartCdataSection() override { return true; }                                     // 6 (folded 0x144910)
    bool EndCdataSection() override { return true; }                                       // 7 (folded 0x144910)
    bool UnidentifiedSlot8(uint32_t, uint32_t) override { return true; }                   // 8 (folded 0x1477b0)
    bool UnidentifiedSlot9(uint32_t) override { return true; }                             // 9 (folded 0x148260)
    bool InternalParsedEntityDecl(const char *name, const char *text) override;            // 10, 0x1ac115
    bool NotationDecl(const char *, const char *, const char *, const char *) override { return true; } // 11 (folded 0x1ac160)
    virtual ~cGZExpatTester() noexcept;                                                    // 12, 0x1ab200 (deleting 0x1ab24c)
    // Slot 13 (ret 0xc) is reached by no call.
    virtual bool Unidentified13(uint32_t, uint32_t, uint32_t) { return true; }             // 13 (folded 0x147a70)

    // The other handlers.
    bool Comment(const char *data) override;                                               // +4 slot 3 (0x1ac0ad)
    bool Default(const char *text, uint32_t length) override;                              // +8 slot 3, 0x1ac0d7
    bool UnparsedEntityDecl(const char *, const char *, const char *, const char *, const char *) override
    {
        return true; // +0xc slot 3 (folded 0x1ac110)
    }
    bool UnidentifiedExternalEntityReference(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override
    {
        return true; // +0x10 slot 3 (folded 0x1ac110)
    }
    bool ProcessingInstruction(const char *, const char *) override { return true; }       // +0x14 slot 3 (folded 0x1477b0)

    uint32_t mRefCount = 0; // +0x18
};
static_assert(offsetof(cGZExpatTester, mRefCount) == 0x18, "cGZExpatTester layout");
static_assert(sizeof(cGZExpatTester) == cGZExpatTester::kSize, "cGZExpatTester: 0x1c bytes");

extern "C" const OwnedVTable ts2_cGZExpatTester_Content_vftable;
extern "C" const OwnedVTable ts2_cGZExpatTester_Comment_vftable;
extern "C" const OwnedVTable ts2_cGZExpatTester_Default_vftable;
extern "C" const OwnedVTable ts2_cGZExpatTester_Dtd_vftable;
extern "C" const OwnedVTable ts2_cGZExpatTester_ExternalEntity_vftable;
extern "C" const OwnedVTable ts2_cGZExpatTester_ProcessingInstruction_vftable;
inline const void *cGZExpatTester::OwnVTable() { return &ts2_cGZExpatTester_Content_vftable; }
inline const void *cGZExpatTester::OwnCommentVTable() { return &ts2_cGZExpatTester_Comment_vftable; }
inline const void *cGZExpatTester::OwnDefaultVTable() { return &ts2_cGZExpatTester_Default_vftable; }
inline const void *cGZExpatTester::OwnDtdVTable() { return &ts2_cGZExpatTester_Dtd_vftable; }
inline const void *cGZExpatTester::OwnExternalEntityVTable() { return &ts2_cGZExpatTester_ExternalEntity_vftable; }
inline const void *cGZExpatTester::OwnProcessingInstructionVTable() { return &ts2_cGZExpatTester_ProcessingInstruction_vftable; }
