#include "gz/cGZVideoDecoderDshowGraph.h"

using Microsoft::WRL::ComPtr;

namespace dshow {

CMediaType::CMediaType() : AM_MEDIA_TYPE{}
{
    lSampleSize = 1;
    bFixedSizeSamples = TRUE;
}

void WINAPI FreeMediaType(AM_MEDIA_TYPE &type)
{
    if (type.cbFormat != 0) {
        ::CoTaskMemFree(type.pbFormat);
        type.cbFormat = 0;
        type.pbFormat = nullptr;
    }
    if (type.pUnk) {
        type.pUnk->Release();
        type.pUnk = nullptr;
    }
}

void WINAPI DeleteMediaType(AM_MEDIA_TYPE *type)
{
    if (!type) return;
    FreeMediaType(*type);
    ::CoTaskMemFree(type);
}

HRESULT GetPin(IBaseFilter *filter, PIN_DIRECTION direction, int32_t index, IPin **pin)
{
    *pin = nullptr;
    if (!filter) return E_POINTER;
    ComPtr<IEnumPins> pins;
    const HRESULT enumerated = filter->EnumPins(&pins);
    if (FAILED(enumerated)) return enumerated;
    ComPtr<IPin> next;
    while (pins->Next(1, next.ReleaseAndGetAddressOf(), nullptr) == S_OK) {
        PIN_DIRECTION itsDirection = static_cast<PIN_DIRECTION>(3); // neither, should the pin not say
        next->QueryDirection(&itsDirection);
        if (itsDirection == direction && index-- == 0) {
            *pin = next.Detach();
            return S_OK;
        }
    }
    return E_FAIL;
}

ComPtr<IPin> InputPin(IBaseFilter *filter, int32_t index)
{
    ComPtr<IPin> pin;
    GetPin(filter, PINDIR_INPUT, index, &pin);
    return pin;
}

ComPtr<IPin> OutputPin(IBaseFilter *filter, int32_t index)
{
    ComPtr<IPin> pin;
    GetPin(filter, PINDIR_OUTPUT, index, &pin);
    return pin;
}

ComPtr<IPin> PinOfType(IBaseFilter *filter, const GUID &majorType)
{
    ComPtr<IEnumPins> pins;
    if (FAILED(filter->EnumPins(&pins))) return nullptr;
    ComPtr<IPin> pin;
    ULONG fetched = 0;
    while (SUCCEEDED(pins->Next(1, pin.ReleaseAndGetAddressOf(), &fetched)) && fetched != 0) {
        ComPtr<IEnumMediaTypes> types;
        if (FAILED(pin->EnumMediaTypes(&types))) continue;
        AM_MEDIA_TYPE *type = nullptr;
        while (SUCCEEDED(types->Next(1, &type, &fetched)) && fetched != 0) {
            const bool found = type->majortype == majorType;
            DeleteMediaType(type);
            if (found) return pin;
        }
    }
    return nullptr;
}

} // namespace dshow
