#pragma once
// Fixture of tests/ts_custom_content_support_slice3.cpp: what preparing a Sim or a lot for upload reaches besides the world of
// tests/ts_custom_content_support_slice2_fx.h: the web service and its XML writer, the picture service, a family and
// neighbours with their packages, and the overlays a face's material names.
// fakes: cIGZXmlWriter, cIGZXmlFileWriter, cITSFamily, cITSNeighborManager
//
// Stood in for on both sides, besides those fixtures' functions: the XML file (cRZFile's constructor 0x1c0c07 makes a closed
// cRZFile and logs the path; Open 0x1c285d and Close 0x1c0faa are recorders), CopyPath (0x1c0ff8), MakeUniqueName (0x1c1853),
// LengthOfPath (0x1c1b8b: the length depends on the path alone) and slot 28, WriteFramedPicture (0x396070, tested by
// CustomContent_WriteFramedPicture).
// The XML writer keeps a log of its own (gXmlLog), compared after the other calls: the test header says why. Each of its calls
// logs whether the file is open, so one after Close shows.
#include "ts_custom_content_support_slice2_fx.h"

#include "cas/cTSSkinCatalog.h"
#include "gz/cIGZBuffer.h"
#include "ts/cTSStringSet.h"

namespace ccs3_test {

using namespace ccs2_test;

constexpr unsigned kPeople = 4;
enum : unsigned {
    uWeb = 0, uFileWriter, uXml, uPictures, uSegmentInfo, uBreedNames, uFamily, uFamilyResource, uNeighbors,
    uNeighbor0, uPerson0 = uNeighbor0 + kPeople, uSourceFile0 = uPerson0 + kPeople, kUploadObjects = uSourceFile0 + kPeople,
};
inline Obj gUploadObjects[kUploadObjects];
inline Obj &U(unsigned i) { return gUploadObjects[i]; }

// What the fakes answer for one case, besides the Sim.
struct Upload {
    bool web = true;
    bool findsNone = true;         // the resource manager's answer yes may come without a package
    bool losesPackage = false;     // the outfit's package is found once only
    unsigned ownSearches = 0;
    uint32_t outfitType = 0, outfitInstance = 0;
    Key pictureKey{};
    std::string overlayCount;      // the face's material's property cafNumOverlays; empty: none
    std::string overlays[4];       // cafOverlay0 to 3; "none": no such property
    uint32_t uniqueId = 0;         // the family's
};
inline Upload *gUpload;

inline Blob gXmlLog;
inline bool gXmlFileOpen; // between StandXmlOpen and StandXmlClose
inline void LogXml(unsigned slot, std::initializer_list<const char *> texts)
{
    difftest::NotCounted bookkeeping;
    gXmlLog.push_back(slot);
    gXmlLog.push_back(gXmlFileOpen);
    for (const char *text : texts) {
        gXmlLog.push_back(text ? uint32_t(std::strlen(text)) : 0xffffffff);
        for (; text && *text; ++text) gXmlLog.push_back(uint8_t(*text));
    }
}
template <unsigned kSlot> uint32_t __fastcall XmlDocument(Obj *, void *) { return LogXml(kSlot, {}), 0xab01; }
template <unsigned kSlot> uint32_t __fastcall XmlText(Obj *, void *, const char *text) { return LogXml(kSlot, {text}), 0xab01; }
template <unsigned kSlot> uint32_t __fastcall XmlTexts(Obj *, void *, const char *name, const char *value)
{
    return LogXml(kSlot, {name, value}), 0xab01;
}

// ---- counts ----

// The fakes' AddRef and Release only count here: the test header says why their places among the calls are not compared.
inline uint32_t __fastcall QuietAddRef(Obj *self, void *) { return uint32_t(++self->refs); }
inline uint32_t __fastcall QuietRelease(Obj *self, void *) { return uint32_t(--self->refs); }
inline void CountQuietly(Obj &fake)
{
    fake.table[1] = reinterpret_cast<void *>(&QuietAddRef);
    fake.table[2] = reinterpret_cast<void *>(&QuietRelease);
}

// ---- the framework ----

inline uint32_t UploadService(Obj *self, uint32_t *a)
{
    if (a[0] == 0x8bfc2f67 && a[1] == 0x0bfc2ed0) return gUpload->web ? (Fill(a[2], U(uWeb)), 1u) : 0u;
    return SimService(self, a);
}
inline uint32_t UploadClassObject(Obj *self, uint32_t *a) // all but the translation are used unchecked
{
    static constexpr struct {
        uint32_t classId, iid;
        unsigned object;
    } kClasses[] = {{0x0c7e8d17, 0x2c7ea02c, uFileWriter}, {0x4c7eada6, 0x4c7eadaa, uPictures}, {0x51509ded, 0x51509de7, uSegmentInfo}};
    for (const auto &known : kClasses) {
        if (a[0] != known.classId) continue;
        Ev(a[1] == known.iid);
        Fill(a[2], U(known.object));
        return Bool();
    }
    Ev(a[0] == 0xedbf32a7 && a[1] == 0x0dbf32ca);
    return SimClassObject(self, a);
}

// ---- the persist system ----

inline uint32_t LoadUploadResource(Obj *self, uint32_t *a) // (key, iid, out, 0, 0)
{
    if (a[1] != cITSStringSet::kIid) return LoadSimResource(self, a);
    LogKey(a[0]);
    return Answer(a[2], U(uBreedNames), 4);
}
inline uint32_t OpenUploadSegment(Obj *, uint32_t *a) // (iid, out, read, directory, name, write, create): used unchecked
{
    LogString(a[3]), LogString(a[4]);
    Fill(a[1], M(mTarget0 + gWorld.targets++ % 6));
    return Bool();
}
using Segments = std::vector<ContentPackageRef, GZServiceAllocator<ContentPackageRef>>;
inline uint32_t SegmentsForGroup(Obj *, uint32_t *a) // (group, out)
{
    auto *const segments = At<Segments>(a[1]);
    Ev(uint32_t(segments->size()));
    for (uint32_t n = Draw(4); n; --n) segments->emplace_back(Package(mSource0 + Draw(6)));
    return 0x4848;
}
inline uint32_t BestUploadSegment(Obj *self, uint32_t *a) // (key, iid, out)
{
    const bool own = At<const Key>(a[0])->type == gSim->outfitKey.type;
    if (!own || ++gUpload->ownSearches == 1 || !gUpload->losesPackage) return BestSegment(self, a);
    LogKey(a[0]);
    return Bool();
}
inline void SetUploadPersist()
{
    Obj &persist = F(kPersist);
    persist.Set(5, "xdxdd", 0, &LoadUploadResource);
    persist.Set(20, "dxp", 0, [](Obj *, uint32_t *a) { return Fill(a[1], M(mTarget0 + Draw(6))), Bool(); });
    persist.Set(22, "dxdxxdd", 0, &OpenUploadSegment);
    persist.Set(33, "xdx", 0, &BestUploadSegment);
    persist.Set(48, "dx", 0, &SegmentsForGroup);
    F(kManager).Set(30, "p", 0xab01u);
    F(kManager).Set(34, "xx", 0, [](Obj *self, uint32_t *a) {
        if (gUpload->findsNone) return SegmentWithKey(self, a);
        return LogKey(a[0]), Answer(a[1], PackageOf(a[0]), 6);
    });
    // AddCustomPackageOf's entry has no value yet in the original (0x398815): not logged.
    F(kRegistry).Set(13, "xx", 0, [](Obj *, uint32_t *a) {
        static constexpr uint16_t kEntries[] = {0, 0, 1, 7, 0xffff, 0x8000};
        LogKey(a[0]);
        if (Draw(3) == 0) return 0xab00u; // left alone
        *At<uint16_t>(a[1]) = kEntries[Draw(6)];
        return 0xab01u;
    });
    U(uSegmentInfo).Set(10, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), 0x1010u; });
}

// ---- the outfit ----

inline uint32_t OneOf(std::mt19937 &rng, unsigned bits) // one flag, now and then several or none
{
    return rng() % 5 ? 1u << rng() % bits : uint32_t(rng() % (1u << bits));
}
inline void SetUploadOutfit(std::mt19937 &rng)
{
    Obj &outfit = S(sOutfit);
    outfit.Set(5, 0, gUpload->outfitType);
    outfit.Set(7, 0, gUpload->outfitInstance);
    outfit.Set(21, 0, OneOf(rng, 2)); // the valid parts: hair or not
    outfit.Set(22, 0, OneOf(rng, 7));
    outfit.Set(23, 0, OneOf(rng, 2));
    outfit.Set(24, 0, OneOf(rng, 4));
    outfit.Set(33, 0, OneOf(rng, 5));
    U(uBreedNames).Set(7, "xdd", 0, [](Obj *, uint32_t *a) {
        LogString(a[0]);
        Write(a[0], Pick(kTexts));
        return Bool(5);
    });
}

// ---- the overlays the face's material names ----

inline uint32_t FaceProperty(Obj *, uint32_t *a) // (name): the text or null
{
    const std::string name = At<const char>(a[0]);
    LogChars(name.c_str());
    if (name == "cafNumOverlays") return gUpload->overlayCount.empty() ? 0u : P(gUpload->overlayCount.c_str());
    for (unsigned i = 0; i < 4; ++i)
        if (name == "cafOverlay" + std::to_string(i)) return gUpload->overlays[i] == "none" ? 0u : P(gUpload->overlays[i].c_str());
    return 0;
}
// The catalogue's slot 20 has one argument more than a recorded slot can take.
inline uint32_t __fastcall FindOverlayProps(Obj *self, void *, nTSCASCore::SkinPtrVector *out, uint32_t ages, uint32_t genders,
                                            uint32_t species, uint32_t skinTone, uint32_t hairTone, uint32_t family, uint32_t category)
{
    for (uint32_t w : {svcfx::evCall + 0u, self->id, 20u, uint32_t(out->size()), ages & 0xff, genders & 0xff, species & 0xff, skinTone,
                       hairTone, family, category & 0xffff})
        Ev(w);
    for (uint32_t n = Draw(kParts + 1), first = Draw(kParts); n; --n) out->push_back(&S(sPart0 + (first + n) % kParts));
    return 0x2020;
}
// A family as the material writes it: the four words of its key, then what this code does not read.
inline std::string FamilyText(std::mt19937 &rng)
{
    static const char *const kForms[] = {"%08x-%08x-%08x-%08x,1,0x2", "%08x%08x%08x%08x", "{%08X-%08X-%08X-%08X},"};
    if (rng() % 8 == 0) return rng() % 2 ? "" : "00000001-0000";
    const Key key = NearZeroKey(rng() % 5);
    char text[64];
    std::snprintf(text, sizeof(text), kForms[rng() % 3], key.type, key.group, key.instance, key.resource);
    return text;
}
inline void SetOverlays(std::mt19937 &rng)
{
    static const char *const kCounts[] = {"", "0", "1", "2", "4", "5 overlays", "-1", "many"};
    gUpload->overlayCount = kCounts[rng() % 8];
    for (std::string &overlay : gUpload->overlays) overlay = rng() % 6 ? FamilyText(rng) : "none";
    S(sDefinition).Set(24, "x", 0, &FaceProperty);
    F(kSkins).table[20] = reinterpret_cast<void *>(&FindOverlayProps);
    for (unsigned i = 0; i < kParts; ++i) {
        S(sPart0 + i).Set(3, "x", 0, [](Obj *self, uint32_t *a) { return PutKey(a[0], gSim->partKeys[self->id - S(sPart0).id]); });
        S(sTexture0 + i).Set(3, 0, &S(sPart0 + i));
        S(sMesh0 + i).Set(3, 0, &S(sPart0 + i));
    }
    S(sCursor).Set(5, 0, 0, [](Obj *, uint32_t *) {
        static const char *const kUploadSubsets[] = {"body", "face", "hair", "FACE", "face_alpha"};
        return P(kUploadSubsets[(gSim->subset + gSim->subsets) % 5]);
    });
}

// ---- the web service, the XML file and the pictures ----

// (the XML writer, the products): the reference is passed by value, so given up here; what it writes is the writer's log.
inline uint32_t __fastcall WriteEnvironment(Obj *, void *, Obj *xml, const char *versions)
{
    LogXml(0x23, {xml == &U(uXml) ? "the writer" : "another", versions});
    --xml->refs;
    return Bool();
}
inline void SetUploadWriters()
{
    U(uWeb).table[23] = reinterpret_cast<void *>(&WriteEnvironment);
    U(uFileWriter).Set(3, "xx", 0, [](Obj *, uint32_t *a) { return Ev(a[0] != 0), Ev(a[1] & 0xff), 0x33u; }); // (the file, a byte)
    U(uFileWriter).Set(0, "dx", 0, [](Obj *, uint32_t *a) { return Fill(a[1], U(uXml)), Bool(); });
    Obj &xml = U(uXml);
    xml.table[3] = reinterpret_cast<void *>(&XmlDocument<3>);
    xml.table[4] = reinterpret_cast<void *>(&XmlText<4>);
    xml.table[5] = reinterpret_cast<void *>(&XmlText<5>);
    xml.table[8] = reinterpret_cast<void *>(&XmlTexts<8>);
    xml.table[9] = reinterpret_cast<void *>(&XmlText<9>);
    xml.table[10] = reinterpret_cast<void *>(&XmlText<10>);
}
inline void SetPictures()
{
    Obj &pictures = U(uPictures);
    pictures.Set(4, "d", 0x44u);
    pictures.Set(6, "d", 0x66u);
    pictures.Set(18, "p", 0x18u);
    pictures.Set(34, "dd", 0x34u);
    pictures.Set(35, 0, &gUpload->pictureKey);
    F(kThumbnails).Set(54, "ppdxd", 0, [](Obj *, uint32_t *a) { return Answer(a[3], M(mPicture), 4); });
}

// ---- the lot's family and people ----

inline uint32_t CopyFamily(Obj *, uint32_t *a) // (family, source group, package group, package, ids, resolved)
{
    for (const uint32_t list : {a[4], a[5]}) {
        auto *const ids = At<ContentNeighborIds>(list);
        Ev(uint32_t(ids->size()));
        ids->push_back(Draw(100));
    }
    return Bool();
}
inline uint32_t DeleteResources(Obj *, uint32_t *a) // (packages, 0)
{
    const auto *const packages = At<const std::vector<void *, GZServiceAllocator<void *>>>(a[0]);
    Ev(uint32_t(packages->size()));
    for (void *const package : *packages) Ev(svcfx::Norm(P(package)));
    return Bool();
}
inline void SetPeople(std::mt19937 &rng)
{
    Obj &family = U(uFamily);
    gUpload->uniqueId = uint32_t(rng());
    family.Set(31, 0, &U(uFamilyResource));
    family.Set(41, 0, uint32_t(rng() % 1000));
    family.Set(49, "x", 0, [](Obj *, uint32_t *a) { return Ev(a[0] & 0xff), gUpload->uniqueId; }); // a byte
    family.Set(50, "d", 0, [](Obj *, uint32_t *a) { return gUpload->uniqueId = a[0], 0x5050u; });
    U(uFamilyResource).Set(6, 0, uint32_t(rng()));
    F(kLots).Set(14, "dddpxx", 0, &CopyFamily);

    F(kGlobals).Set(10, 0, &U(uNeighbors));
    F(kGlobals).Set(24, 0, &F(kDefinitions));
    U(uNeighbors).Set(16, "dx", 0, [](Obj *, uint32_t *a) { // (id, a byte)
        Ev(a[1] & 0xff);
        return Draw(8) ? P(&U(uNeighbor0 + a[0] % kPeople)) : 0u;
    });
    U(uNeighbors).Set(23, "xd", 0, &DeleteResources);
    F(kDefinitions).Set(14, "d", 0, [](Obj *, uint32_t *a) { return Draw(8) ? P(&U(uPerson0 + a[0] % kPeople)) : 0u; });
    for (unsigned i = 0; i < kPeople; ++i) {
        U(uNeighbor0 + i).Set(15, 0, uint32_t(rng()) << 3 | i);
        U(uPerson0 + i).Set(39, 0, rng() % 6 ? 0xab00u : 0xab01u);
        U(uPerson0 + i).Set(67, 0, &U(uSourceFile0 + i));
        U(uSourceFile0 + i).Set(11, 0, uint32_t(rng() % 100));
    }
}

// Lays out the case's world on top of SimScope's, at the start of a body on each side.
class UploadScope {
public:
    explicit UploadScope(std::mt19937 &rng, Options options = {}) : sim(rng, options)
    {
        gUpload = &upload;
        gXmlLog.clear();
        gXmlFileOpen = false;
        for (unsigned i = 0; i < kUploadObjects; ++i) {
            U(i).Reset(500 + i);
            svcfx::AddRange(&U(i), sizeof(Obj), 0x73000000u + (i << 16));
        }
        svcfx::AddRange(&upload, sizeof(upload), 0x77000000u);
        upload.web = rng() % 8 != 0;
        upload.outfitType = uint32_t(rng());
        upload.outfitInstance = uint32_t(rng());
        F(kFramework).Set(5, "ddx", 0, &UploadService);
        F(kFramework).Set(3, "dxx", 0, &UploadClassObject);
        SetUploadPersist();
        SetUploadOutfit(rng);
        SetOverlays(rng);
        SetUploadWriters();
        SetPictures();
        SetPeople(rng);
        for (Obj &fake : svcfx::gObjs) CountQuietly(fake);
        for (Obj &fake : gMore) CountQuietly(fake);
        for (Obj &fake : gSimObjects) CountQuietly(fake);
        for (Obj &fake : gUploadObjects) CountQuietly(fake);
    }
    ~UploadScope() { gUpload = nullptr; }
    UploadScope(const UploadScope &) = delete;
    UploadScope &operator=(const UploadScope &) = delete;

    // The XML file's calls and every fake's count, once the side is done with them.
    void Log(Blob &b) const
    {
        sim.Log(b);
        for (const Obj &o : gUploadObjects) b.push_back(uint32_t(o.refs));
        b.push_back(uint32_t(gXmlLog.size()));
        b.insert(b.end(), gXmlLog.begin(), gXmlLog.end());
    }

    SimScope sim;
    Upload upload;
};

// ---- stand-ins ----

inline cRZFile *__fastcall StandXmlFile(cRZFile *self, void *, const cIGZString *path)
{
    Ev(0x1c0c07);
    LogString(P(path));
    ::new (static_cast<void *>(self)) cRZFile;
    self->SetPath(*path); // slot 13 asks for it
    return self;
}
inline bool __fastcall StandXmlOpen(cRZFile *, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    for (uint32_t w : {0x1c285du, access, creation, sharing}) Ev(w);
    return gXmlFileOpen = Draw(8) != 0;
}
inline bool __fastcall StandXmlClose(cRZFile *, void *)
{
    gXmlFileOpen = false;
    return Ev(0x1c0faa), true;
}
inline bool __cdecl StandCopyPath(const cIGZString &from, const cIGZString &to, uint32_t overwrite)
{
    Ev(0x1c0ff8);
    LogString(P(&from)), LogString(P(&to));
    Ev(overwrite & 0xff);
    return Draw(2) != 0;
}
inline bool __cdecl StandUniqueName(cRZString *name, cRZString *directory, const cRZString *extension)
{
    Ev(0x1c1853);
    LogString(P(name)), LogString(P(directory)), LogString(P(extension));
    if (Draw(2)) name->mString += "_1";
    return Draw(6) != 0; // not looked at
}
inline uint32_t __cdecl StandLength(const cIGZString &path)
{
    const uint32_t hash = PathHash(P(&path));
    return hash % 5 ? hash % 1000003 : 0xffffffff;
}
inline uint32_t __fastcall StandFramedPicture(void *self, void *, void *picture, const cRZString *path)
{
    Ev(0x396070);
    Ev(svcfx::Norm(P(self))), Ev(svcfx::Norm(P(picture)));
    LogString(P(path));
    return Bool(4);
}

inline void *const *ContentSlots()
{
    static const uint32_t kFaceOffsets[] = {0, 4, 0x1c, 0x20};
    return shape::Ours<Sys>(kFaceOffsets).face[3];
}

// A string the game keeps in a static that its initialiser builds (the harness does not run it).
class StaticName {
public:
    StaticName(uint32_t rva, const char *text) : name_(GameAddress<cRZString>(rva))
    {
        std::memcpy(saved_, static_cast<void *>(name_), sizeof(saved_));
        name_->Construct(text);
    }
    ~StaticName()
    {
        name_->Destruct();
        std::memcpy(static_cast<void *>(name_), saved_, sizeof(saved_));
    }
    StaticName(const StaticName &) = delete;
    StaticName &operator=(const StaticName &) = delete;

private:
    cRZString *name_;
    uint8_t saved_[sizeof(cRZString)];
};

struct UploadFixture : SimFixture {
    shape::StandIn xmlFile{0x1c0c07, const_cast<uint8_t *>(&cRZFile_StringConstructor), &StandXmlFile};
    shape::StandIn open{0x1c285d, shape::OurVirtualBody<cRZFile>(&cRZFile::Open), &StandXmlOpen};
    shape::StandIn close{0x1c0faa, shape::OurVirtualBody<cRZFile>(&cRZFile::Close), &StandXmlClose};
    shape::StandIn copy{0x1c0ff8, &cRZFile::CopyPath, &StandCopyPath};
    shape::StandIn unique{0x1c1853, &cRZFileName::MakeUniqueName, &StandUniqueName};
    shape::StandIn length{0x1c1b8b, &cRZFile::LengthOfPath, &StandLength};
    shape::StandIn framed{0x396070, shape::VirtualMemberCode(&cITSCustomContentSupport::WriteFramedPicture, ContentSlots()),
                          &StandFramedPicture};
    StaticName familyPackage{0x10d9ef8, "familySegmentForUpload.sims"};
    StaticName characterPackage{0x10d9f18, "characterSegmentForUpload_%08x.sims"};

    explicit UploadFixture(difftest::Context &context) : SimFixture(context) {}
};

} // namespace ccs3_test
