#pragma once
// cTSUIThumbnailFactory: what every thumbnail factory shares. A factory draws the pictures of one resource type for the
// thumbnail service (cITSUIThumbnailFactory) and is also the persist resource factory that loads those pictures from the
// thumbnail packages and stores them there (cGZPersistResourceFactory). RVAs are 1.18.0.187.
//
// Abstract: Render is each kind's own. Its one direct subclass is cTSUIThumbnailFactorySceneBased.
#include "gz/cGZPersistResourceFactory.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSUIThumbnailService.h" // cITSUIThumbnailFactory, cITSUIThumbnailFactoryContext

#include <cstddef>
#include <cstdint>

class cTSUIThumbnailFactory : public cGZPersistResourceFactory, public cITSUIThumbnailFactory {
public:
    static constexpr uint32_t kVTable = 0xe02254;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xe02288; // and its cITSUIThumbnailFactory face's
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();

    cTSUIThumbnailFactory();                    // 0x7caa63
    ~cTSUIThumbnailFactory() noexcept override; // 0x7caaa0; slot 7 the deleting destructor 0x7caae3

    // ---- cIGZUnknown ----
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0 (0x7cac8b)
    uint32_t AddRef() override;                              // slot 1 (0x7cab10)
    uint32_t Release() override;                             // slot 2 (0x7cacd0)

    // ---- cGZPersistResourceFactory: pictures are stored as image resources ----
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t loadFlags,
                        uint32_t reserved) override;                                   // slot 3 (0x7cab15)
    bool CreateResource(uint32_t type, uint32_t riid, void **out) override;             // slot 9: false
    bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override; // slot 10: false
    bool WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record) override; // slot 11 (0x7cacd5)

    // ---- cITSUIThumbnailFactory (+0x10) ----
    cIGZPersistResourceFactory *GetResourceFactory() override;         // slot 3
    bool Init() override;                                              // slot 4: true
    bool Shutdown() override;                                          // slot 5: lets go of the context
    void SetContext(cITSUIThumbnailFactoryContext *context) override;  // slot 6
    void ResolveKey(cGZPersistResourceKey *key) override;              // slot 7: the key as it is
    bool RenderWithProperties(uint32_t loadFlags, cIGZUnknown *properties, uint32_t instance, uint32_t resource,
                              uint32_t iid, void **out) override;      // slot 8: false

protected:
    cRZAutoRefCount<cITSUIThumbnailFactoryContext> mContext; // +0x14: what to draw besides the key
};
static_assert(sizeof(cTSUIThumbnailFactory) == 0x18, "cTSUIThumbnailFactory: 0x18 bytes");

// The constructor's code, for the hook table: the class is abstract, so nothing can build one in place.
extern "C" const uint8_t cTSUIThumbnailFactory_Constructor;
