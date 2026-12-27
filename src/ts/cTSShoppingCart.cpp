#include "ts/cTSShoppingCart.h"

#include "game/vtable.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSInventory.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimulator.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/NeighborLookup.h"

#include <algorithm>

namespace {

// Person data of a Sim on the lot, and attribute of a neighbour.
constexpr uint32_t kFamilyNumber = 0x3d;

constexpr uint32_t kShoppingExpense = 6;
constexpr uint16_t kPurgeFlag = 4;       // marks a token for cITSInventory::PurgeMarkedTokens
constexpr int16_t kCategoryProperty = 9; // of the rack's token (cTSShoppingToken::SetCategory)

cITSSimulator *Simulator() { return static_cast<cITSSimulator *>(TSGlobals()->GetSimulator()); }

cITSFamilyManager *Families() { return As<cITSFamilyManager>(TSGlobals()->GetFamilyManager()); }

// The inventory of the lot being played, null without one.
cITSInventory *CurrentLotInventory()
{
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    const int32_t lot = business_ui::CurrentLotNumber();
    return neighborhood ? As<cITSInventory>(neighborhood->GetLotInventory(lot)) : nullptr;
}

// Finds the token of the rack that sells an owner's clothes of one category at these prices.
class cClothingTokenFilter : public cITSInventoryTokenFilter {
public:
    cClothingTokenFilter(int32_t neighborId, int32_t categoryIndex, int32_t price, int32_t secondPrice)
        : mNeighborId(static_cast<uint16_t>(neighborId)), mPrice(static_cast<uint16_t>(price)), mSecondPrice(secondPrice),
          mCategoryIndex(static_cast<uint16_t>(categoryIndex))
    {
    }

    bool Accept(cITSInventoryToken *candidate) override // 0x47f400
    {
        const cTSShoppingToken token(candidate);
        return !token.IsEmpty() && token.GetNeighborId() == mNeighborId && token.GetProduct() == mProduct &&
               token.GetPrice() == mPrice && static_cast<int16_t>(token.GetSecondPrice()) == mSecondPrice &&
               token.GetCategoryIndex() == mCategoryIndex;
    }

private:
    uint16_t mNeighborId;                            // +0x04
    uint16_t mProduct = cTSShoppingToken::kClothing; // +0x06
    uint16_t mPrice;                                 // +0x08
    int32_t mSecondPrice;                            // +0x0c
    uint16_t mCategoryIndex;                         // +0x10
};

// The same for the pets' collars, which have no categories.
class cCollarTokenFilter : public cITSInventoryTokenFilter {
public:
    cCollarTokenFilter(int32_t neighborId, int32_t price, int32_t secondPrice)
        : mNeighborId(static_cast<uint16_t>(neighborId)), mPrice(static_cast<uint16_t>(price)), mSecondPrice(secondPrice)
    {
    }

    bool Accept(cITSInventoryToken *candidate) override // 0x47f4b0
    {
        const cTSShoppingToken token(candidate);
        return !token.IsEmpty() && token.GetNeighborId() == mNeighborId && token.GetProduct() == mProduct &&
               token.GetPrice() == mPrice && static_cast<int16_t>(token.GetSecondPrice()) == mSecondPrice;
    }

private:
    uint16_t mNeighborId;                           // +0x04
    uint16_t mProduct = cTSShoppingToken::kCollars; // +0x06
    uint16_t mPrice;                                // +0x08
    int32_t mSecondPrice;                           // +0x0c
};

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

} // namespace

// ---- cTSShoppingCartBase ---------------------------------------------------------------------------------------------

void cTSShoppingCartBase::SetFamily(cITSFamily *family)
{
    mFamily = family;
    mFunds = Simulator()->GetFamilyFunds();
}

void cTSShoppingCartBase::SetNeighbor(int16_t neighborId)
{
    mNeighborId = neighborId;
    // ORIGINAL-BUG: a neighbour who does not exist is not checked for (0x4800c0).
    cITSNeighbor *const neighbor = NeighborById(neighborId);
    cITSFamilyManager *const families = Families();
    SetFamily(families->GetFamily(static_cast<int16_t>(neighbor->GetAttribute(kFamilyNumber))));
}

void cTSShoppingCartBase::SetPerson(cITSPerson *person)
{
    if (!person) return;
    mNeighborId = static_cast<int16_t>(person->GetSimRow());
    cITSFamilyManager *const families = Families();
    SetFamily(families->GetFamily(static_cast<int16_t>(person->GetPersonData(kFamilyNumber, 1))));
}

void cTSShoppingCartBase::SetFlags(uint32_t mask, bool on)
{
    if (on) {
        mFlags |= mask;
    } else {
        mFlags &= ~mask;
    }
}

bool cTSShoppingCartBase::Contains(const cGZPersistResourceKey *key) { return mKeys.find(*key) != mKeys.end(); }

bool cTSShoppingCartBase::IsOwned(const cGZPersistResourceKey *key)
{
    return !mFamily || mFamily->HasObjectInGroup1(As<FamilyKey>(key));
}

bool cTSShoppingCartBase::CanAdd(const cGZPersistResourceKey *key)
{
    if (Contains(key) || IsOwned(key)) return false;
    return (mFlags & kFlagIgnoreFunds) || GetTotal() + mPrice <= mFunds;
}

int32_t cTSShoppingCartBase::GetTotal() { return mPrice * static_cast<int32_t>(mKeys.size()); }

void cTSShoppingCartBase::GetKeys(nTSCASCore::ResourceKeyVector *out) { out->assign(mKeys.begin(), mKeys.end()); }

uint32_t cTSShoppingCartBase::GetFamilyId() { return mFamily ? mFamily->GetFamilyId() : 0; }

void cTSShoppingCartBase::AddKey(const cGZPersistResourceKey *key)
{
    if (CanAdd(key)) mKeys.insert(*key);
}

bool cTSShoppingCartBase::RemoveKey(const cGZPersistResourceKey *key) { return mKeys.erase(*key) != 0; }

void cTSShoppingCartBase::Clear() { mKeys.clear(); }

// ---- cTSShoppingCart -------------------------------------------------------------------------------------------------

cITSShoppingCart *__cdecl cTSShoppingCart::Create() { return new cTSShoppingCart; }

bool cTSShoppingCart::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != cITSShoppingCart::kIid) return cTSShoppingCartBase::QueryInterface(riid, out);
    *out = static_cast<cITSShoppingCart *>(this);
    AddRef();
    return true;
}

bool cTSShoppingCart::CheckOut()
{
    if (!mFamily) return false;
    if (IsEmpty()) return true;
    for (const cGZPersistResourceKey &key : mKeys) mFamily->InsertKeyIntoGroup1(As<FamilyKey>(&key));
    cITSSimulator *const simulator = Simulator();
    simulator->Spend(kShoppingExpense, GetTotal());
    Clear();
    return true;
}

// ---- cTSOCLShoppingCart ----------------------------------------------------------------------------------------------

cITSOCLShoppingCart *__cdecl cTSOCLShoppingCart::Create() { return new cTSOCLShoppingCart; }

bool cTSOCLShoppingCart::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSShoppingCart::kIid) {
        *out = static_cast<cITSShoppingCart *>(this);
    } else if (riid == cITSOCLShoppingCart::kIid) {
        *out = static_cast<cITSOCLShoppingCart *>(this);
    } else {
        return cTSShoppingCartBase::QueryInterface(riid, out);
    }
    AddRef();
    return true;
}

bool cTSOCLShoppingCart::CanCheckOut()
{
    return !std::equal(mKeys.begin(), mKeys.end(), mStocked.begin(), mStocked.end(), SameKey);
}

bool cTSOCLShoppingCart::CanAdd(const cGZPersistResourceKey *key)
{
    return cTSShoppingCartBase::CanAdd(key) && mCapacity - GetChangedCount() > 0;
}

int32_t cTSOCLShoppingCart::GetChangedCount() { return GetCount() - static_cast<int32_t>(mStocked.size()); }

int32_t cTSOCLShoppingCart::GetSecondTotal() { return GetCount() * mSecondPrice; }

bool cTSOCLShoppingCart::CheckOut()
{
    if (GetNeighborId() == 0) return false;
    cITSInventory *const inventory = CurrentLotInventory();
    if (!inventory) return false;

    if (IsEmpty()) {
        const cRZAutoRefCount<cITSInventoryToken> token(mToken.Get());
        if (token) {
            token->AddFlags(kPurgeFlag);
            inventory->PurgeMarkedTokens();
            mToken.Clear();
        }
        mStocked.clear();
        return true;
    }

    mStocked = mKeys;
    mToken.SetNeighborId(static_cast<int16_t>(GetNeighborId()));
    mToken.SetTotal(GetTotal());
    mToken.SetSecondTotal(GetSecondTotal());
    mToken.SetPrice(static_cast<int16_t>(GetPrice()));
    mToken.SetSecondPrice(static_cast<int16_t>(GetSecondPrice()));
    if (mProductType == cITSShoppingCart::kCollars) {
        mToken.SetProduct(cTSShoppingToken::kCollars);
    } else {
        mToken.SetProduct(cTSShoppingToken::kClothing);
        mToken.SetCategory(static_cast<int16_t>(GetCategory()));
        mToken.SetCategoryIndex(static_cast<int16_t>(GetCategoryIndex()));
    }
    nTSCASCore::ResourceKeyVector keys;
    GetKeys(&keys);
    mToken.SetKeys(keys);

    const cRZAutoRefCount<cITSInventoryToken> token(mToken.Get());
    return token && inventory->AddToken(token.Get()) >= 0;
}

void cTSOCLShoppingCart::LoadToken(int32_t index)
{
    Clear();
    cITSInventory *const inventory = CurrentLotInventory();
    if (!inventory) return;
    const int32_t count = inventory->TokenCount();
    if (index < 0 || index >= count) return;
    if (cITSInventoryToken *const token = inventory->TokenAt(static_cast<int16_t>(index))->Get()) LoadFromToken(token);
}

void cTSOCLShoppingCart::LoadPlan()
{
    Clear();
    if (GetNeighborId() == 0) return;
    cITSInventory *const inventory = CurrentLotInventory();
    if (!inventory) return;

    const int32_t secondPrice = GetSecondPrice();
    const int32_t price = GetPrice();
    cITSInventoryToken *token;
    if (mProductType == cITSShoppingCart::kCollars) {
        cCollarTokenFilter filter(GetNeighborId(), price, secondPrice);
        token = inventory->FindTokenIf(&filter);
    } else {
        const int32_t categoryIndex = GetCategoryIndex();
        cClothingTokenFilter filter(GetNeighborId(), categoryIndex, price, secondPrice);
        token = inventory->FindTokenIf(&filter);
    }
    if (token) LoadFromToken(token);
}

void cTSOCLShoppingCart::LoadFromToken(cITSInventoryToken *token)
{
    Clear();
    if (!token) return;
    mToken.Set(token);
    if (mToken.IsEmpty()) return;

    if (GetNeighborId() == 0) {
        SetNeighbor(static_cast<int16_t>(mToken.GetNeighborId()));
        switch (mToken.GetProduct()) {
        case cTSShoppingToken::kClothing:
        case cTSShoppingToken::kClothing2: SetProductType(cITSShoppingCart::kClothing); break;
        case cTSShoppingToken::kCollars: SetProductType(cITSShoppingCart::kCollars); break;
        }
    }

    CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(); // the persist system: asked, the answer unused
    const auto count = static_cast<int16_t>(mToken.GetKeyCount());
    for (int16_t i = 0; i < count; ++i) {
        cGZPersistResourceKey key = {};
        if (mToken.GetKey(i, &key)) mKeys.insert(key);
    }
    SetCategory(static_cast<int16_t>(token->GetProperty(kCategoryProperty)));
    mStocked = mKeys;
}
