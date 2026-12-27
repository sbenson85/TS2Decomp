#include "ts/cTSShoppingToken.h"

#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"

namespace {

constexpr uint32_t kInventoryTokenClassId = 0x4aba86f3;
constexpr uint32_t kInventoryTokenIid = 0x4aba86dd;
constexpr uint16_t kNewTokenFlags = 9;

// The token's properties.
constexpr int16_t kNeighborIdProperty = 0;
constexpr int16_t kTotalProperty = 1;       // two: the ten thousands, then the rest
constexpr int16_t kSecondTotalProperty = 3; // the same
constexpr int16_t kProductProperty = 5;
constexpr int16_t kCategoryProperty = 9;
constexpr int16_t kCategoryIndexProperty = 10;
constexpr int16_t kPriceProperty = 11;
constexpr int16_t kSecondPriceProperty = 12;
constexpr int16_t kFirstKeyProperty = 13;
constexpr int16_t kPropertiesPerKey = 8;

constexpr int32_t kTenThousand = 10000;

int16_t PropertyCount(cITSInventoryToken *token) { return static_cast<int16_t>(token->GetPropertyCount()); }

bool IsShoppingToken(cITSInventoryToken *token)
{
    if (!token || token->GetGuid() != cTSShoppingToken::kGuid) return false;
    const int16_t count = PropertyCount(token);
    return count >= kFirstKeyProperty && (count - kFirstKeyProperty) % kPropertiesPerKey == 0;
}

// A 32-bit word in two properties, the low half first.
uint32_t GetWord(cITSInventoryToken *token, int32_t property)
{
    const uint32_t low = token->GetProperty(static_cast<int16_t>(property));
    return low | static_cast<uint32_t>(token->GetProperty(static_cast<int16_t>(property + 1))) << 16;
}

void SetWord(cITSInventoryToken *token, int32_t property, uint32_t word)
{
    token->SetProperty(static_cast<int16_t>(property), static_cast<int16_t>(word));
    token->SetProperty(static_cast<int16_t>(property + 1), static_cast<int16_t>(word >> 16));
}

} // namespace

cTSShoppingToken::cTSShoppingToken(cITSInventoryToken *token)
{
    if (IsShoppingToken(token)) mToken = token;
}

cTSShoppingToken::~cTSShoppingToken() = default;

void cTSShoppingToken::Set(cITSInventoryToken *token)
{
    Clear();
    if (IsShoppingToken(token)) mToken = token;
}

void cTSShoppingToken::Clear() { mToken = nullptr; }

void cTSShoppingToken::MakeToken()
{
    if (mToken) return;
    GZCOM()->GetClassObject(kInventoryTokenClassId, kInventoryTokenIid, mToken.AsPPVoid());
    mToken->SetGuid(kGuid);
    mToken->SetFlags(kNewTokenFlags);
}

uint16_t cTSShoppingToken::Property(int16_t property) const
{
    return mToken ? mToken->GetProperty(property) : static_cast<uint16_t>(0);
}

uint16_t cTSShoppingToken::GetNeighborId() const { return Property(kNeighborIdProperty); }
uint16_t cTSShoppingToken::GetProduct() const { return Property(kProductProperty); }
uint16_t cTSShoppingToken::GetCategoryIndex() const { return Property(kCategoryIndexProperty); }
uint16_t cTSShoppingToken::GetPrice() const { return Property(kPriceProperty); }
uint16_t cTSShoppingToken::GetSecondPrice() const { return Property(kSecondPriceProperty); }

int32_t cTSShoppingToken::GetKeyCount() const
{
    return mToken ? (PropertyCount(mToken.Get()) - kFirstKeyProperty) / kPropertiesPerKey : 0;
}

bool cTSShoppingToken::GetKey(int16_t index, cGZPersistResourceKey *out) const
{
    if (index < 0 || index >= GetKeyCount()) return false;
    const int32_t first = kFirstKeyProperty + index * kPropertiesPerKey;
    out->type = GetWord(mToken.Get(), first);
    out->group = GetWord(mToken.Get(), first + 2);
    out->instance = GetWord(mToken.Get(), first + 4);
    out->resource = GetWord(mToken.Get(), first + 6);
    return true;
}

void cTSShoppingToken::SetProperty(int16_t property, int16_t value)
{
    MakeToken();
    mToken->SetProperty(property, value);
}

void cTSShoppingToken::SetAmount(int16_t property, int32_t amount)
{
    const auto tenThousands = static_cast<uint16_t>(amount / kTenThousand);
    SetProperty(property, static_cast<int16_t>(tenThousands));
    SetProperty(property + 1, static_cast<int16_t>(amount - tenThousands * kTenThousand));
}

void cTSShoppingToken::SetNeighborId(int16_t neighborId) { SetProperty(kNeighborIdProperty, neighborId); }
void cTSShoppingToken::SetTotal(int32_t total) { SetAmount(kTotalProperty, total); }
void cTSShoppingToken::SetSecondTotal(int32_t total) { SetAmount(kSecondTotalProperty, total); }
void cTSShoppingToken::SetProduct(int16_t product) { SetProperty(kProductProperty, product); }
void cTSShoppingToken::SetCategory(int16_t category) { SetProperty(kCategoryProperty, category); }
void cTSShoppingToken::SetCategoryIndex(int16_t index) { SetProperty(kCategoryIndexProperty, index); }
void cTSShoppingToken::SetPrice(int16_t price) { SetProperty(kPriceProperty, price); }
void cTSShoppingToken::SetSecondPrice(int16_t price) { SetProperty(kSecondPriceProperty, price); }

void cTSShoppingToken::SetKeys(const nTSCASCore::ResourceKeyVector &keys)
{
    if (mToken) {
        int16_t dropped;
        while (PropertyCount(mToken.Get()) > kFirstKeyProperty) mToken->PopProperty(&dropped);
    } else {
        MakeToken();
    }

    int32_t property = kFirstKeyProperty;
    for (const cGZPersistResourceKey &key : keys) {
        SetWord(mToken.Get(), property, key.type);
        SetWord(mToken.Get(), property + 2, key.group);
        SetWord(mToken.Get(), property + 4, key.instance);
        SetWord(mToken.Get(), property + 6, key.resource);
        property += kPropertiesPerKey;
    }
}
