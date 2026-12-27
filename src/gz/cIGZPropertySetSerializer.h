#pragma once
#include "gz/cIGZExpatXmlParser.h" // cIGZExpatContentHandler, which the XML serializers implement
#include "gz/cIGZPropertySet.h" // cKeyUint32Traits
#include "gz/cIGZUnknown.h"

#include <cstdint>

// cIGZPropertySetSerializerT<Traits> (interface id 0xebe701f3): reads a property set from a stream and writes one to a stream;
// for classes in the standalone shape (docs/standalone-shape.md) to derive from. The original is a template over the key
// traits; here over the set class the traits go with (cGZPropertySetString for cKeyStringTraitsT). Slots as every
// implementer's vtable has them (the dispatcher 0xdd4270, BinaryT 0xdd4418, XmlT 0xdd4320). Callers keep using the generated
// ifaces::cIGZPropertySetSerializer view. Lane EF.
template <class Set> class cIGZPropertySetSerializerT : public cIGZUnknown {
public:
    // slot 3 (ret 8): the set's properties from a cIGZIStream
    virtual bool Read(void *stream, Set *set) = 0;
    // slot 4 (ret 0xc): the set into a cIGZOStream; the dispatcher reads the flag's low byte (binary or XML), the delegates
    // ignore it
    // A byte, not a bool: the dispatcher takes any nonzero low byte as binary, and a bool holding 2 would not.
    virtual bool Write(void *stream, Set *set, uint8_t binary) = 0;
    // slot 5: the scalar deleting destructor
    virtual ~cIGZPropertySetSerializerT() = default;
};

class cGZPropertySetString;
using cIGZPropertySetSerializerString = cIGZPropertySetSerializerT<cGZPropertySetString>;

// The uint32-keyed serializers' interface (the dispatcher 0xdadc24, BinaryT 0xdac8f0, XmlT 0xdadc40). Lane EQ.
template <class Traits> class cGZPropertySetT;
using cIGZPropertySetSerializerUint32 = cIGZPropertySetSerializerT<cGZPropertySetT<cKeyUint32Traits>>;
