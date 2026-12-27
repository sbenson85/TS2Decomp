// cManifestXMLHandler, the content log's XML handler: the constructor 0xc3cf92 (0xc3e36f clears one word for it), the
// destructors 0xc3d176 / 0xc3d2b6, the slots 0xc3e1e9 / 0xc3de50 / 0xc3dda0 / 0xc3dd0e and the folded ones, the tag lookup
// 0xc3dced and the element constructor 0xc3cea5. Each side's object is called through its own vtables.
// The attachment 0xc3e295 is in ts_startup_content.cpp (ReadContentLog).
//
// Narrowing (0xc3dda0 EndElement): for a uContentDef without one of its attributes the original dereferences the map::find
// end iterator without comparing to end; ours, run alone there, takes an empty text.
#include "startup_content_world.h"

#include "ts_services_fixture.h"

#include "ts/cTSStartupControllerManifest.h"

namespace startup_content {

using Handler = cManifestXMLHandler;

Handler *Make(difftest::Context &ctx, int side, std::vector<uint32_t> *controllerVector)
{
    if (side != 0) return new Handler(controllerVector);
    using Construct = Handler *(__fastcall *)(void *, void *, std::vector<uint32_t> *);
    return ctx.Original<Construct>(0xc3cf92)(::operator new(sizeof(Handler)), nullptr, controllerVector);
}
void LogHandler(const Handler &handler)
{
    for (const Handler::XmlElement &element : handler.mElementStack) {
        Log("element %u text %s", element.mTagId, element.mText.ToChar());
        for (const auto &[name, value] : element.mAttributes) Log("  %s=%s", name.ToChar(), value.ToChar());
    }
    for (const cRZString &id : handler.mContentIds) Log("id %s", id.ToChar());
    for (const cRZString &version : handler.mContentVersions) Log("version %s", version.ToChar());
    Log("references %u", handler.mRefCount);
}

DIFF_TEST(StartupManifest_Elements, 0xc3cf92)
{
    svcfx::AllocatorScope allocator;
    shape::DeleteRecorder deletes;
    Lines logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        std::vector<uint32_t> controllerVector;
        Handler *handler = Make(ctx, side, &controllerVector);
        Log("tags %u %u, words %u %u %d", static_cast<unsigned>(handler->mTagMap.size()), handler->mTagMap.begin()->second,
            handler->mUnidentified30, static_cast<unsigned>(handler->mUnidentified34.mString.size()),
            handler->mUnidentified54 == &controllerVector);
        LogHandler(*handler);

        cIGZExpatContentHandler *content = handler;
        Log("text outside %d", content->CharacterData("lost", 4));
        const char *none[] = {nullptr};
        const char *definition[] = {"uContentVer", "2.5", "uContentId", "Package", "uContentId", "again", nullptr};
        const char *second[] = {"uContentId", "Other", "uContentVer", "", nullptr};
        Log("%d", content->StartElement("uContentList", none, 0, 0));
        Log("%d", content->CharacterData("list text", 4));
        Log("%d", content->StartElement("uContentDef", definition, 3, 3));
        Log("%d", content->CharacterData("definition", 10));
        Log("%d", content->CharacterData(" more", 3));
        LogHandler(*handler);
        Log("%d", content->EndElement("uContentDef"));
        LogHandler(*handler);
        Log("%d", content->StartElement("ucontentdef", none, 0, 0));
        LogHandler(*handler);
        Log("%d", content->EndElement("ucontentdef"));
        Log("%d", content->StartElement("uContentDef", second, 2, 2));
        Log("%d", content->EndElement("uContentDef"));
        LogHandler(*handler);

        Log("others %d %d %d %d %d %d", content->StartCdataSection(), content->EndCdataSection(),
            content->UnidentifiedSlot8(1, 2), content->UnidentifiedSlot9(3), content->InternalParsedEntityDecl("a", "b"),
            content->NotationDecl("a", "b", "c", "d"));
        Log("faces %d %d %d %d %d", static_cast<cIGZExpatCommentHandler *>(handler)->Comment("c"),
            static_cast<cIGZExpatDefaultHandler *>(handler)->Default("d", 1),
            static_cast<cIGZExpatDtdHandler *>(handler)->UnparsedEntityDecl("a", "b", "c", "d", "e"),
            static_cast<cIGZExpatExternalEntityReferenceHandler *>(handler)->UnidentifiedExternalEntityReference(1, 2, 3, 4, 5),
            static_cast<cIGZExpatProcessingInstructionHandler *>(handler)->ProcessingInstruction("t", "d"));

        for (uint32_t iid : {1u, 0x4b6b9c9bu, 0x6b6b9ca9u, 0x6b6b9ca6u, 0x4b6b9ca3u, 0x4b6b9c9fu, 0x6b6b9cadu, 0u, 0x6b6b9caau}) {
            void *out = handler;
            const bool answered = handler->QueryInterface(iid, &out);
            Log("query %x: %d +%d, %u", iid, answered,
                static_cast<int>(static_cast<char *>(out) - reinterpret_cast<char *>(handler)), handler->mRefCount);
        }
        Log("count %u", static_cast<cIGZExpatDtdHandler *>(handler)->AddRef());
        Log("count %u", handler->AddRef());
        while (handler->mRefCount > 1) Log("release %u", handler->Release());
        deletes.Begin();
        const uint32_t last = handler->Release();
        deletes.End();
        Log("last %u, deleted %d of size %x", last, deletes.Deleted(handler), deletes.At(deletes.Count() - 1).size);
        deletes.Release();
        logs[side] = gLog;
    }
    Compare(ctx, "elements", logs[0], logs[1]);
    if (!Has(logs[1], "id Package") || !Has(logs[1], "version 2.5")) ctx.Fail("elements: the definition");
}

// Everything the handler allocated goes with it, elements still open included; a release at zero references deletes too.
DIFF_TEST(StartupManifest_Destroy, 0xc3d2b6)
{
    svcfx::AllocatorScope allocator;
    for (int side = 0; side < 2; ++side) {
        difftest::AllocationCounter allocations;
        std::vector<uint32_t> controllerVector;
        Handler *handler = Make(ctx, side, &controllerVector);
        const char *attributes[] = {"uContentId", "a name longer than a short string", "uContentVer", "1", nullptr};
        for (const char *name : {"uContentDef", "other"}) handler->StartElement(name, attributes, 2, 2);
        handler->StartElement("uContentDef", attributes, 2, 2);
        handler->EndElement("uContentDef");
        const uint32_t left = handler->Release();
        allocations.Stop();
        if (left != 0 || allocations.Blocks() != 0)
            ctx.Fail("side %d: %u references, %u blocks left", side, left, static_cast<unsigned>(allocations.Blocks()));
    }
}

DIFF_TEST(StartupManifest_MissingAttribute, 0xc3dda0)
{
    svcfx::AllocatorScope allocator;
    std::vector<uint32_t> controllerVector;
    Handler *handler = Make(ctx, 1, &controllerVector);
    const char *noVersion[] = {"uContentId", "Name", nullptr};
    handler->StartElement("uContentDef", noVersion, 1, 1);
    handler->EndElement("uContentDef");
    if (handler->mContentIds.size() != 1 || handler->mContentVersions.size() != 1 || !handler->mContentVersions[0].IsEmpty())
        ctx.Fail("a definition without a version");
    handler->Release();
}

} // namespace startup_content
