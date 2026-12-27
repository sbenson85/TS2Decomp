// cTSTextureRecipeImageData: see the header.
#include "sg/cTSTextureRecipeImageData.h"

#include "game/owned.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName

#include <cstring>
#include <new>

TS2_OWNED_STATIC(const char, da6468)[]; // "6ty"

using nGZSceneGraph::cIImageData;
using nGZSceneGraph::cISGResource;
using nGZSceneGraph::cImageData;
using nGZSceneGraph::cLevelInfo;

// ---- life ------------------------------------------------------------------------------------------------------------

// Each level (null ones skipped) deleted and its slot cleared; then the list, the base level and the cImageData part.
cTSTextureRecipeImageData::~cTSTextureRecipeImageData()
{
    for (uint32_t i = 0; i < mLevels.size(); ++i) {
        delete mLevels[i];
        mLevels[i] = nullptr;
    }
}

cIImageData *__cdecl cTSTextureRecipeImageData::Create()
{
    return new (std::nothrow) cTSTextureRecipeImageData;
}

uint32_t __cdecl cTSTextureRecipeImageData::GetClassId()
{
    return kClassId;
}

__declspec(noinline) cTSTextureRecipeImageData *__fastcall cTSTextureRecipeImageData::Construct(void *memory, void *)
{
    return new (memory) cTSTextureRecipeImageData;
}

// ---- cIGZUnknown -----------------------------------------------------------------------------------------------------

bool cTSTextureRecipeImageData::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kClassId) {
        *out = static_cast<cIImageData *>(this);
    } else if (iid == cITSTextureRecipeImageData::kIid) {
        *out = static_cast<cITSTextureRecipeImageData *>(this);
    } else {
        return cImageData::QueryInterface(iid, out);
    }
    using AddRefSlot = uint32_t(__thiscall *)(void *);
    (*reinterpret_cast<AddRefSlot *const *>(this))[1](this); // receiver: this (cIImageData face, slot 1, AddRef)
    return true;
}

uint32_t cTSTextureRecipeImageData::AddRef() { return cImageData::AddRef(); }
uint32_t cTSTextureRecipeImageData::Release() { return cImageData::Release(); }

// ---- cIImageData -----------------------------------------------------------------------------------------------------

uint8_t *cTSTextureRecipeImageData::LevelDataConst(uint32_t) { return mBase.bytes.data(); }
uint8_t *cTSTextureRecipeImageData::LevelData(uint32_t) { return mBase.bytes.data(); }

void cTSTextureRecipeImageData::FillOpaque(const float *, int32_t) {}
void cTSTextureRecipeImageData::Fill(const float *, int32_t) {}
void cTSTextureRecipeImageData::SetPixelOpaque(int32_t, int32_t, const float *, int32_t) {}
void cTSTextureRecipeImageData::SetPixel(int32_t, int32_t, const float *, int32_t) {}
void cTSTextureRecipeImageData::SetPixelChannel(int32_t, int32_t, float, int32_t) {}

int32_t cTSTextureRecipeImageData::EntryCount() { return 1; }
int32_t cTSTextureRecipeImageData::LevelWidth(uint32_t) { return mBase.level.mWidth; }
int32_t cTSTextureRecipeImageData::LevelHeight(uint32_t) { return mBase.level.mHeight; }
int32_t cTSTextureRecipeImageData::LevelPitch(uint32_t) { return mBase.level.mPitch; }
uint32_t cTSTextureRecipeImageData::TotalBytes() { return static_cast<uint32_t>(mBase.bytes.size()); }
uint32_t cTSTextureRecipeImageData::LevelCount() { return 1; }

float *cTSTextureRecipeImageData::GetPixel(float *out, int32_t, int32_t, int32_t)
{
    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    out[3] = 0.0f;
    return out;
}

// ---- cITSTextureRecipeImageData --------------------------------------------------------------------------------------

cISGResource *cTSTextureRecipeImageData::RecipeResource() { return cImageData::GetResourceConst(); }

void cTSTextureRecipeImageData::SetBase(int32_t width, int32_t height, uint8_t format)
{
    mFormat = format;
    mBase.level.Assign(cLevelInfo(width, height, format));
    mBase.bytes.clear();
}

void cTSTextureRecipeImageData::AddLevel(int32_t width, int32_t height, uint8_t format, const void *data, uint32_t size)
{
    // ORIGINAL-BUG: a failed allocation is listed as null and then written through.
    RecipeLevel *const level = new (std::nothrow) RecipeLevel;
    mLevels.push_back(level);
    level->level.Assign(cLevelInfo(width, height, format));
    level->bytes.resize(size);
    std::memcpy(level->bytes.data(), data, size);
}

// ---- persistence -----------------------------------------------------------------------------------------------------

void cTSTextureRecipeImageData::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info = {};
    reader->ReadTypeInfo(&info);
    cSGResource::Read(reader);
    const int32_t width = static_cast<int32_t>(reader->GetUint32());
    const int32_t height = static_cast<int32_t>(reader->GetUint32());
    const int32_t format = static_cast<int32_t>(reader->GetUint32());
    uint32_t count = reader->GetUint32();
    mFormat = format;
    mBase.level.Assign(cLevelInfo(width, height, format));
    for (; count != 0; --count) {
        // ORIGINAL-BUG: as AddLevel, a failed allocation is listed as null and then written through.
        RecipeLevel *const level = new (std::nothrow) RecipeLevel;
        mLevels.push_back(level);
        const int32_t levelWidth = static_cast<int32_t>(reader->GetUint32());
        const int32_t levelHeight = static_cast<int32_t>(reader->GetUint32());
        level->level.Assign(cLevelInfo(levelWidth, levelHeight, format));
        level->bytes.resize(reader->GetUint32());
        reader->GetVoid(level->bytes.data(), static_cast<uint32_t>(level->bytes.size()));
    }
    if (info.mName) info.mName->Release(); // receiver: the record's name (cIGZUnknown, slot 2)
}

cPersistTypeInfo cTSTextureRecipeImageData::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cTSTextureRecipeImageData");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

void cTSTextureRecipeImageData::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        // The record written is cImageData's {"cImageData", 0x1c4a276c, 9}, not the one GetTypeInfo answers (as the
        // original: a qualified call).
        cPersistTypeInfo info = cImageData::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release(); // receiver: the record's name (cIGZUnknown, slot 2)
    }
    cSGResource::WriteResource(writer);
    writer->SetUint32(static_cast<uint32_t>(mBase.level.mWidth));
    writer->SetUint32(static_cast<uint32_t>(mBase.level.mHeight));
    using GetFormatSlot = int32_t(__thiscall *)(void *);
    // receiver: this (cIImageData face, slot 32, GetFormat)
    writer->SetUint32(static_cast<uint32_t>((*reinterpret_cast<GetFormatSlot *const *>(this))[32](this)));
    writer->SetUint32(static_cast<uint32_t>(mLevels.size()));
    for (uint32_t i = 0; i < mLevels.size(); ++i) {
        RecipeLevel *const level = mLevels[i];
        writer->SetUint32(static_cast<uint32_t>(level->level.mWidth));
        writer->SetUint32(static_cast<uint32_t>(level->level.mHeight));
        writer->SetUint32(static_cast<uint32_t>(level->bytes.size()));
        writer->SetVoid(level->bytes.data(), static_cast<uint32_t>(level->bytes.size()));
    }
}

const void *cTSTextureRecipeImageData::GetRecord19() { return ts2_rva_da6468; }
