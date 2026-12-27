#pragma once
// The lists of names in the ambience's property sets and object strings.
#include "rz/cRZString.h"

#include <vector>

namespace audioambience {

// 0x222468: the names between the commas of `list`, without the blanks around them. Empty names are left out, but not
// names of blanks only. (The original fills a vector of the caller's and returns true always.)
std::vector<cRZString> SplitNames(const cIGZString &list);

} // namespace audioambience
