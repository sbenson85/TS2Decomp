// Loading and saving the pictures of custom paintings (src/ui/CustomPaintingHelpers.h). Built /O1.
#include "ui/CustomPaintingHelpers.h"

#include "gz/StretchBlit.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/UtilitiesE.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cImageData.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSGResource.h"
#include "sg/cShape.h"
#include "sg/cTextureImage.h"
#include "sg/cTextureManager.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistSystem.h"
#include "ui/ThumbnailRecordIO.h"
#include "world/PersistService.h"

using namespace nGZSceneGraph;

namespace custom_painting {

namespace {

constexpr uint32_t kColorFormat8888 = 9;

constexpr char kTextureSuffix[] = "_txtr";
constexpr char kMaterialSuffix[] = "_txmt";

int32_t WidthOf(const cGZRect &rect) { return rect.right - rect.left; }
int32_t HeightOf(const cGZRect &rect) { return rect.bottom - rect.top; }

// 0xb70d20 and 0xb70cf0: another width or height, the middle where it was.
void SetWidth(cGZRect *rect, int32_t width)
{
    rect->left += (WidthOf(*rect) - width) / 2;
    rect->right = rect->left + width;
}
void SetHeight(cGZRect *rect, int32_t height)
{
    rect->top += (HeightOf(*rect) - height) / 2;
    rect->bottom = rect->top + height;
}

// The largest part of either rectangle that has the other's shape.
void MatchAspect(bool letterbox, cGZRect *source, cGZRect *target)
{
    const int32_t sourceWidth = WidthOf(*source), sourceHeight = HeightOf(*source);
    const int32_t targetWidth = WidthOf(*target), targetHeight = HeightOf(*target);
    const bool sourceIsNarrower = targetHeight * sourceWidth < targetWidth * sourceHeight;
    if (letterbox) {
        if (sourceIsNarrower) {
            SetWidth(target, targetHeight * sourceWidth / sourceHeight);
        } else {
            SetHeight(target, targetWidth * sourceHeight / sourceWidth);
        }
    } else if (sourceIsNarrower) {
        SetHeight(source, targetHeight * sourceWidth / targetWidth);
    } else {
        SetWidth(source, targetWidth * sourceHeight / targetHeight);
    }
}

// 0xc25390 (__cdecl): the name with the group of the package before it. False, the name as it was, when `segment` is not
// a package of the game's.
bool QualifyName(cIGZString *name, cIGZUnknown *segment)
{
    cRZAutoRefCount<cITSPersistDBSegment> package;
    if (!segment || !segment->QueryInterface(cITSPersistDBSegment::kIid, package.AsPPVoid())) return false;
    return ResolveResourceName(name, name->ToChar(), package->GetSegmentGroup(), nullptr);
}

// 0xb40c00 (__cdecl): gives the resource its name in the package and saves it there.
bool SaveResource(cISGResource *resource, const cRZString &name, cIGZUnknown *segment)
{
    if (!resource || !segment) return false;
    cRZString fullName(name);
    QualifyName(&fullName, segment);
    resource->AssignAndSubmit(fullName.ToChar(), segment);
    auto *const manager = static_cast<cIGZPersistResourceManager *>(nTSWorld::PersistSystem()->GetResourceManager());
    cIGZPersistResource *const saved = resource->GetPersistResource();
    return manager->SaveResourceTo(saved, saved->GetKey(), static_cast<cIGZPersistDBSegment *>(segment)) != 0;
}

cRZString WithSuffix(const cIGZString &name, const char *suffix)
{
    cRZString result(name);
    result.mString += suffix;
    return result;
}

} // namespace

void __cdecl FitRects(uint32_t fit, cGZRect *source, cGZRect *target)
{
    const int32_t sourceWidth = WidthOf(*source), sourceHeight = HeightOf(*source);
    const int32_t targetWidth = WidthOf(*target), targetHeight = HeightOf(*target);
    const bool isScaled = (fit & (kFitCrop | kFitLetterbox)) != 0;
    const bool mayGrow = isScaled && (fit & kFitMayGrow);
    const bool mayShrink = isScaled && (fit & kFitMayShrink);
    const bool keepsAspect = (fit & kFitKeepAspect) != 0;
    const bool letterbox = (fit & kFitLetterbox) != 0;
    const bool isTooWide = sourceWidth > targetWidth;
    const bool isTooHigh = sourceHeight > targetHeight;

    if (!isTooWide && !isTooHigh) {
        if (!mayGrow) {
            SetWidth(target, sourceWidth);
            SetHeight(target, sourceHeight);
        } else if (keepsAspect) {
            MatchAspect(letterbox, source, target);
        }
    } else if (isTooWide && isTooHigh) {
        if (!mayShrink) {
            SetWidth(source, targetWidth);
            SetHeight(source, targetHeight);
        } else if (keepsAspect) {
            MatchAspect(letterbox, source, target);
        }
    } else if (isTooHigh) {
        if (keepsAspect && letterbox && mayShrink) {
            SetWidth(target, targetHeight * sourceWidth / sourceHeight);
        } else if (keepsAspect && letterbox && mayGrow) {
            SetHeight(source, targetHeight * sourceWidth / targetWidth);
        } else {
            if (keepsAspect || !mayShrink) SetHeight(source, targetHeight);
            if (keepsAspect || !mayGrow) SetWidth(target, sourceWidth);
        }
    } else {
        // Not quite the same the other way round: a picture that may only grow is not made to fill the height.
        if (keepsAspect && letterbox && mayShrink) {
            SetHeight(target, targetWidth * sourceHeight / sourceWidth);
        } else {
            if (keepsAspect || !mayShrink) SetWidth(source, targetWidth);
            if (keepsAspect || !mayGrow) SetHeight(target, sourceHeight);
        }
    }
}

bool __cdecl DrawPictureFile(const cIGZString &path, cIGZBuffer *buffer, uint32_t fit)
{
    if (!buffer || !cRZFile::PathExists(path)) return false;
    cRZAutoRefCount<cIGZGimexFactory> loader;
    if (!picture_record::FindGimexFactory(loader.AsPPVoid())) return false;
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!loader->NewFromFile(path, picture.AsOut(), kColorFormat8888)) return false;
    cGZRect source = *picture->GetBoundsPtr();
    cGZRect target = *buffer->GetBoundsPtr();
    FitRects(fit, &source, &target);
    StretchBlit(buffer, picture.Get(), &source, &target, nullptr);
    return true;
}

bool __cdecl LoadPictureFile(const cIGZString &path, cIGZBuffer *buffer, uint32_t fit, uint32_t background)
{
    return buffer && buffer->Fill(background, nullptr) && DrawPictureFile(path, buffer, fit);
}

bool __cdecl LoadPictureThumbnail(const cIGZString &path, cIGZBuffer *buffer, uint32_t background)
{
    return LoadPictureFile(path, buffer, kFitMayShrink | kFitKeepAspect | kFitLetterbox, background);
}

bool __cdecl SaveTexture(cIGZBuffer *picture, const cIGZString &name, cIGZUnknown *segment)
{
    if (!picture || !segment) return false;
    cRZString fullName(name);
    QualifyName(&fullName, segment);
    cRZAutoRefCount<cITexture> texture;
    MakeTextureFromBuffer(picture, texture.AsPPVoid(), fullName.ToChar(), true);
    cRZAutoRefCount<cITextureImage> textureImage;
    if (!texture->QueryInterface(cITextureImage::kIid, textureImage.AsPPVoid())) return false;
    const cRZAutoRefCount<cIImageData> image(static_cast<cIImageData *>(textureImage->GetImage()));
    return SaveResource(image->GetResource(), WithSuffix(name, kTextureSuffix), segment);
}

bool __cdecl SaveMaterial(const cIGZString &templateName, const cIGZString &name, cIGZUnknown *segment)
{
    if (!segment) return false;
    const ShapeMaterialHandle handle(templateName.ToChar());
    cIMaterialManager *const materials = GetCachedQueriedObject();
    auto *const templateMaterial = static_cast<cIMaterialDefinition *>(materials->GetInfo(handle.mIndex).material);
    if (!templateMaterial) return false;

    const cRZAutoRefCount<cIMaterialDefinition> material(templateMaterial->Clone());
    cRZString textureName(name);
    QualifyName(&textureName, segment);
    material->SetProperty("stdMatBaseTextureName", textureName.ToChar());
    material->SetProperty("stdMatBaseTextureEnabled", "true");
    material->SetProperty("kRemoveFromSegmentWhenUnused", "true");
    material->SetMaterialName(name.ToChar());
    materials->AddMaterial(material.Get(), 2);
    return SaveResource(material->GetResource(), WithSuffix(name, kMaterialSuffix), segment);
}

} // namespace custom_painting
