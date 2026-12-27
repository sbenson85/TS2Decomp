// cRZString's text into the standard strings (src/rz/RZStringConvert.h). RVAs are 1.18.0.187.
#include "rz/RZStringConvert.h"

namespace rzstring {

void CopyText(const cRZString *text, std::string *to)
{
    to->assign(text->mString);
}

void CopyWidened(const cRZString *text, std::u16string *to)
{
    to->resize(0);
    const int length = static_cast<int>(text->mString.size());
    for (int i = 0; i < length; ++i) to->push_back(static_cast<char16_t>(static_cast<signed char>(text->mString[i])));
}

} // namespace rzstring
