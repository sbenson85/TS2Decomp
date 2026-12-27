#pragma once
// What preparing a Sim (cTSCustomContentSupportSlice3.cpp) and a lot (cTSCustomContentSupportSlice4.cpp) for upload share: the
// services, packages and files they use, and the elements of the XML files. Private to cTSCustomContentSupport.
#include "game/vtable.h" // As
#include "gz/PadSlots.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSCustomContentSupport.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSString.h"

#include <algorithm>
#include <iterator>

namespace custom_content {

constexpr uint32_t kPersistService = 0x056b906e;
constexpr uint32_t kPersistSystemIid = 0x9af5e924; // cITSPersistSystem
constexpr uint32_t kGlobalsService = 0x7a3e667d;   // cTSGlobals
constexpr uint32_t kXmlFileWriterClass = 0x0c7e8d17; // cGZXmlFileWriter

// The web service (cTSWebService) as this code calls it.
class WebServiceSubmitView : public padslots::PadAfter<cIGZUnknown, 6> {
public:
    // slot 9: sends the files (counted texts) and the XML file about them; `state` is what they are (StateCode).
    // `description` is a text about the upload (a cIGZString); the answer is the request's id, or 0
    // (ts/cITSWebService.h). SubmitWrittenFiles (0x39fcae) passes both through.
    virtual uint32_t SubmitUpload(uint32_t state, ServiceRefVector *files, const cIGZString *xmlPath, uint32_t description) = 0;
};
class WebServiceCommitView : public padslots::PadAfter<WebServiceSubmitView, 1> {
public:
    // slot 11: the content keys (counted texts) of the packages handed over.
    // CheckIfFilesExist of ts/cITSWebService.h, which asks the site which of the files it has: always by checksum
    // here (Commit, 0x39cf1b).
    virtual bool CommitUpload(ServiceRefVector *keys, uint32_t state, uint32_t byChecksum) = 0;
};
class WebServiceView : public padslots::PadAfter<WebServiceCommitView, 11> {
public:
    static constexpr uint32_t kServiceId = 0x8bfc2f67;
    static constexpr uint32_t kIid = 0x0bfc2ed0;
    // slot 23 (0x1cdf55): the element that describes this installation; `versions` are the products the content needs
    virtual bool WriteClientEnvironment(cRZAutoRefCount<cIGZXmlWriter> xml, const char *versions) = 0;
};

// A service of the framework, counted while the reference lives.
template <class Service, uint32_t kService, uint32_t kIid> cRZAutoRefCount<Service> GetService()
{
    cRZAutoRefCount<Service> service;
    QueryServiceInto<kService, kIid>(service.AsPPVoid());
    return service;
}
inline cRZAutoRefCount<cITSPersistSystem> GetPersistSystem()
{
    return GetService<cITSPersistSystem, kPersistService, kPersistSystemIid>();
}
inline cRZAutoRefCount<cITSContentRegistry> GetContentRegistry()
{
    return GetService<cITSContentRegistry, cTSContentRegistry::kServiceId, cTSContentRegistry::kIid>();
}
inline cRZAutoRefCount<cITSGlobals> GetGlobals() { return GetService<cITSGlobals, kGlobalsService, cITSGlobals::kIid>(); }
inline cRZAutoRefCount<WebServiceView> GetWebService()
{
    return GetService<WebServiceView, WebServiceView::kServiceId, WebServiceView::kIid>();
}

inline cIGZPersistResourceManager *ResourceManager(cITSPersistSystem *persist)
{
    return static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
}

// The resource as the interface asked for, loaded when it is not in memory.
inline bool LoadResource(cITSPersistSystem *persist, const cGZPersistResourceKey &key, uint32_t iid, void **out)
{
    return static_cast<uint8_t>(persist->GetResource(&key.type, iid, out, 0, 0)) != 0;
}

inline const cRZString &FullPath(cRZFileName &file)
{
    file.Assemble(0xf);
    return file.mFull;
}
inline const cRZString &NameAndExtension(cRZFileName &file)
{
    file.Assemble(0xc);
    return file.mFull;
}

// The package's content key; zero when the registry cannot tell.
inline void SetContentKey(ContentRecord *record, cITSContentRegistry *registry, cIGZPersistDBSegment *package)
{
    ContentKey key{};
    registry->ComputeKey(package, &key);
    std::copy(std::begin(key.mWords), std::end(key.mWords), record->mKey);
}

// The package `name` made in `directory`, or opened when it is there.
inline ContentPackageRef OpenPackage(cITSPersistSystem *persist, cRZString *directory, cRZString *name)
{
    ContentPackageRef package;
    As<ifaces::cITSPersistSystem>(persist)->OpenSegment(cIGZPersistDBSegment::kIID, package.AsPPVoid(), 1, directory, name, 1, 0);
    return package;
}

// The bytes of a file; 0 when there is none.
inline uint32_t FileSize(const cRZString &path)
{
    constexpr uint32_t kNoLength = 0xffffffff;
    if (!cRZFile::PathExists(path)) return 0;
    const uint32_t length = cRZFile::LengthOfPath(path);
    return length != kNoLength ? length : 0;
}

// A text of the string tables, as cTSString loads it.
struct TableText {
    union {
        cTSString value;
    };
    TableText(uint16_t table, uint16_t entry, uint32_t group)
    {
        value.Construct(table, entry, group, cTSString::kStringTableType);
    }
    ~TableText() { value.Destruct(); }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
};

// ---- the XML files ----

// An element of the file, ended with the block it is started in.
class XmlElement {
public:
    XmlElement(cIGZXmlWriter *xml, const char *name) : mXml(xml), mName(name) { mXml->StartElement(mName); }
    ~XmlElement() { mXml->EndElement(mName); }
    XmlElement(const XmlElement &) = delete;
    XmlElement &operator=(const XmlElement &) = delete;

private:
    cIGZXmlWriter *mXml;
    const char *mName;
};

inline void WriteText(cIGZXmlWriter *xml, const char *name, const char *text)
{
    const XmlElement element(xml, name);
    xml->Text(text);
}
inline void WriteCData(cIGZXmlWriter *xml, const char *name, const char *text)
{
    const XmlElement element(xml, name);
    xml->CData(text);
}
inline void WriteContentKey(cIGZXmlWriter *xml, const uint32_t *key)
{
    cRZString text;
    WriteText(xml, "CRC", FormatKey(key, &text)->ToChar());
}

} // namespace custom_content
