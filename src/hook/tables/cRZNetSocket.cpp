// Hooks for the network sockets (src/rz/cRZNetSocket.h, src/rz/cRZNetStreamSSLSocket.h) and their error (src/rz/cRZSocketError.h). The
// three constructors build our classes, so every socket carries our vtables; the slots, the deleting destructors, the thunks and the
// helpers are reached only through the game's vtables and each other, which nothing reaches any more (in effect through callers, trapped
// by tools/callers.py --write-traps). The BIO's functions stand in the game's BIO_METHOD (0x1085bf0) too, which is data.
#include "hook/hooks.h"
#include "rz/cRZNetSocket.h"
#include "rz/cRZNetStreamSSLSocket.h"

namespace {

const HookSpec kHooks[] = {
    {"cRZNetDatagramSocket_Construct", 0x9998e2, 32, 0x653a655c, reinterpret_cast<void *>(&cRZNetSocketAdapters::ConstructDatagram)},
    {"cRZNetStreamSocket_Construct", 0x999970, 32, 0x840e85a1, reinterpret_cast<void *>(&cRZNetSocketAdapters::ConstructStream)},
    {"cRZNetSocket_Destruct", 0x9999d2, 7, 0x73833bf6, reinterpret_cast<void *>(&cRZNetSocketAdapters::Destruct)},
    {"cRZNetStreamSSLSocket_Construct", 0xc6524c, 32, 0xcc0219b2, reinterpret_cast<void *>(&cRZNetStreamSSLSocketAdapters::Construct)},
    {"cRZNetStreamSSLSocket_BioWrite", 0xc650a9, 32, 0xad893c8c, reinterpret_cast<void *>(&cRZNetStreamSSLSocket::BioWrite)},
    {"cRZNetStreamSSLSocket_BioRead", 0xc650fa, 32, 0x1157a25b, reinterpret_cast<void *>(&cRZNetStreamSSLSocket::BioRead)},
    {"cRZNetStreamSSLSocket_BioPuts", 0xc6514a, 32, 0xb7b47cf2, reinterpret_cast<void *>(&cRZNetStreamSSLSocket::BioPuts)},
    {"cRZNetStreamSSLSocket_BioCtrl", 0xc6516c, 32, 0xdde15a07, reinterpret_cast<void *>(&cRZNetStreamSSLSocket::BioCtrl)},
    {"cRZNetStreamSSLSocket_BioCreate", 0xc65203, 22, 0x8e4b0e6e, reinterpret_cast<void *>(&cRZNetStreamSSLSocket::BioCreate)},
    {"cRZNetStreamSSLSocket_BioDestroy", 0xc65219, 32, 0x41b74cdb, reinterpret_cast<void *>(&cRZNetStreamSSLSocket::BioDestroy)},
    {"cRZSocketError_vf0", 0x99a83b, 26, 0x854753e9, reinterpret_cast<void *>(&cRZSocketErrorAdapters::SetError)},
    {"cRZSocketError_vf2", 0x99a0ac, 32, 0xcd523c5b, reinterpret_cast<void *>(&cRZSocketErrorAdapters::Describe)},
};
REGISTER_HOOKS(kHooks);

} // namespace
