// The text insertion operators of cIGZOStream (src/gz/cIGZOStream.h).
#include "gz/cIGZOStream.h"

cIGZOStream &operator<<(cIGZOStream &stream, const cIGZString &text)
{
    stream.SetGZStr(&text);
    return stream;
}

cIGZOStream &operator<<(cIGZOStream &stream, const char *text)
{
    stream.SetRZCharStr(text);
    return stream;
}
