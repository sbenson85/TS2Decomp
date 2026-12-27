#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZLegacyImage;
class cIGZString;

// The folders window class's face (GZWinFolders, iid 0xa13351b8, cGZWinFolders' +0 vtable 0xe59ed0, 21 slots).
class cIGZWinFolders : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xa13351b8;
    static constexpr uint32_t kClassID = 0x078e8055; // cGZWinFolders' COM class
    virtual void *GetWindow() = 0;                                                  // 3 (folded 0x1c04e0: this + 4)
    virtual bool AddElement(const cIGZString *text, int32_t data) = 0;              // 4 (0x96b677)
    virtual bool InsertElement(uint32_t index, const cIGZString *text, int32_t data) = 0; // 5 (0x96b6c8)
    virtual bool SelectByData(int32_t data) = 0;                                    // 6 (0x96c627)
    virtual bool SelectByText(const cIGZString *text) = 0;                          // 7 (0x96c5b9)
    virtual bool RemoveElements(int32_t startIndex, uint32_t count) = 0;            // 8 (0x96b8e3)
    virtual void ClearElements() = 0;                                               // 9 (0x96b8cc)
    virtual bool GetSelectedText(cIGZString *text) = 0;                             // 10 (0x96be60)
    virtual bool GetSelectedData(int32_t *data) = 0;                                // 11 (0x96be42)
    virtual void SetFontObject(cIGZFont *font) = 0;                                 // 12 (0x96c45d)
    virtual bool GetFont(uint32_t *font) = 0;                                       // 13 (0x96be29): the font id
    virtual bool SetFont(uint32_t font) = 0;                                        // 14 (0x96c48a)
    virtual void SetImage(cIGZLegacyImage *image) = 0;                              // 15 (0x96c544)
    virtual cIGZLegacyImage *GetImage() = 0;                                        // 16 (folded 0x2112e7)
    virtual bool RebuildRows() = 0;                                                 // 17 (0x96c057)
    virtual void GetElementCount(uint32_t *count) = 0;                              // 18 (0x96bd8c; eax-ignored: scratch pointer to count out-param; callers ignore eax)
    virtual bool GetElementWithData(int32_t index, cIGZString *text, int32_t *data) = 0; // 19 (0x96bddd)
    virtual bool GetElement(int32_t index, cIGZString *text) = 0;                   // 20 (0x96bd9b)
};
