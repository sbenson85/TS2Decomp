#include "cas/cTSBinCatalogFilters.h"

#include "cas/cTSBinCatalogParts.h"
#include "rz/StringKeyParser.h" // rzstring
#include "rz/cRZFileName.h"

#include <new>

namespace nTSCASCore {

namespace {

constexpr char kPathSeparator = '\\';

} // namespace

bool cTSBinTypeFilter::Accept(cIGZUnknown *bin) { return bin && (bincat::Bin(bin)->GetTypeMask() & mType) != 0; }

bool MatchObjKeyFilter::Accept(cIGZUnknown *fragment)
{
    return fragment && bincat::SameKey(mObject, bincat::MapKey(bincat::Fragment(fragment)->GetObjectKey()));
}

cDownloadSegmentFilter::cDownloadSegmentFilter()
{
    mSkinsFolder.Sprintf("skins%c", kPathSeparator);
    mBinsFolder.Sprintf("bins%c", kPathSeparator);
}

// The end of the folder's path is compared, so "Myskins\" counts too.
bool cDownloadSegmentFilter::Accept(const cRZString &path)
{
    cRZString folder;
    cRZFileName(path).GetDrivePath(&folder);
    cRZFileName::NormaliseSeparators(&folder, kPathSeparator);
    rzstring::LowerCase(folder);
    return rzstring::EndsWith(folder, mSkinsFolder.ToChar(), mSkinsFolder.Strlen(), true) ||
           rzstring::EndsWith(folder, mBinsFolder.ToChar(), mBinsFolder.Strlen(), true);
}

cTSBinTypeFilter *__fastcall cTSBinTypeFilterAdapters::Construct(void *memory, void *, uint32_t type)
{
    return ::new (memory) cTSBinTypeFilter(type);
}

} // namespace nTSCASCore
