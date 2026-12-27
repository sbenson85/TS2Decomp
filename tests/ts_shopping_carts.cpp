// Differential tests for the shopping carts and the rack's token (src/ts/cTSShoppingCart.cpp, src/ts/cTSShoppingToken.cpp, lane
// 261226g). The carts are made by the side's own factory and called through its own vtables; the token's functions are called
// directly.
//   cTSShoppingToken    0x54d950 the constructor, 0x54da10 the destructor, 0x54da60 the deleting one, 0x54dae0 Set, 0x54dac0
//                       Clear, 0x54dc80 GetNeighborId, 0x54dca0 GetCategoryIndex, 0x54dcc0 GetPrice, 0x54dce0 GetProduct,
//                       0x54dd00 GetSecondPrice, 0x54dc60 GetKeyCount, 0x54db60 GetKey, 0x54ded0 SetNeighborId, 0x54df90
//                       SetTotal, 0x54e0e0 SetSecondTotal, 0x54e080 SetProduct, 0x54dd30 SetCategory, 0x54df30
//                       SetCategoryIndex, 0x54e020 SetPrice, 0x54e170 SetSecondPrice, 0x54dd90 SetKeys
//   cTSShoppingCartBase (through both carts) 0x4800c0 SetNeighbor, 0x480140 SetPerson, 0x480090 SetFlags, 0x47fd80 IsEmpty,
//                       0x47f810 Contains, 0x47fd90 IsOwned, 0x47f3b0 CanAdd, 0x47fb30 GetTotal, 0x47fad0 GetKeys, 0x47fb10
//                       GetFamilyId, 0x47f310 AddKey, 0x480000 RemoveKey, 0x47f550 Clear, 0x47fc80 SetPrice
//   cTSShoppingCart     0x47f9c0 the factory, 0x47ffa0 QueryInterface (thunk 0x47ffdf), 0x47f220 the deleting destructor,
//                       0x47fd70 CanCheckOut, 0x47fb00 GetChangedCount, 0x47f790 CheckOut
//   cTSOCLShoppingCart  0x47f870 the factory, 0x47ff40 QueryInterface (thunks 0x47ff8b and 0x47ff93), 0x47f190 the deleting
//                       destructor, 0x47fc90 CanCheckOut, 0x47f350 CanAdd, 0x47faf0 GetChangedCount, 0x47f560 CheckOut,
//                       0x47fdb0 LoadToken, 0x47fe20 LoadPlan, 0x47fb40 GetSecondTotal, 0x47f340 AsShoppingCart, 0x47fb60
//                       LoadFromToken, and the filters' 0x47f400 and 0x47f4b0 Accept
// cTSShoppingCartBase's own tables and its deleting destructor 0x47f2a0 are never seen: the class is abstract, and nothing
// destroys one as such.
// Narrowed:
//   0x4800c0: the neighbour always exists: 0x4800e9 reads its family without a check.
//   0x54dd30 and the other setters: the token's class can always be made: 0x54dd6c uses the new token without a check.
#include "ts_sim_com_director_fx.h"

#include "ts/cTSShoppingCart.h"

#include <iterator>

using namespace simcomfx;

namespace {

using Key = cGZPersistResourceKey;
using KeyVector = nTSCASCore::ResourceKeyVector;

const void *TokenTable()
{
    static const void *const table = [] {
        const cTSShoppingToken token;
        const void *word;
        std::memcpy(&word, static_cast<const void *>(&token), sizeof(word));
        return word;
    }();
    return table;
}

const vtpair::Entry kTables[] = {
    {"cTSShoppingToken", cTSShoppingToken::kVTable, &TokenTable},
    {"cTSShoppingCart", cTSShoppingCart::kVTable, &TableOf<cTSShoppingCart, 0, 8>},
    {"cTSShoppingCart (+8)", cTSShoppingCart::kCartVTable, &TableOf<cTSShoppingCart, 8, 8>},
    {"cTSOCLShoppingCart", cTSOCLShoppingCart::kVTable, &TableOf<cTSOCLShoppingCart, 0, 0x34>},
    {"cTSOCLShoppingCart (+8)", cTSOCLShoppingCart::kCartVTable, &TableOf<cTSOCLShoppingCart, 8, 0x34>},
    {"cTSOCLShoppingCart (+0x34)", cTSOCLShoppingCart::kOCLVTable, &TableOf<cTSOCLShoppingCart, 0x34, 0x34>},
};
REGISTER_VT_PAIRS(kTables);

constexpr Face kTokenFace{0, cTSShoppingToken::kVTable};
constexpr Face kCartFaces[] = {{0, cTSShoppingCart::kVTable}, {8, cTSShoppingCart::kCartVTable}};
constexpr Face kRackFaces[] = {
    {0, cTSOCLShoppingCart::kVTable}, {8, cTSOCLShoppingCart::kCartVTable}, {0x34, cTSOCLShoppingCart::kOCLVTable}};

// ---- the world -------------------------------------------------------------------------------------------------------

enum : unsigned {
    kApp,
    kSimulator,
    kNeighborhood,
    kFamilies,
    kNeighbors,
    kState,
    kFamilyA,
    kFamilyB,
    kNeighbor,
    kPerson,
    kInventory,
    kFramework,
    kSystem, // the framework with the system's services
    kPersist,
    kFirstToken, // the inventory's, then the ones the framework makes
    kTokens = 10,
    kInventoryTokens = 6,
};
static_assert(kFirstToken + kTokens <= kFakes);

struct TokenData {
    uint32_t guid;
    std::vector<int16_t> properties;
};
TokenData gTokens[kTokens];
constexpr uint32_t kSystemCell = 0x10c9378;
unsigned gMade;               // of the framework's tokens
uint32_t gInventoryCount;     // of the inventory's tokens
Obj *gInventoryCells[kInventoryTokens];
uint32_t gOwnedSalt;          // which keys the family has
uint32_t gAccepted, gRefused; // tokens the filters let through, and not

TokenData &Data(const Obj *token) { return gTokens[token->id - 200 - kFirstToken]; }

// The key's words: the pointer is to a node or a test's local.
void NoteKey(const Key &key) { Ev(evNote), Ev(key.type), Ev(key.group), Ev(key.instance), Ev(key.resource); }

uint32_t TokenGuid(Obj *self, uint32_t *) { return Data(self).guid; }
uint32_t TokenSetGuid(Obj *self, uint32_t *args) { return Data(self).guid = args[0], 0; }
uint32_t TokenCountOfProperties(Obj *self, uint32_t *) { return 0x77770000u | uint16_t(Data(self).properties.size()); }
uint32_t TokenPop(Obj *self, uint32_t *args)
{
    std::vector<int16_t> &properties = Data(self).properties;
    if (properties.empty()) return fuzz::DirtyBool(false);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), &properties.back(), 2);
    properties.pop_back();
    return fuzz::DirtyBool(true);
}
uint32_t TokenProperty(Obj *self, uint32_t *args)
{
    const std::vector<int16_t> &properties = Data(self).properties;
    const auto index = static_cast<int16_t>(args[0]); // a 16-bit argument has junk above it
    Ev(evNote), Ev(uint32_t(index));
    return 0x99990000u | (index >= 0 && size_t(index) < properties.size() ? uint16_t(properties[index]) : 0u);
}
uint32_t TokenSetProperty(Obj *self, uint32_t *args)
{
    std::vector<int16_t> &properties = Data(self).properties;
    const auto index = static_cast<int16_t>(args[0]), value = static_cast<int16_t>(args[1]);
    Ev(evNote), Ev(uint32_t(index)), Ev(uint32_t(value));
    if (index < 0) return fuzz::DirtyBool(false);
    if (size_t(index) >= properties.size()) properties.resize(size_t(index) + 1);
    properties[index] = value;
    return fuzz::DirtyBool(true);
}

void SetUpToken(Obj &token)
{
    token.Set(6, "", 0, &TokenGuid);
    token.Set(7, "d", 0, &TokenSetGuid);
    token.Set(9, "d");
    token.Set(11, "d");
    token.Set(18, "", 0, &TokenCountOfProperties);
    token.Set(19, "p", 0, &TokenPop);
    token.Set(21, "x", 0, &TokenProperty); // logged by their low halves
    token.Set(22, "xx", 0, &TokenSetProperty);
    Data(&token) = {};
}

uint32_t MakeInstance(Obj *, uint32_t *args)
{
    Obj &token = F(kFirstToken + kInventoryTokens + gMade++ % (kTokens - kInventoryTokens));
    Data(&token) = {};
    ++token.refs;
    void *const object = &token;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[2])), &object, sizeof(object));
    return fuzz::DirtyBool(true);
}

uint32_t GivePersist(Obj *, uint32_t *args)
{
    ++F(kPersist).refs;
    void *const object = &F(kPersist);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[2])), &object, sizeof(object));
    return fuzz::DirtyBool(true);
}

uint32_t FamilyHas(Obj *, uint32_t *args)
{
    const Key &key = *reinterpret_cast<const Key *>(uintptr_t(args[0]));
    NoteKey(key);
    return fuzz::DirtyBool((key.instance * 7 + key.group + gOwnedSalt) % 5 == 0);
}
uint32_t FamilyGets(Obj *, uint32_t *args) { return NoteKey(*reinterpret_cast<const Key *>(uintptr_t(args[0]))), 0; }

// TokenAt answers an iterator, through a hidden pointer.
uint32_t InventoryTokenAt(Obj *, uint32_t *args)
{
    const auto index = static_cast<int16_t>(args[1]);
    Ev(evNote), Ev(uint32_t(index));
    Obj **const cell = &gInventoryCells[index];
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), &cell, sizeof(cell));
    return args[0];
}
uint32_t InventoryFind(Obj *, uint32_t *args)
{
    void *const filter = reinterpret_cast<void *>(uintptr_t(args[0]));
    for (uint32_t i = 0; i < gInventoryCount; ++i) {
        Obj *const token = gInventoryCells[i];
        const bool accepted = CallSlot<uint8_t>(filter, 0, token);
        Ev(evNote), Ev(accepted);
        ++(accepted ? gAccepted : gRefused);
        if (accepted) return P(token);
    }
    return 0;
}

struct Links { // what the world lacks
    bool neighborhood = true, inventory = true, family = true;
};

void SetUpWorld(Globals &globals, std::mt19937 &rng, const Links &links)
{
    gMade = 0;
    F(kApp).Set(3, "", &F(kSimulator));
    F(kApp).Set(6, "", links.neighborhood ? &F(kNeighborhood) : nullptr);
    F(kApp).Set(9, "", &F(kFamilies));
    F(kApp).Set(10, "", &F(kNeighbors));
    F(kSimulator).Set(29, "", rng() % 400);
    F(kSimulator).Set(44, "dd");
    F(kNeighborhood).Set(37, "d", links.inventory ? &F(kInventory) : nullptr);
    F(kFamilies).Set(11, "d", links.family ? &F(rng() % 2 ? kFamilyA : kFamilyB) : nullptr);
    F(kNeighbors).Set(16, "dd", &F(kNeighbor));
    F(kNeighbor).Set(16, "d", 0x5a5a0000u | uint16_t(rng() % 6 ? rng() % 9 : 0xffff));
    F(kPerson).Set(57, "", 0x5a5a0000u | uint16_t(rng() % 6 ? rng() % 3 : 0xffff));
    F(kPerson).Set(10, "dd", 0x5a5a0000u | uint16_t(rng() % 6 ? rng() % 9 : 0xffff));
    F(kState).Set(12, "", 1 + rng() % 5);
    for (const unsigned family : {kFamilyA, kFamilyB}) {
        F(family).Set(10, "x", 0, &FamilyGets); // the keys are logged by their words
        F(family).Set(12, "x", 0, &FamilyHas);
        F(family).Set(41, "", family);
    }
    F(kInventory).Set(15, "p", 0xffff0000u | uint16_t(rng() % 3 ? rng() % 5 : 0xffff)); // the new token's index
    F(kInventory).Set(19, "", fuzz::DirtyBool(true));
    F(kInventory).Set(21, "px", 0, &InventoryTokenAt); // the index: a 16-bit argument
    F(kInventory).Set(26, "p", 0, &InventoryFind);
    F(kFramework).Set(3, "ddp", 0, &MakeInstance);
    for (unsigned i = 0; i < kTokens; ++i) SetUpToken(F(kFirstToken + i));
    gFrameworkIndex = kFramework;
    globals.Set(kAppCell, &F(kApp));
    globals.Set(kSlot23Cache, &F(kState));
    F(kSystem).Set(5, "ddp", 0, &GivePersist);
    globals.Set(kSystemCell, &F(kSystem));
    globals.Set(kPersistCell, rng() % 4 ? nullptr : &F(kPersist)); // only asked for
}

// ---- keys and tokens -------------------------------------------------------------------------------------------------

// Few enough that carts meet the same ones, and their order depends on every word.
Key RandomKey(std::mt19937 &rng)
{
    const uint32_t words[] = {0, 1, 0x80000000u};
    return {words[rng() % 3] | 0x10000u * (rng() % 2), rng() % 2, words[rng() % 3], rng() % 2 ? 0u : 0xffff0001u};
}

int16_t SmallPrice(std::mt19937 &rng) { return int16_t(rng() % 8 ? 1 + rng() % 2 : 0x8001); }

// A record as a rack's token has it, now and then one that is none.
void FillToken(std::mt19937 &rng, TokenData &token)
{
    token.guid = rng() % 12 ? cTSShoppingToken::kGuid : rng();
    size_t count = 13 + 8 * (rng() % 4);
    if (rng() % 10 == 0) count = rng() % 40;
    token.properties.assign(count, 0);
    for (int16_t &property : token.properties) property = int16_t(rng());
    const auto put = [&](size_t index, int value) {
        if (index < count) token.properties[index] = int16_t(value);
    };
    put(0, int(rng() % 3));
    put(5, rng() % 6 ? (rng() % 2 ? 1 : 3) : int(rng() % 5));
    put(9, rng() % 2 ? int(rng() % 200) : -3);
    put(10, int(rng() % 2));
    put(11, SmallPrice(rng));
    put(12, SmallPrice(rng));
    for (size_t at = 13; at + 8 <= count; at += 8) {
        const Key key = RandomKey(rng);
        const uint32_t words[] = {key.type, key.group, key.instance, key.resource};
        for (size_t i = 0; i < 8; ++i) token.properties[at + i] = int16_t(words[i / 2] >> (i % 2 * 16));
    }
}

void FillInventory(std::mt19937 &rng)
{
    gInventoryCount = rng() % (kInventoryTokens + 1);
    F(kInventory).Set(31, "", gInventoryCount);
    for (unsigned i = 0; i < kInventoryTokens; ++i) {
        gInventoryCells[i] = &F(kFirstToken + i);
        FillToken(rng, Data(gInventoryCells[i]));
    }
}

void AddKey(Blob &b, const Key &key)
{
    b.push_back(key.type), b.push_back(key.group), b.push_back(key.instance), b.push_back(key.resource);
}

void AddTokens(Blob &b)
{
    for (const TokenData &token : gTokens) {
        b.push_back(token.guid);
        b.push_back(uint32_t(token.properties.size()));
        for (const int16_t property : token.properties) b.push_back(uint32_t(property));
    }
}

} // namespace

// ---- cTSShoppingToken ------------------------------------------------------------------------------------------------

namespace {

template <class R, class... A> R CallToken(uint32_t rva, void *token, A... args)
{
    return Game<R(__thiscall *)(void *, A...)>(rva)(token, args...);
}

struct Getter {
    uint32_t rva;
    uint16_t (cTSShoppingToken::*ours)() const;
};
const Getter kGetters[] = {
    {0x54dc80, &cTSShoppingToken::GetNeighborId}, {0x54dca0, &cTSShoppingToken::GetCategoryIndex},
    {0x54dcc0, &cTSShoppingToken::GetPrice},      {0x54dce0, &cTSShoppingToken::GetProduct},
    {0x54dd00, &cTSShoppingToken::GetSecondPrice},
};
struct Setter {
    uint32_t rva;
    void (cTSShoppingToken::*ours)(int16_t);
};
const Setter kSetters[] = {
    {0x54ded0, &cTSShoppingToken::SetNeighborId}, {0x54e080, &cTSShoppingToken::SetProduct},
    {0x54dd30, &cTSShoppingToken::SetCategory},   {0x54df30, &cTSShoppingToken::SetCategoryIndex},
    {0x54e020, &cTSShoppingToken::SetPrice},      {0x54e170, &cTSShoppingToken::SetSecondPrice},
};

int32_t Total(std::mt19937 &rng)
{
    const int32_t edges[] = {0, 9999, 10000, 10001, -1, -10000, 655359999, 655360000, INT32_MAX, INT32_MIN};
    return rng() % 2 ? edges[rng() % std::size(edges)] : int32_t(rng());
}

} // namespace

DIFF_TEST(ShoppingToken_Runs, 0x54dae0)
{
    AllocatorScope allocator;
    Globals globals;
    uint32_t held = 0, refused = 0, made = 0, keysRead = 0, keysWritten = 0;
    for (const uint32_t seed : fuzz::Seeds(1500))
        Compare(ctx, "a token", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            SetUpWorld(globals, rng, {});
            FillInventory(rng);
            alignas(cTSShoppingToken) uint8_t storage[sizeof(cTSShoppingToken)];
            std::memset(storage, 0xcd, sizeof(storage));
            Obj *const first = rng() % 5 ? gInventoryCells[rng() % kInventoryTokens] : nullptr;
            void *const object = storage;
            auto *const ours = static_cast<cTSShoppingToken *>(object);
            auto *const firstToken = reinterpret_cast<cITSInventoryToken *>(first);
            if (side == 0) b.push_back(CallToken<void *>(0x54d950, object, firstToken) == object);
            else b.push_back(new (object) cTSShoppingToken(firstToken) == object);
            TableWord(b, side, object, kTokenFace);
            if (side == 1 && first) ++(ours->Get() ? held : refused);

            for (int step = 0; step < 8; ++step) {
                b.push_back(Norm(vtpair::WordAt(object, 4)));
                const bool had = ours->Get() != nullptr;
                switch (rng() % 9) {
                case 0: {
                    auto *const next =
                        reinterpret_cast<cITSInventoryToken *>(rng() % 5 ? gInventoryCells[rng() % kInventoryTokens] : nullptr);
                    side == 0 ? CallToken<void>(0x54dae0, object, next) : ours->Set(next);
                    break;
                }
                case 1: side == 0 ? CallToken<void>(0x54dac0, object) : ours->Clear(); break;
                case 2:
                    for (const Getter &getter : kGetters)
                        b.push_back(side == 0 ? CallToken<uint16_t>(getter.rva, object) : (ours->*getter.ours)());
                    break;
                case 3:
                case 4: {
                    const Setter &setter = kSetters[rng() % std::size(kSetters)];
                    const auto value = static_cast<int16_t>(rng());
                    side == 0 ? CallToken<void>(setter.rva, object, value) : (ours->*setter.ours)(value);
                    break;
                }
                case 5: {
                    const int32_t total = Total(rng);
                    if (rng() % 2) side == 0 ? CallToken<void>(0x54df90, object, total) : ours->SetTotal(total);
                    else side == 0 ? CallToken<void>(0x54e0e0, object, total) : ours->SetSecondTotal(total);
                    break;
                }
                case 6: {
                    KeyVector keys;
                    for (uint32_t n = rng() % 4; n > 0; --n) keys.push_back({uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())});
                    side == 0 ? CallToken<void>(0x54dd90, object, &keys) : ours->SetKeys(keys);
                    if (side == 1) keysWritten += uint32_t(keys.size());
                    break;
                }
                default: {
                    const auto count = side == 0 ? CallToken<int16_t>(0x54dc60, object) : static_cast<int16_t>(ours->GetKeyCount());
                    b.push_back(uint32_t(count));
                    for (const int index : {-1, 0, 1, count - 1, int(count)}) {
                        Key key = {0x5e5e5e5e, 0x5e5e5e5e, 0x5e5e5e5e, 0x5e5e5e5e};
                        const auto at = static_cast<int16_t>(index);
                        const bool found = side == 0 ? CallToken<bool>(0x54db60, object, at, &key) : ours->GetKey(at, &key);
                        b.push_back(found);
                        AddKey(b, key);
                        if (side == 1 && found) ++keysRead;
                    }
                }
                }
                if (side == 1 && !had && gMade > 0) ++made;
            }
            AddTokens(b);
            const uint32_t flags = rng() % 2 * 2; // not deleted: it is on the stack
            if (rng() % 2) b.push_back(CallSlot<void *>(object, 0, flags) == object);
            else side == 0 ? CallToken<void>(0x54da10, object) : ours->cTSShoppingToken::~cTSShoppingToken();
        });
    fuzz::RequireOccurred(ctx, "a token held", held, 100);
    fuzz::RequireOccurred(ctx, "a token refused", refused, 100);
    fuzz::RequireOccurred(ctx, "a token made", made, 100);
    fuzz::RequireOccurred(ctx, "a key read", keysRead, 100);
    fuzz::RequireOccurred(ctx, "a key written", keysWritten, 100);
}

// The deleting destructor with the deleting flag: the block it frees.
DIFF_TEST(ShoppingToken_Delete, 0x54da60)
{
    AllocatorScope allocator;
    Globals globals;
    for (const uint32_t seed : fuzz::Seeds(20))
        Compare(ctx, "delete", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            SetUpWorld(globals, rng, {});
            FillInventory(rng);
            void *const object = ::operator new(sizeof(cTSShoppingToken));
            auto *const token = reinterpret_cast<cITSInventoryToken *>(gInventoryCells[0]);
            if (side == 0) CallToken<void *>(0x54d950, object, token);
            else new (object) cTSShoppingToken(token);
            gEv.reserve(gEv.size() + 256); // the log does not grow meanwhile
            difftest::FreeRecorder rec;
            b.push_back(CallSlot<void *>(object, 0, 1u) == object);
            rec.Stop();
            sided::FreedSizes(b, rec);
        });
}

// ---- the carts -------------------------------------------------------------------------------------------------------

namespace {

void AddSet(Blob &b, const cTSShoppingCartBase::Keys &keys)
{
    b.push_back(uint32_t(keys.size()));
    for (const Key &key : keys) AddKey(b, key);
}

void CartState(Blob &b, int, void *object)
{
    // (The base's subobject is the same in both classes.)
    auto *const cart = static_cast<cTSShoppingCartBase *>(static_cast<cTSShoppingCart *>(object));
    b.push_back(cart->mRefCount);
    b.push_back(Norm(P(cart->mFamily.Get())));
    b.push_back(uint32_t(cart->mNeighborId));
    AddSet(b, cart->mKeys);
    b.push_back(uint32_t(cart->mFunds));
    b.push_back(uint32_t(cart->mPrice));
    b.push_back(uint32_t(cart->mCategoryIndex));
    b.push_back(cart->mCategory);
    b.push_back(cart->mFlags);
    b.push_back(cart->mProductType);
}

void RackState(Blob &b, int side, void *object)
{
    CartState(b, side, object);
    auto *const cart = static_cast<cTSOCLShoppingCart *>(object);
    TableWord(b, side, &cart->mToken, kTokenFace);
    b.push_back(Norm(P(cart->mToken.Get())));
    AddSet(b, cart->mStocked);
    b.push_back(uint32_t(cart->mSecondPrice));
    b.push_back(uint32_t(cart->mCapacity));
}

void *MakeCart(int side) { return Make<cTSShoppingCart>(side, 0x47f9c0, 8); }
void *MakeRack(int side) { return Make<cTSOCLShoppingCart>(side, 0x47f870, 0x34); }

// What both carts' +8 face does, but for the slots that differ in kind (27).
struct Witnesses {
    uint32_t added = 0, refused = 0, owned = 0, removed = 0, keyLists = 0;
};

void CartStep(Blob &b, int side, void *object, std::mt19937 &rng, Witnesses &seen)
{
    void *const face = At(object, 8);
    auto *const cart = static_cast<cTSShoppingCartBase *>(static_cast<cTSShoppingCart *>(object));
    Key key = RandomKey(rng);
    if (rng() % 3 == 0 && !cart->mKeys.empty()) key = *std::next(cart->mKeys.begin(), rng() % cart->mKeys.size());
    switch (rng() % 16) {
    case 0: CallSlot<void>(face, 3, 0x7eee0000u | rng() % 3); break;
    case 1:
        F(kFamilies).Set(11, "d", rng() % 5 ? &F(rng() % 2 ? kFamilyA : kFamilyB) : nullptr);
        CallSlot<void>(face, 4, rng() % 5 ? &F(kPerson) : nullptr);
        break;
    case 2: CallSlot<void>(face, 5, uint32_t(rng() % 3)); break;
    case 3: CallSlot<void>(face, 6, uint32_t(rng() % 2)); break;
    case 4: CallSlot<void>(face, 7, uint32_t(rng())); break;
    case 5: CallSlot<void>(face, 8, int32_t(rng() % 3 ? rng() % 3 : rng() % 200)); break;
    case 6: CallSlot<void>(face, 9, uint32_t(rng() % 4), fuzz::DirtyBool(rng() % 2 != 0)); break;
    case 7: {
        const uint8_t removed = CallSlot<uint8_t>(face, 25, &key);
        b.push_back(removed);
        if (side == 1 && removed) ++seen.removed;
        break;
    }
    case 8:
        if (rng() % 3 == 0) CallSlot<void>(face, 26);
        break;
    case 9: {
        KeyVector keys(rng() % 3);
        CallSlot<void>(face, 21, &keys);
        b.push_back(uint32_t(keys.size()));
        b.push_back(uint32_t(keys.capacity()));
        for (const Key &k : keys) AddKey(b, k);
        if (side == 1 && keys.size() > 1) ++seen.keyLists;
        break;
    }
    case 10:
        for (const int slot : {15, 16, 17, 18, 19, 20, 22, 23}) b.push_back(CallSlot<uint32_t>(face, slot));
        break;
    case 11: {
        const uint8_t owned = CallSlot<uint8_t>(face, 13, &key);
        b.push_back(CallSlot<uint8_t>(face, 12, &key));
        b.push_back(owned);
        b.push_back(CallSlot<uint8_t>(face, 14, &key));
        if (side == 1 && owned && cart->mFamily) ++seen.owned;
        break;
    }
    default: {
        const size_t before = cart->mKeys.size();
        CallSlot<void>(face, 24, &key);
        if (side == 1) ++(cart->mKeys.size() > before ? seen.added : seen.refused);
    }
    }
    b.push_back(CallSlot<uint8_t>(face, 10));
    b.push_back(CallSlot<uint8_t>(face, 11));
    b.push_back(CallSlot<uint32_t>(face, 20));
}

void Require(difftest::Context &ctx, const Witnesses &seen)
{
    fuzz::RequireOccurred(ctx, "a piece added", seen.added, 200);
    fuzz::RequireOccurred(ctx, "a piece refused", seen.refused, 200);
    fuzz::RequireOccurred(ctx, "a piece the family has", seen.owned, 20);
    fuzz::RequireOccurred(ctx, "a piece removed", seen.removed, 20);
    fuzz::RequireOccurred(ctx, "a list of pieces", seen.keyLists, 20);
}

void AskNothing(difftest::Context &ctx, void *(*make)(int), std::initializer_list<uint32_t> ids)
{
    for (const uint32_t id : ids)
        Compare(ctx, "QueryInterface into null", id, [&](int side, Blob &b) {
            void *const object = make(side);
            b.push_back(CallSlot<uint8_t>(object, 0, id, static_cast<void **>(nullptr)));
            Destroy(b, object);
        });
}

} // namespace

DIFF_TEST(ShoppingCart_Create, 0x47f9c0)
{
    CompareNew<cTSShoppingCart>(ctx, 0x47f9c0, 8, {kCartFaces[0], kCartFaces[1]}, &CartState);
}

DIFF_TEST(ShoppingCart_UnknownSlots, 0x47ffa0)
{
    sided::UnknownSlots(ctx, {sizeof(cTSShoppingCart), 4, {kCartFaces[0], kCartFaces[1]}, {0, cRZUnknown::kVTable}, 3,
                              {0, 1, cITSShoppingCart::kIid, cITSShoppingCart::kIid + 1, cITSOCLShoppingCart::kIid}, &MakeCart});
    AskNothing(ctx, &MakeCart, {0, 1, cITSShoppingCart::kIid});
}

DIFF_TEST(ShoppingCart_Runs, 0x47f790)
{
    AllocatorScope allocator;
    Globals globals;
    Witnesses seen;
    uint32_t bought = 0, nothing = 0, noFamily = 0;
    for (const uint32_t seed : fuzz::Seeds(800))
        Compare(ctx, "a cart", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            gOwnedSalt = rng() % 5;
            SetUpWorld(globals, rng, {});
            void *const object = MakeCart(side);
            auto *const cart = static_cast<cTSShoppingCart *>(object);
            if (rng() % 8) CallSlot<void>(At(object, 8), 4, &F(kPerson));
            for (int step = 0; step < 24; ++step) {
                if (rng() % 10 == 0) {
                    if (side == 1) ++(!cart->mFamily ? noFamily : cart->mKeys.empty() ? nothing : bought);
                    b.push_back(CallSlot<uint8_t>(At(object, 8), 27));
                } else {
                    CartStep(b, side, object, rng, seen);
                }
                CartState(b, side, object);
            }
            Destroy(b, object);
        });
    Require(ctx, seen);
    fuzz::RequireOccurred(ctx, "a purchase", bought, 100);
    fuzz::RequireOccurred(ctx, "a purchase of nothing", nothing, 100);
    fuzz::RequireOccurred(ctx, "a purchase without a family", noFamily, 20);
}

DIFF_TEST(OCLShoppingCart_Create, 0x47f870)
{
    CompareNew<cTSOCLShoppingCart>(ctx, 0x47f870, 0x34, {kRackFaces[0], kRackFaces[1], kRackFaces[2]}, &RackState);
}

DIFF_TEST(OCLShoppingCart_UnknownSlots, 0x47ff40)
{
    sided::UnknownSlots(ctx, {sizeof(cTSOCLShoppingCart), 4, {kRackFaces[0], kRackFaces[1], kRackFaces[2]},
                              {0, cRZUnknown::kVTable}, 3,
                              {0, 1, cITSShoppingCart::kIid, cITSShoppingCart::kIid + 1, cITSOCLShoppingCart::kIid,
                               cITSOCLShoppingCart::kIid + 1},
                              &MakeRack});
    AskNothing(ctx, &MakeRack, {0, 1, cITSShoppingCart::kIid, cITSOCLShoppingCart::kIid});
}

// The rack's cart: the slots it shares, loading a rack's token by number and by its prices, and stocking the rack.
DIFF_TEST(OCLShoppingCart_Runs, 0x47f560)
{
    AllocatorScope allocator;
    Globals globals;
    Witnesses seen;
    uint32_t stocked = 0, notStocked = 0, emptied = 0, noInventory = 0, loaded = 0, planned = 0, collars = 0;
    gAccepted = gRefused = 0;
    for (const uint32_t seed : fuzz::Seeds(4000))
        Compare(ctx, "a rack", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            gOwnedSalt = rng() % 5;
            Links links;
            links.neighborhood = rng() % 16 != 0;
            links.inventory = rng() % 16 != 0;
            SetUpWorld(globals, rng, links);
            FillInventory(rng);
            void *const object = MakeRack(side);
            void *const cartFace = At(object, 8), *const face = At(object, 0x34);
            auto *const cart = static_cast<cTSOCLShoppingCart *>(object);
            if (rng() % 3) CallSlot<void>(cartFace, 4, &F(kPerson));
            CallSlot<void>(cartFace, 5, uint32_t(rng() % 2));
            if (rng() % 2) CallSlot<void>(cartFace, 9, 1u, fuzz::DirtyBool(true)); // whatever the funds
            if (rng() % 2) CallSlot<void>(face, 6, 4);
            for (int step = 0; step < 20; ++step) {
                switch (rng() % 12) {
                case 0: {
                    CallSlot<void>(face, 3, int32_t(rng() % (kInventoryTokens + 3)) - 1);
                    if (side == 1 && !cart->mKeys.empty()) ++loaded;
                    break;
                }
                case 1:
                case 2: {
                    CallSlot<void>(cartFace, 8, int32_t(SmallPrice(rng)));
                    CallSlot<void>(face, 5, int32_t(SmallPrice(rng)));
                    CallSlot<void>(face, 4);
                    if (side == 1 && !cart->mKeys.empty()) ++(cart->mProductType == 1 ? collars : planned);
                    break;
                }
                case 3: CallSlot<void>(face, 6, int32_t(rng() % 6)); break;
                case 4: CallSlot<void>(face, 5, int32_t(rng() % 3 ? rng() % 5 : rng())); break;
                case 5:
                    for (const int slot : {7, 8}) b.push_back(CallSlot<uint32_t>(face, slot));
                    for (const int slot : {9, 10})
                        b.push_back(sided::Where(CallSlot<const void *>(face, slot), object, sizeof(cTSOCLShoppingCart)));
                    break;
                case 6:
                case 7: {
                    const bool inventory = links.neighborhood && links.inventory, empty = cart->mKeys.empty();
                    const bool shopper = cart->mNeighborId != 0;
                    const uint8_t answer = CallSlot<uint8_t>(cartFace, 27);
                    b.push_back(answer);
                    if (side == 1 && shopper) ++(!inventory ? noInventory : empty ? emptied : answer ? stocked : notStocked);
                    break;
                }
                default: CartStep(b, side, object, rng, seen);
                }
                RackState(b, side, object);
            }
            AddTokens(b);
            b.push_back(Norm(*reinterpret_cast<const uint32_t *>(Game<const uint8_t *>(kPersistCell))));
            Destroy(b, object);
        });
    Require(ctx, seen);
    fuzz::RequireOccurred(ctx, "a rack stocked", stocked, 100);
    fuzz::RequireOccurred(ctx, "a full inventory", notStocked, 50);
    fuzz::RequireOccurred(ctx, "a rack emptied", emptied, 100);
    fuzz::RequireOccurred(ctx, "no inventory", noInventory, 50);
    fuzz::RequireOccurred(ctx, "a token loaded by number", loaded, 100);
    fuzz::RequireOccurred(ctx, "a clothing plan loaded", planned, 50);
    fuzz::RequireOccurred(ctx, "a collar plan loaded", collars, 50);
    fuzz::RequireOccurred(ctx, "a token accepted", gAccepted, 100);
    fuzz::RequireOccurred(ctx, "a token refused by a filter", gRefused, 100);
}
