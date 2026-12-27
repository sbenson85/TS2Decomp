#pragma once
// cPropertySetUint32XmlReader (RTTI name): an expat content handler that turns elements into properties of a set with uint32
// keys. 0x38 bytes, /O1 (cPropertySetUint32XmlReader.size.cpp). RVAs 1.18.0.187. Lane 261226i.
//
// One property per element: its kind is the element's name (PropertyUint32String, PropertyUint32Uint32,
// PropertyUint32Float32), its key the CRC24 of the "Name" attribute, its value the "Value" attribute or else the element's
// text.
//
// Faces (RTTI order): cIGZExpatContentHandler (vtable 0xe8152c, 13 slots), +4 cIGZPropertySetUint32XmlReader (0xe81564, 4).
// Made only by the class factory 0xb2a2d5 (class 0xaba06ef4, cHitManCOMDirector's). The two tables are stored by the
// constructor and the destructor alone, so every slot is ours in effect through the factory.
//
// Dead code: nothing in the image asks for the class or its interface, and nothing gives a reader its set (slot 3 of
// the +4 face, the one place it could come in, is a stub that answers false). A property element without a set crashes,
// as in the original.
#include "gz/cIGZAny.h"
#include "gz/cIGZExpatXmlParser.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cIGZPropertySetUint32XmlReader : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcba0711a;

    // Slot 3's only body returns false (ret 8; folded 0x1474b0), and nothing calls it.
    virtual bool UnidentifiedSlot3(uint32_t a, uint32_t b) = 0;
};

class cPropertySetUint32XmlReader : public cIGZExpatContentHandler, public cIGZPropertySetUint32XmlReader {
public:
    static constexpr uint32_t kClassId = 0xaba06ef4;
    static constexpr uint32_t kVTable = 0xe8152c;       // the game's, +0
    static constexpr uint32_t kReaderVTable = 0xe81564; // +4
    static constexpr uint32_t kContentHandlerIid = 0x4b6b9c9b;

    static cIGZPropertySetUint32XmlReader *__cdecl Create(); // 0xb2a2d5

    cPropertySetUint32XmlReader(); // 0xb29f03
    cPropertySetUint32XmlReader(const cPropertySetUint32XmlReader &) = delete;
    cPropertySetUint32XmlReader &operator=(const cPropertySetUint32XmlReader &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **out) override; // 0xb2a606; +4 thunk 0xb2a664
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x145260
    uint32_t Release() override;                             // 0xb2a6c9; +4 thunk 0xb2a6e0

    // cIGZExpatContentHandler
    bool StartElement(const char *element, const char **attributes, uint32_t attributeCount,
                      uint32_t specifiedAttributeCount) override;                              // 3, 0xb2f7c3
    bool EndElement(const char *element) override;                                             // 4, 0xb2f4a3
    bool CharacterData(const char *text, uint32_t length) override;                            // 5, 0xb2f463
    bool StartCdataSection() override { return true; }                                         // 6 (folded 0x144910)
    bool EndCdataSection() override { return true; }                                           // 7 (folded 0x144910)
    bool UnidentifiedSlot8(uint32_t, uint32_t) override { return true; }                       // 8 (folded 0x1477b0)
    bool UnidentifiedSlot9(uint32_t) override { return true; }                                 // 9 (folded 0x148260)
    bool InternalParsedEntityDecl(const char *, const char *) override { return true; }        // 10 (folded 0x1477b0)
    bool NotationDecl(const char *, const char *, const char *, const char *) override { return true; } // 11 (0x1ac160)
    virtual ~cPropertySetUint32XmlReader(); // 12: 0xb29fd8; deleting 0xb2a04c

    // cIGZPropertySetUint32XmlReader
    bool UnidentifiedSlot3(uint32_t, uint32_t) override { return false; } // 3 (folded 0x1474b0)

private:
    // The strings' own order (std::string's operator<).
    struct NameLess {
        bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
    };

    void SetProperty(const cRZString &name, cIGZAny &value);

    uint32_t mRefCount = 0;                               // +8
    cRZAutoRefCount<cIGZPropertySetUint32> mProperties;   // +0xc
    std::map<cRZString, cRZString, NameLess> mAttributes; // +0x10: of the elements read since the last property
    cRZString mText;                                      // +0x18: since the last start tag

    static void CheckLayout();
};
static_assert(sizeof(cPropertySetUint32XmlReader) == 0x38, "what its deleting destructor frees");
