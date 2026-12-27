#pragma once
#include "rz/Singleton_20ddfb.h" // ScopedRef

#include <cstdint>

class cITSCustomContentSupport;

// 0x74f804 (__thiscall on the holder, which it returns): the custom content service into an empty holder, null without the
// framework or the service.
ScopedRef *__fastcall AcquireCustomContentSupport(ScopedRef *ref);

// The custom content service for as long as this lives.
class CustomContentRef {
public:
    CustomContentRef() { AcquireCustomContentSupport(&mRef); }
    ~CustomContentRef() { mRef.ReleaseObject(); }
    CustomContentRef(const CustomContentRef &) = delete;
    CustomContentRef &operator=(const CustomContentRef &) = delete;

    explicit operator bool() const { return mRef.mObject != nullptr; }
    cITSCustomContentSupport *operator->() const { return static_cast<cITSCustomContentSupport *>(mRef.mObject); }

private:
    ScopedRef mRef;
};
