// cRZSocketError (src/rz/cRZSocketError.h).
#include "rz/cRZSocketError.h"

#include "gz/cIGZString.h"

#include <winsock2.h>

namespace {

// The errors the framework knows. DEVIATION(prose): 0x99a0d0 the names are the original's, the descriptions are ours.
struct KnownError {
    int32_t systemCode;
    int32_t code;
    const char *text;
};
constexpr KnownError kKnownErrors[] = {
    {WSAEINTR, 2, "(WSAEINTR): the call was interrupted"},
    {WSAEBADF, 3, "(WSAEBADF): not a valid file handle"},
    {WSAEACCES, 4, "(WSAEACCES): access is denied"},
    {WSAEFAULT, 5, "(WSAEFAULT): a bad address was given"},
    {WSAEINVAL, 6, "(WSAEINVAL): a bad argument was given"},
    {WSAEMFILE, 7, "(WSAEMFILE): no more sockets can be opened"},
    {WSAEWOULDBLOCK, 8, "(WSAEWOULDBLOCK): the call would have to wait"},
    {WSAEINPROGRESS, 9, "(WSAEINPROGRESS): a waiting call is under way"},
    {WSAEALREADY, 10, "(WSAEALREADY): this is already under way"},
    {WSAENOTSOCK, 11, "(WSAENOTSOCK): the handle is not a socket"},
    {WSAEDESTADDRREQ, 12, "(WSAEDESTADDRREQ): an address to send to is needed"},
    {WSAEMSGSIZE, 13, "(WSAEMSGSIZE): the datagram is larger than the buffer or the limit"},
    {WSAEPROTOTYPE, 14, "(WSAEPROTOTYPE): the protocol does not fit the socket type"},
    {WSAENOPROTOOPT, 15, "(WSAENOPROTOOPT): the protocol has no such option"},
    {WSAEPROTONOSUPPORT, 16, "(WSAEPROTONOSUPPORT): this protocol is not available"},
    {WSAESOCKTNOSUPPORT, 17, "(WSAESOCKTNOSUPPORT): this socket type is not available"},
    {WSAEOPNOTSUPP, 18, "(WSAEOPNOTSUPP): the socket cannot do this"},
    {WSAEPFNOSUPPORT, 19, "(WSAEPFNOSUPPORT): this protocol family is not available"},
    {WSAEAFNOSUPPORT, 20, "(WSAEAFNOSUPPORT): the protocol cannot use this address family"},
    {WSAEADDRINUSE, 21, "(WSAEADDRINUSE): the address is taken"},
    {WSAEADDRNOTAVAIL, 22, "(WSAEADDRNOTAVAIL): the address cannot be used here"},
    {WSAENETDOWN, 23, "(WSAENETDOWN): the network does not work"},
    {WSAENETUNREACH, 24, "(WSAENETUNREACH): no way to that network"},
    {WSAENETRESET, 25, "(WSAENETRESET): the network ended the connection"},
    {WSAECONNABORTED, 26, "(WSAECONNABORTED): this computer ended the connection"},
    {WSAECONNRESET, 27, "(WSAECONNRESET): the other side ended the connection"},
    {WSAENOBUFS, 28, "(WSAENOBUFS): no memory for the buffers"},
    {WSAEISCONN, 29, "(WSAEISCONN): there is a connection already"},
    {WSAENOTCONN, 30, "(WSAENOTCONN): there is no connection"},
    {WSAESHUTDOWN, 31, "(WSAESHUTDOWN): this direction was closed"},
    {WSAETOOMANYREFS, 32, "(WSAETOOMANYREFS): too many references to an object"},
    {WSAETIMEDOUT, 33, "(WSAETIMEDOUT): no answer in time"},
    {WSAECONNREFUSED, 34, "(WSAECONNREFUSED): the other side takes no connection"},
    {WSAELOOP, 35, "(WSAELOOP): the name leads back to itself"},
    {WSAENAMETOOLONG, 36, "(WSAENAMETOOLONG): the name is too long"},
    {WSAEHOSTDOWN, 37, "(WSAEHOSTDOWN): the other computer does not work"},
    {WSAEHOSTUNREACH, 38, "(WSAEHOSTUNREACH): no way to that computer"},
    {WSAENOTEMPTY, 39, "(WSAENOTEMPTY): the directory has something in it"},
    {WSAEPROCLIM, 40, "(WSAEPROCLIM): as many programs as can be use the network"},
    {WSAEUSERS, 41, "(WSAEUSERS): the users' limit is reached"},
    {WSAEDQUOT, 42, "(WSAEDQUOT): the disk's limit is reached"},
    {WSAESTALE, 43, "(WSAESTALE): the file is not there any more"},
    {WSAEREMOTE, 44, "(WSAEREMOTE): the file is on another computer"},
    {WSASYSNOTREADY, 46, "(WSASYSNOTREADY): the network cannot be used yet"},
    {WSAVERNOTSUPPORTED, 47, "(WSAVERNOTSUPPORTED): Winsock does not have this version"},
    {WSANOTINITIALISED, 48, "(WSANOTINITIALISED): Winsock was not started"},
    {WSAEDISCON, 45, "(WSAEDISCO): the other side is closing the connection"},
    {WSAHOST_NOT_FOUND, 49, "(WSAHOST_NOT_FOUND): no computer has this name"},
    {WSATRY_AGAIN, 50, "(WSATRY_AGAIN): the name cannot be looked up now"},
    {WSANO_RECOVERY, 51, "(WSANO_RECOVERY): looking the name up failed"},
    {WSANO_DATA, 52, "(WSANO_DATA): the name has no address"},
};

const KnownError *Find(int32_t systemCode)
{
    for (const KnownError &known : kKnownErrors) {
        if (known.systemCode == systemCode) return &known;
    }
    return nullptr;
}

} // namespace

// 0x9999b0 (the assignment, 0x9999d9, is the compiler's)
cRZSocketError::cRZSocketError(int32_t systemCode) : mCode(Translate(systemCode)), mSystemCode(systemCode) {}

void cRZSocketError::SetError(int32_t systemCode)
{
    mCode = Translate(systemCode);
    mSystemCode = systemCode;
}

cIGZString *cRZSocketError::Describe(cIGZString *out) { return out->Sprintf("Winsock error %d %s", mSystemCode, GetSystemText()); }

int32_t cRZSocketError::Translate(int32_t systemCode)
{
    const KnownError *const known = Find(systemCode);
    return known != nullptr ? known->code : kUnknown;
}

const char *cRZSocketError::GetSystemText() const
{
    const KnownError *const known = Find(mSystemCode);
    return known != nullptr ? known->text : "(\?\?\?): no error, or one not known";
}

// ---- adapters ----

void __fastcall cRZSocketErrorAdapters::SetError(cRZSocketError *self, void *, int32_t systemCode)
{
    self->cRZSocketError::SetError(systemCode);
}
cIGZString *__fastcall cRZSocketErrorAdapters::Describe(cRZSocketError *self, void *, cIGZString *out)
{
    return self->cRZSocketError::Describe(out);
}
