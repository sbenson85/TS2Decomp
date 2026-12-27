// nGZSceneGraph::cTagExtension (lane 261226h): see cTagExtension.h.
#include "sg/cTagExtension.h"

#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName

namespace nGZSceneGraph {

static_assert(sizeof(cTagExtension) == 0x34, "cTagExtension size (the factory and Clone allocate 0x34)");

namespace {
// The cell takes the pool's handle of `text` (interned as written).
void AssignText(ServiceCell &cell, const char *text)
{
    ServiceCell interned;
    cell.Assign(&interned.Open(text, true)->mValue);
    interned.Close();
}

uint32_t HashOf(const char *text) { return text && *text ? StringKeyParser::Crc32(text, true) : 0; }
} // namespace

cIGZUnknown *__cdecl cTagExtension::Create()
{
    cIExtension *const face = static_cast<cITagExtension *>(new cTagExtension);
    return face;
}

// The copy takes the text and the hash through the other's interface.
cTagExtension::cTagExtension(const cTagExtension &other) : cExtension(other)
{
    cITagExtension &tag = const_cast<cTagExtension &>(other);
    AssignText(mTag, tag.GetTagText());
    mTagHash = tag.GetTagHash();
}

cTagExtension::~cTagExtension() { mTag.Close(); }

// ---- the referent face ----

bool cTagExtension::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cITagExtension::kIid) return cExtension::QueryInterface(iid, out);
    *out = static_cast<cITagExtension *>(this);
    cExtension::AddRef();
    return true;
}

// The class's record (its name released last), cExtension's, then the text.
void cTagExtension::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cExtension::Read(reader);
    {
        cRZString text;
        reader->GetGZStr(&text);
        cTagExtension::SetTagText(text.ToChar());
    }
    if (info.mName) info.mName->Release();
}

cPersistTypeInfo cTagExtension::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = NewTypeName("cTagExtension");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

void cTagExtension::Write(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cTagExtension::GetTypeInfo();
    writer->WriteTypeInfo(&info);
    if (info.mName) info.mName->Release();
    cExtension::WriteExtension(writer);
    writer->WriteRZCharStr(GetTagText());
}

// ---- cIExtension ----

// A copy, uncounted.
cIExtension *cTagExtension::Clone() { return static_cast<cITagExtension *>(new cTagExtension(*this)); }

bool cTagExtension::IsKindOf(uint32_t iid) { return iid == cITagExtension::kIid || cExtension::IsKindOf(iid); }

const char *cTagExtension::GetTypeName() { return "tag"; }

// ---- cITagExtension ----

void cTagExtension::SetTagText(const char *text)
{
    AssignText(mTag, text);
    mTagHash = HashOf(text);
}

const char *cTagExtension::GetTagText() { return mTag.GetText(); }

uint32_t cTagExtension::GetTagHash() { return mTagHash; }

} // namespace nGZSceneGraph
