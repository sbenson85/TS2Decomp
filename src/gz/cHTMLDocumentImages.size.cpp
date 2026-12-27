// The images of an HTML page: asked of the WWW system once for each URL, kept, and handed to every element that shows
// them; and the messages the page gets, about them and about its layout.
#include "gz/cHTMLDocument.h"

#include "gz/GZCOM.h"
#include "gz/cGZGimexFactory.h"
#include "gz/cGZWWWSystem.h"
#include "gz/cGZWinHTML.h"
#include "gz/cIGZBuffer.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZMessage2Standard.h"

#include <algorithm>

namespace {

constexpr uint32_t kImageLoaderClass = 0xa2ffb5d3; // cGZGimexFactory
constexpr uint32_t kLoadedFormat = 1;              // of the images' pixels
constexpr uint32_t kRequestStarting = 0xffffffff;  // Image::request while RequestText runs, which may bring the image

} // namespace

void cHTMLDocument::RequestImage(cHTMLImageRequester *requester, const cRZString *url)
{
    // DEVIATION(ub-fix): 0x986d01 calls the WWW system although Init takes a page without one.
    if (!mWWWSystem) return;

    mLock.Lock();
    const auto known = mImages.find(*url);
    if (known != mImages.end()) {
        Image &image = known->second;
        if (!image.image) {
            requester->SetImageSource(this);
            image.requesters.push_back(requester);
        } else if (requester->SetImage(image.image, url, 0)) {
            SetLaidOut(false);
        }
        mLock.Unlock();
        return;
    }

    Image &image = mImages[*url];
    image.requesters.push_back(requester);
    mLock.Unlock();
    requester->SetImageSource(this);
    image.request = kRequestStarting;
    const uint32_t request = mWWWSystem->RequestText(url, this, kDeliverAsFile, 0, true);
    mLock.Lock();
    if (image.request == kRequestStarting) image.request = request;
    mLock.Unlock();
}

void cHTMLDocument::ImageArrived(const cGZWWWOperation *result)
{
    cRZString path;
    path.mString = result->mData;
    mLock.Lock();
    const auto known = mImages.find(result->mUrl);
    if (known != mImages.end()) {
        Image &image = known->second;
        if (image.image) {
            image.image->Release();
            image.image = nullptr;
        }
        if (result->mSucceeded) {
            if (!result->mDataIsFileName) {
                // The loader reads files only.
                cRZString data;
                data.mString.swap(path.mString);
                MakeTempFile(&path, nullptr);
                cRZFile file(path);
                if (file.Open(2, 1, 0)) {
                    file.Write(data.mString.data(), data.Strlen());
                    file.Close();
                }
            }
            LoadImage(path, &image.image);
            if (!result->mDataIsFileName) PathDelete(&path);
        }
        image.request = 0;

        if (!image.requesters.empty()) {
            bool changesLayout = false;
            for (cHTMLImageRequester *requester : image.requesters) {
                changesLayout |= requester->SetImage(image.image, &result->mUrl, 0);
            }
            if (changesLayout) {
                PostLayout();
            } else {
                PostRepaint();
            }
            image.requesters.clear();
        }
    }
    mLock.Unlock();
}

void cHTMLDocument::LoadImage(const cRZString &path, cIGZBuffer **image)
{
    if (!mImageLoader) {
        void *loader = nullptr;
        GZCOM()->GetClassObject(kImageLoaderClass, cIGZGimexFactory::kIid, &loader);
        mImageLoader = static_cast<cIGZGimexFactory *>(loader);
    }
    if (mImageLoader) mImageLoader->NewFromFile(path, image, kLoadedFormat);
}

void cHTMLDocument::DropImages()
{
    mLock.Lock();
    for (auto entry = mImages.begin(); entry != mImages.end();) {
        Image &image = entry->second;
        if (image.request == 0) {
            ++entry;
            continue;
        }
        for (cHTMLImageRequester *requester : image.requesters) requester->SetImage(nullptr, nullptr, 0);
        mWWWSystem->Cancel(image.request);
        entry = mImages.erase(entry);
    }
    mLock.Unlock();
}

void cHTMLDocument::CancelImage(cHTMLImageRequester *requester)
{
    mLock.Lock();
    for (auto entry = mImages.begin(); entry != mImages.end();) {
        Image &image = entry->second;
        if (std::erase(image.requesters, requester) != 0 && image.requesters.empty()) {
            mWWWSystem->Cancel(image.request);
            entry = mImages.erase(entry);
        } else {
            ++entry;
        }
    }
    mLock.Unlock();
}

bool cHTMLDocument::DoMessage(void *message)
{
    auto *const standard = static_cast<cIGZMessage2Standard *>(message);
    switch (standard->GetType()) {
    case cGZWWWSystem::kMessageDone:
        ImageArrived(static_cast<const cGZWWWOperation *>(standard->GetVoid3()));
        return true;
    case kLayoutMessage:
        SetLaidOut(false);
        PostRepaint();
        if (mWindow) mWindow->PostPageLaidOut();
        return true;
    case kRepaintMessage:
        if (mWindow) mWindow->Invalidate();
        return true;
    default:
        return false;
    }
}

void cHTMLDocument::PostToSelf(uint32_t type)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    mMessageServer->GeneralMessagePostToTarget(message.Get(), this);
}

void cHTMLDocument::PostRepaint()
{
    PostToSelf(kRepaintMessage);
}

void cHTMLDocument::PostLayout()
{
    PostToSelf(kLayoutMessage);
}
