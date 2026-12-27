#pragma once
// The two sides of loading the images of an HTML page (RTTI names; RVAs 1.18.0.187).
#include <cstdint>

class cHTMLImageRequester;
class cIGZBuffer;
class cRZString;

// cHTMLDocument's face to the elements that asked it for an image.
class cHTMLImageSource {
public:
    virtual void CancelImage(cHTMLImageRequester *requester) = 0; // slot 0, 0x97e750 (ret 4)
};

// An element that shows an image: cHTMLIMG, cHTMLTABLE, cHTMLTR and cHTMLTD.
class cHTMLImageRequester {
public:
    // Slot 0: an image is on its way from `source`, which must be told when the element goes first.
    virtual void SetImageSource(cHTMLImageSource *source) = 0;
    // Slot 1: here it is. True when the element's size changes with it.
    // The last argument is 0 in every call and no implementation reads it.
    virtual bool SetImage(cIGZBuffer *image, const cRZString *url, uint32_t unidentified) = 0;
};
