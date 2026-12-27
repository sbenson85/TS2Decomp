#pragma once
#include <cstddef>
#include <cstdint>

class cIGZString;

// An error of the network sockets (the game's vtable 0xe5d97c, 3 slots; RVAs 1.18.0.187): Winsock's code and the framework's for it.
class cRZSocketError {
public:
    static constexpr uint32_t kVTable = 0xe5d97c;
    static constexpr int32_t kUnknown = 1; // the framework's code for any code it does not know, 0 (no error) among them

    explicit cRZSocketError(int32_t systemCode = 0); // 0x9999b0
    // Assignment (0x9999d9) copies the two codes.

    virtual void SetError(int32_t systemCode);         // slot 0, 0x99a83b
    virtual int32_t GetError() const { return mCode; } // slot 1, folded 0x147a30
    virtual cIGZString *Describe(cIGZString *out);     // slot 2, 0x99a0ac: "Winsock error 10061 (WSAECONNREFUSED): ..."; returns `out`

    static int32_t Translate(int32_t systemCode); // 0x999e59: the framework's code
    // 0x99a0d0: the name of the system code in brackets, and what it means
    const char *GetSystemText() const;

    int32_t mCode;       // +4
    int32_t mSystemCode; // +8
};
static_assert(sizeof(cRZSocketError) == 0xc && offsetof(cRZSocketError, mCode) == 4 &&
                  offsetof(cRZSocketError, mSystemCode) == 8,
              "cRZSocketError layout");

struct cRZSocketErrorAdapters {
    static void __fastcall SetError(cRZSocketError *self, void *, int32_t systemCode);     // 0x99a83b
    static cIGZString *__fastcall Describe(cRZSocketError *self, void *, cIGZString *out); // 0x99a0ac
};
