#pragma once

#include "roof_type_code.h"
#include "sg/cBaseSGRoof.h"

namespace sgroof {

// Inlined image cleanup retains the last observed primary; native cleanup enters the base destructor.
// Check each side before normalizing that word for trace comparison. Distinct failure markers prevent two
// bad states from comparing equal. Other faces and the final object state are compared without this exception.
struct PartReleaseTables {
    bool ours;
    uint32_t lastPrimary;

    void Observe(const uint8_t *block) { std::memcpy(&lastPrimary, block, 4); }

    uint32_t AtRelease(const uint8_t *block, uint32_t offset) const
    {
        const auto word = roofcode::Destroyed(block, offset);
        if (offset != 0 || !lastPrimary) return word;
        const bool expected = ours ? vtpair::IsTableOf(word, vtpair::Side::Ours, nTSSG::cBaseSGRoof::kVTable)
                                   : word == lastPrimary;
        return expected ? lastPrimary : (ours ? 0xbad00001u : 0xbad00002u);
    }
};

} // namespace sgroof
