#pragma once
// cRZString's text copied out into the standard strings (group RZStringConvert). The opposite directions are
// appbase::AssignText 0x1acbfb and appbase::AssignNarrowed 0x1ad84c (app/ReportBlockers.h).
#include "rz/cRZString.h"

#include <string>

namespace rzstring {

// 0x1ad324 (__cdecl): `to` becomes a copy of the text (std::string::assign).
void CopyText(const cRZString *text, std::string *to);

// 0x1ad336 (__cdecl): `to` becomes the text widened one byte at a time, each byte sign-extended (so bytes from 0x80 on
// become 0xff80 ... 0xffff, not their Latin-1 code points). `to` is resized to empty first, keeping its buffer.
void CopyWidened(const cRZString *text, std::u16string *to);

} // namespace rzstring
