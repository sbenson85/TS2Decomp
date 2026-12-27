#pragma once
// cIHitResource (iid 0x3b93c5e7): a HIT resource, what cHitResourceFactory makes, reads and writes. Implemented by the two
// property set resources (cHitPropertySetResource.h, cHitPropertySetTrackResource.h) and by the image's cHitResource<cHitList>
// and cHitResource<cHitTrackPlayer>. Slot names are tentative; the slot order is the image's (0xe81bc0).
#include "gz/cIGZPersistResource.h"

#include <cstdint>

class cIGZIStream;
class cIGZOStream;

class cIHitResource : public cIGZPersistResource {
public:
    static constexpr uint32_t kIid = 0x3b93c5e7;
    static constexpr uint32_t kPersistResourceIid = 0x456b8f1d; // cIGZPersistResource

    // a and b are the last two arguments of the factory's CreateInstance (0xb2f1cb), and 0, 0 from its Write (0xb30a2f);
    // no implementation reads them.
    virtual bool Read(cIGZIStream *stream, uint32_t a, uint32_t b) = 0;  // slot 12: what the type in the key says the form is
    virtual bool Write(cIGZOStream *stream, uint32_t a, uint32_t b) = 0; // slot 13
    virtual bool Clone(uint32_t riid, void **out) = 0;                   // slot 14: a copy, asked for riid
};
