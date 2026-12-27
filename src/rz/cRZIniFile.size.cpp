// cRZIniFile's path and file (slots 1-4), the number values (7, 11), the enabled flag (16), the shared helpers and
// the hook adapters. See cRZIniFile.h for the layout; the constructors and slot 6 are in cRZIniFileRead.size.cpp.
#include "rz/cRZIniFile.h"
#include "rz/cRZFile.h"

#include <cstdio>
#include <new>

namespace {

// The cRZString behind a cIGZString argument (same layout; the original reads its std::string).
const cRZString &AsRZString(const cIGZString &s)
{
    return *reinterpret_cast<const cRZString *>(&s);
}

} // namespace

void cRZIniFile::ClearIfDisabled()
{
    if (!mEnabled) Clear();
}

bool cRZIniFile::EnsureLoaded()
{
    if (mLoaded || Load(false)) return true;
    ClearIfDisabled();
    return false;
}

// Folded 0x18ea60 (a `this + 4` getter shared with other classes).
const cIGZString *cRZIniFile::GetPath() const
{
    return &mPath;
}

// 0x9c6b06. Clears the entries first if the table is loaded (through the vtable), then copies the
// path. The original returns nothing useful in eax.
void cRZIniFile::SetPath(const cIGZString &path)
{
    if (mLoaded) Clear();
    mPath.mString = AsRZString(path).mString;
}

// Folded 0x1694c0 (a `this + 0x38` getter shared with other classes).
cIGZFile *cRZIniFile::GetFile() const
{
    return mFile;
}

// 0x9c6a73. Makes the object's file `file`, taking a reference on it and dropping the old one. A null file creates a
// cRZFile on the object's path, with a 4 KB read buffer and no write buffer. The original calls Clear through the
// vtable first and never checks the new cRZFile for null; we do the same.
bool cRZIniFile::SetFile(cIGZFile *file)
{
    if (file == mFile) return true;
    Clear();
    if (file) file->AddRef();
    if (mFile) mFile->Release(); // the old file
    mFile = file;
    if (file) return true;

    mFile = new cRZFile;
    mFile->AddRef();
    mFile->SetBuffering(0x1000, 0);
    mFile->SetPath(mPath);
    return true;
}

// 0x9c69ab. Looks up the string for (section, key) through the vtable (slot 6), then reads it with
// sscanf "%ld" into *value. Returns true only if the lookup succeeded and sscanf converted one value.
bool cRZIniFile::GetLong(const cIGZString &section, const cIGZString &key, int32_t *value)
{
    cRZString text;
    if (!GetString(section, key, &text)) return false;
#pragma warning(suppress : 4996) // the original's CRT sscanf
    return std::sscanf(text.ToChar(), "%ld", value) == 1;
}

// 0x9c75f5. Writes the decimal value through the vtable (slot 10) as the string for (section, key).
// Returns false, without writing, if either name is empty.
bool cRZIniFile::SetLong(const cIGZString &section, const cIGZString &key, int32_t value)
{
    if (AsRZString(section).IsEmpty() || AsRZString(key).IsEmpty()) return false;
    cRZString text;
    text.Sprintf("%d", value);
    return SetString(section, key, text);
}

// 0x9c6aec. Sets the enabled flag. Disabling clears the table (through the vtable). Returns true.
bool cRZIniFile::SetEnabled(bool enabled)
{
    if (mEnabled != enabled) {
        mEnabled = enabled;
        if (!enabled) Clear();
    }
    return true;
}

// The adapters: each runs our member qualified, whichever table the object carries.

cRZIniFile *__fastcall cRZIniFileAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cRZIniFile::~cRZIniFile();
    if (flags & 1) ::operator delete(self, cRZIniFile::kSize);
    return self;
}

void __fastcall cRZIniFileAdapters::SetPath(Self *self, void *, const cIGZString *path)
{
    self->cRZIniFile::SetPath(*path);
}

bool __fastcall cRZIniFileAdapters::SetFile(Self *self, void *, cIGZFile *file)
{
    return self->cRZIniFile::SetFile(file);
}

bool __fastcall cRZIniFileAdapters::Clear(Self *self)
{
    return self->cRZIniFile::Clear();
}

bool __fastcall cRZIniFileAdapters::GetString(Self *self, void *, const cIGZString *section, const cIGZString *key,
                                              cIGZString *out)
{
    return self->cRZIniFile::GetString(*section, *key, out);
}

bool __fastcall cRZIniFileAdapters::GetLong(Self *self, void *, const cIGZString *section, const cIGZString *key,
                                            int32_t *value)
{
    return self->cRZIniFile::GetLong(*section, *key, value);
}

uint32_t __fastcall cRZIniFileAdapters::GetBinary(Self *self, void *, const cIGZString *section, const cIGZString *key,
                                                  void *out, uint32_t size)
{
    return self->cRZIniFile::GetBinary(*section, *key, out, size);
}

uint32_t __fastcall cRZIniFileAdapters::GetBinaryAlloc(Self *self, void *, const cIGZString *section,
                                                       const cIGZString *key, void **out)
{
    return self->cRZIniFile::GetBinaryAlloc(*section, *key, out);
}

bool __fastcall cRZIniFileAdapters::SetString(Self *self, void *, const cIGZString *section, const cIGZString *key,
                                              const cIGZString *value)
{
    return self->cRZIniFile::SetString(*section, *key, *value);
}

bool __fastcall cRZIniFileAdapters::SetLong(Self *self, void *, const cIGZString *section, const cIGZString *key,
                                            int32_t value)
{
    return self->cRZIniFile::SetLong(*section, *key, value);
}

bool __fastcall cRZIniFileAdapters::SetBinary(Self *self, void *, const cIGZString *section, const cIGZString *key,
                                              const void *data, uint32_t size)
{
    return self->cRZIniFile::SetBinary(*section, *key, data, size);
}

bool __fastcall cRZIniFileAdapters::ForEachKey(Self *self, void *, const cIGZString *section,
                                               cRZIniFile::KeyCallback callback, void *context)
{
    return self->cRZIniFile::ForEachKey(*section, callback, context);
}

bool __fastcall cRZIniFileAdapters::ForEachSection(Self *self, void *, cRZIniFile::SectionCallback callback,
                                                   void *context)
{
    return self->cRZIniFile::ForEachSection(callback, context);
}

bool __fastcall cRZIniFileAdapters::HasSection(Self *self, void *, const cIGZString *section)
{
    return self->cRZIniFile::HasSection(*section);
}

bool __fastcall cRZIniFileAdapters::SetEnabled(Self *self, void *, bool enabled)
{
    return self->cRZIniFile::SetEnabled(enabled);
}

bool __fastcall cRZIniFileAdapters::Load(Self *self, void *, bool write)
{
    return self->cRZIniFile::Load(write);
}

bool __fastcall cRZIniFileAdapters::ReadLine(Self *self, void *, cIGZString *out)
{
    return self->cRZIniFile::ReadLine(out);
}

bool __fastcall cRZIniFileAdapters::Open(Self *self, void *, bool write)
{
    return self->cRZIniFile::Open(write);
}
