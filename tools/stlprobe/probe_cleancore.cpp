// Library callees of the strict clean core (lane 261203p): std containers over stand-ins laid out as the game's element
// types, so the instantiations the clean files call are labelled library code. One unit per family (-DFAM=n), C++14
// (the game's units), with the flags stlprobe.ps1 lists next to it (each found by diffing against the original).
//   -DFAM=0  map<uint32, EventAttr> (cGZEventReflector's attribute map, 0x18-byte value): the copy constructor, used
//            (an explicit instantiation keeps its _Copy out of line, where the game's 0x146410 inlines it).
//   -DFAM=3  the same map instantiated explicitly: operator[] (0x146730; instantiated alone, or from a caller, it
//            inlines _Find_lower_bound, which the game's calls). The value has a user-provided default constructor
//            (the name points at an empty string): with an implicit one, value-initialization zero-fills the node
//            first, which the original does not.
//   -DFAM=1  vector<CountedRef> over an interface reached through a virtual base (AddRef / Release through the
//            vbtable, as the choreography queue's counted faces): push_back's reallocation and the destructor.
//            Its insert (0x9d16d0) does not match: the original calls the game's own counted-pointer assignment.
//   -DFAM=2  operator+(string &&, const char *), instantiated explicitly.
//   -DFAM=4  (lane 261204c) unordered_set over 0x30-byte keys whose destructor is out of line: clear (0xadfda0; the
//            string pool's key set, folded with ContentKeyMap's). The hash is not noexcept, so clear has no
//            element-by-element branch, as the original.
//   -DFAM=5  (lane 261204c) equal_range over 8-byte records keyed by a 4-byte cell whose text getter is out of line,
//            ordered by strcmp of the texts (0xaacea0: cMaterialDefinition's sorted property and texture lists).
//   -DFAM=6  (lane 261204g) lower_bound over 16-byte property entries keyed by their first word, unsigned
//            (0x1bebca: cGZPropertySetT's sorted entry vector, src/gz/cGZPropertySet.size.cpp).
//   -DFAM=7  (lane 261204g) map<LayerVertex, int32> ordered by level (signed), then x, then y: _Find_lower_bound
//            (0x256860: the world's vertex layers and fence post layers, src/world/cVertexLayer.h).
//   -DFAM=8  (lane 261204ak) the event connection manager's table (src/gz/cConnectionManager.h): unordered_map from a
//            behaviour pointer (identity hash) to a multimap<uint32, 8-byte connection>: operator[]'s _Try_emplace
//            (0x1aa49c) with its node holder (0x1aa277 / 0x1aa66b) and the pair's deleting destructor (0x1aa726),
//            erase(key) (0x1aa3a2), and pair's operator== (0x1aa2a8), which std::find over a key's run calls; the
//            connection's own operator== is out of line, as the game's (0x1aa6eb, folded with vector<bool>'s iterator
//            compare). std::find's own loop (0x1aa3e8) does not match: see below.
//   -DFAM=9  (lane 261204ap) the maps and sets keyed by std::string ordered by _stricmp of the texts: _Find_lower_bound
//            (0x2eb8c0, the one body for all of them: cBaseGeometryNode's, cMergedGeometryNode's, cLightSettings',
//            cTSAppPropertyFiles', the CAS region pairs'). The geometry builders' set (0xa845c0), whose compare makes a
//            temporary cRZString of each text and calls its ToChar through the table, does not match: the game inlines
//            the string copy's allocation where this toolset calls _Allocate_for_capacity (no flag set tried changes it).
//   -DFAM=11 (lane 261204ap) vector of {counted node, counted node} entries (the composition tree iterators' deeper
//            stack, src/sg/cCompositionTreeIterators.h): push_back 0xa39250, its reallocation 0xa35110, the copy loop
//            0xa35300, the destroy loop 0xa350a0 and _Tidy 0xa391f0.
// Lane 261205e:
//   -DFAM=12 map<string, vector, _stricmp less>::operator[](string &&) (0x3c6cc0, cLightSettings' value map) and
//            set<string>'s _Erase_tree (0xcb0810). Neither matches, and no row lists this family: the game inlines
//            _Try_emplace into operator[], and calls the string's deallocation (0x152b80) out of line in the erase,
//            where this toolset does the reverse (/Ob1 and /Ob3 tried).
//   -DFAM=13 vector<12-byte element>::_Resize_reallocate (0x299710). No match, no row: the game calls the allocation
//            and _Change_array out of line (/O1 calls everything out of line, /O2 and /O2 /Ob1 inline both).
//   -DFAM=14 FAM 1's vector with the game's own counted-pointer assignment (self check, then AddRef / Release): the
//            insert (0x9d16d0) still differs in register choice and frame size, but its temporary holder's destructor
//            (0x9d1ca0, /O2 /GS-) and the /O1 units' reallocations and copy loops (0x6674da / 0xc0c66f, 0x667623 /
//            0xc0e2a5) match. CountedRef's own members (0x210cfc, 0x5dd982) are game code: db/library-exclusions.jsonl.
//   -DFAM=15 operator+(const string &, const string &) (0x1c451e): /O1 without /EH, calling the concat constructor.
//   -DFAM=16 set<string> ordered by a compare that builds a temporary RZ text of each key and calls its ToChar
//            through the table: _Lower_bound_duplicate (0xa848a0) and its unwind funclet (0xd74309), /O2 /GS-.
// Lane 261205h (the allocator-service allocator ServiceAlloc: allocate inline through a function-local static,
// deallocate the out-of-line member the game folds into 0x197100):
//   -DFAM=17 vector<16-byte key with zeroing member initialisers, ServiceAlloc>: resize (0x9b2fb0, /O2) and the
//            incidental 0x1d12b0 (/O2 /GS-). Its _Resize_reallocate (0x1f4b70) does not match: the game has /O1's EH
//            prolog (fs:[0] read first, no cookie) with /O2's inlining (the allocation, the service's thread-safe
//            static); /O1 /Ob2 and /O2 /Os inline nothing, /O2 and /O2 /GS- order the prolog differently.
//   -DFAM=18 list<RZ text with an out-of-line destructor, ServiceAlloc>: _Tidy (0x20fadb, cTSCatalog's resource file
//            lists, and six more lists of the same shape), /O1 /GS-.
//   -DFAM=19 vector<uint32>::_Insert_counted_range (0x9a3c90) and -DFAM=20 vector<char>'s (0x1be8b6, the property
//            set text's append): built /EHa, which keeps the catch(...) around the copy that /EHsc drops as memmove
//            cannot throw; 19 /O2 /GS-, 20 /O1 /GS-.
//   -DFAM=21 vector<const char *>(n, value, alloc) (0xa7b0f0): no match; the game calls _Buy_nonzero (0x66ec05) out
//            of line and inlines the rest, where every flag set tried (/O1, /O2, /Ob1, /Ob2, /Os) inlines both or
//            neither. /O2 /Ob1 /GS- matches the incidental 0xa84a60 and /O2 /Os /GS- 0x2183fa.
//   -DFAM=22 equal_range over 16-byte named entries with a case-sensitivity flag in the comparator (0xb0bb50): no
//            match; the game inlines lower_bound and upper_bound into equal_range (589 B), this toolset calls them.
// Lane 261205j:
//   -DFAM=23 vector<28-byte entry with an empty user-provided constructor>::resize (0x9b2f20, /O2; the DBPF static
//            index's entry table, cGZDBPFIndexStatic::SetEntries) and its _Resize_reallocate (0x9a5950): /EHa /O2 /GS-
//            only (the catch(...) around the construction loop, which /EHsc drops as the constructor cannot throw).
//   -DFAM=24 list<counted pointer to an interface>: _Free_non_head (0x99df40, the resource manager's per-name value
//            lists), /O2 without /EH. The pair destructor that calls it (0x99e7b0) inlines the game's own RZ text
//            destructor, so it is game code, not a library row.
//   -DFAM=25 (lane 261206k) map<name cell, texture record> (cTextureManager's records): _Erase_tree (0xadcf80) and
//            erase(key) (0xadebb0), /EHsc /O2 /GS-.
//   -DFAM=26 (lane 261206k) unordered_map<16-byte key hashed by its third word, 0x28-byte value>: erase(iterator)
//            (0x99e110), /EHsc /O2.
// Lane 261206s (27-30 declare the over-aligned allocation without defining it, as probe_knobs.h's KN bit 0):
//   -DFAM=27 vector<counted pointer to an interface>: resize's _Resize_reallocate (0x2941e0) and two resizes (0x2b5710,
//            0x4991e0), /EHsc /O2 /GS-.
//   -DFAM=28 vector<16-byte rect, ServiceAlloc with a construct member>: _Emplace_reallocate (0x255f70, the footprint
//            rects) and the incidental 0x800990, /EHsc /O2 /GS-.
//   -DFAM=29 vector<0xa4-byte entry, members out of line>: _Emplace_reallocate (0xa1ae30, 0xb42ef0), the copy loop
//            and the destroy loops, /EHsc /O2 /GS-.
//   -DFAM=30 vector<0xcc-byte entry, members out of line>: resize's construct loop (0xa63f90) and the over-aligned
//            deallocation (0x2e5910), /O2 /GS-; resize (0xa69bf0) itself does not match.
//   -DFAM=31 std::sort over record pointers by an unsigned key at +0x10: _Sort_unchecked (0x9a5bf0) and its helpers
//            (0x9a4450, 0x9a3b30, 0x9a4ed0), /EHsc /O2 /GS-.
// Lane 261215q: FAM 99-129, vectors, trees and hash maps over stand-in elements and allocators that hold clean files
//   out of the strict clean core, and (124-127, 129, all /O1) framework-gz's own; each block says what it matches.
//   Unless the flags say otherwise, /EHsc /O2 /GS-. A helper that must stay a call is given a __declspec(noinline)
//   body where a mere declaration (which might throw) would add EH states to its caller. What was tried and matches
//   nothing: notes/feedback/261215q.md.
//   The stand-ins' scalar deleting destructors (29, 30) fold onto game deleting destructors: library-exclusions.
#include <algorithm>
#include <bitset>
#include <cstdint>
#include <cstring>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <set>
#include <list>
#include <new>
#include <string>
#include <vector>

#ifndef FAM
#define FAM 0
#endif

#if FAM == 0 || FAM == 3
struct EventAttr {
    EventAttr() : mId(0), mName(""), mCount(0), mTypeId(0), mKind(0), mDataSize(0) {}
    uint32_t mId;
    const char *mName;
    uint32_t mCount, mTypeId, mKind, mDataSize;
};
#endif

#if FAM == 0
using M = std::map<uint32_t, EventAttr>;
M *Copy(void *at, const M &m) { return new (at) M(m); }
#endif

#if FAM == 3
template class std::map<uint32_t, EventAttr>;
#endif

#if FAM == 1
struct IBase {
    virtual bool QueryInterface(uint32_t, void **) = 0;
    virtual uint32_t AddRef() = 0;
    virtual uint32_t Release() = 0;
};
struct Face : virtual IBase {
    virtual void Update() = 0;
};
struct CountedRef {
    Face *p = nullptr;
    CountedRef() = default;
    CountedRef(const CountedRef &o) : p(o.p)
    {
        if (p) p->AddRef();
    }
    CountedRef &operator=(const CountedRef &o)
    {
        if (o.p) o.p->AddRef();
        Face *old = p;
        p = o.p;
        if (old) old->Release();
        return *this;
    }
    ~CountedRef()
    {
        if (p) p->Release();
    }
};
using V = std::vector<CountedRef>;
void PushBack(V &v, const CountedRef &r) { v.push_back(r); }
void Destroy(V *v) { v->~V(); }
#endif

#if FAM == 2
template std::string std::operator+<char, std::char_traits<char>, std::allocator<char>>(std::string &&, const char *);
#endif

#if FAM == 4
struct Key48 {
    unsigned char mBytes[0x30];
    ~Key48(); // declared only: out of line, as the game's
};
struct Key48Hash {
    size_t operator()(const Key48 &key) const;
};
struct Key48Eq {
    bool operator()(const Key48 &a, const Key48 &b) const;
};
template class std::unordered_set<Key48, Key48Hash, Key48Eq>;
#endif

#if FAM == 5
struct Cell {
    uint32_t mValue;
    const char *GetText() const; // declared only: the game's 0xaeb800
};
struct Record {
    Cell mName;
    uint32_t mOther;
};
inline const Cell &KeyOf(const Cell &cell) { return cell; }
inline const Cell &KeyOf(const Record &record) { return record.mName; }
struct TextLess {
    template <class A, class B> bool operator()(const A &a, const B &b) const
    {
        return std::strcmp(KeyOf(a).GetText(), KeyOf(b).GetText()) < 0;
    }
};
template std::pair<std::vector<Record>::iterator, std::vector<Record>::iterator>
std::equal_range(std::vector<Record>::iterator, std::vector<Record>::iterator, const Cell &, TextLess);
#endif

#if FAM == 6
struct PropertyEntry {
    uint32_t mKey;
    uint32_t mValue[3];
};
struct EntryKeyLess {
    bool operator()(const PropertyEntry &entry, uint32_t key) const { return entry.mKey < key; }
};
template std::vector<PropertyEntry>::iterator
std::lower_bound(std::vector<PropertyEntry>::iterator, std::vector<PropertyEntry>::iterator, const uint32_t &, EntryKeyLess);
#endif

#if FAM == 7
struct LayerVertex {
    float x, y;
    int32_t level;
};
struct LayerVertexLess {
    bool operator()(const LayerVertex &a, const LayerVertex &b) const
    {
        if (a.level != b.level) return a.level < b.level;
        if (a.x != b.x) return a.x < b.x;
        return a.y < b.y;
    }
};
using VertexTree = std::map<LayerVertex, int32_t, LayerVertexLess>::_Mybase;
template std::_Tree_find_result<VertexTree::_Nodeptr> VertexTree::_Find_lower_bound<LayerVertex>(const LayerVertex &) const;
#endif

#if FAM == 8
struct Behavior; // only its address is used
struct Connection {
    Behavior *mObject;
    uint32_t mEvent;
    bool operator==(const Connection &other) const; // declared only: out of line, as the game's
};
struct BehaviorHash {
    size_t operator()(Behavior *object) const { return reinterpret_cast<size_t>(object); }
};
using Connections = std::multimap<uint32_t, Connection>;
using Table = std::unordered_map<Behavior *, Connections, BehaviorHash>;
template class std::unordered_map<Behavior *, Connections, BehaviorHash>;
// erase(key) is a member template (its _Erase), which the class instantiation leaves out.
size_t EraseKey(Table &table, Behavior *const &key) { return table.erase(key); }
// std::find over a key's run keeps pair's operator== (0x1aa2a8) out of line. The game's _Find_unchecked (0x1aa3e8)
// keeps the node in esi across the compare where this toolset reloads it: no flag set tried reproduces it.
template Connections::iterator std::find(Connections::iterator, Connections::iterator, const Connections::value_type &);
#endif

#if FAM == 9
struct NoCaseLess {
    bool operator()(const std::string &a, const std::string &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }
};
using NoCaseTree = std::set<std::string, NoCaseLess>::_Mybase;
template std::_Tree_find_result<NoCaseTree::_Nodeptr> NoCaseTree::_Find_lower_bound<std::string>(const std::string &) const;
#endif
#if FAM == 11
struct Node {
    virtual bool QueryInterface(uint32_t, void **) = 0;
    virtual uint32_t AddRef() = 0;
    virtual uint32_t Release() = 0;
};
class NodeRef {
public:
    NodeRef() = default;
    NodeRef(const NodeRef &other) : mNode(other.mNode)
    {
        if (mNode) mNode->AddRef();
    }
    NodeRef &operator=(const NodeRef &other)
    {
        Node *const old = mNode;
        if (other.mNode == old) return *this;
        if (other.mNode) other.mNode->AddRef();
        mNode = other.mNode;
        if (old) old->Release();
        return *this;
    }
    ~NodeRef()
    {
        if (mNode) mNode->Release();
    }

private:
    Node *mNode = nullptr;
};
struct Entry {
    NodeRef mNode;
    NodeRef mCursor;
};
using Entries = std::vector<Entry>;
void PushBack(Entries &v, const Entry &e) { v.push_back(e); }
template std::vector<Entry, std::allocator<Entry>>::~vector();
void Copy(Entries *to, const Entries &from) { ::new (to) Entries(from); }
#endif

#if FAM == 12
// (lane 261205e) the _stricmp-ordered string map of cLightSettings (value: a 12-byte vector): operator[](string &&)
// (0x3c6cc0); and the string set's _Erase_tree (0xcb0810: cTSAppPropertyFiles' key name set).
struct NoCaseLess {
    bool operator()(const std::string &a, const std::string &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }
};
using NoCaseMap = std::map<std::string, std::vector<int>, NoCaseLess>;
std::vector<int> &Index(NoCaseMap &m, std::string &&key) { return m[std::move(key)]; }
using StringNodes = std::_Tree_val<std::_Tree_simple_types<std::string>>;
template void StringNodes::_Erase_tree<std::allocator<std::_Tree_node<std::string, void *>>>(
    std::allocator<std::_Tree_node<std::string, void *>> &, StringNodes::_Nodeptr) noexcept;
#endif

#if FAM == 13
// (lane 261205e) vector of 12-byte trivially copyable elements whose default constructor is user-provided and empty
// (resize's value-initialization does nothing): resize's reallocation (0x299710).
struct Vec3 {
    Vec3() {}
    float x, y, z;
};
template void std::vector<Vec3>::_Resize_reallocate<std::_Value_init_tag>(size_t, const std::_Value_init_tag &);
#endif

#if FAM == 14
// (lane 261205e) FAM 1's vector of counted pointers through a virtual base, with the game's assignment (a self check,
// then nothing when the pointers are equal): insert (0x9d16d0), whose last assignment stays a call (0x9d2030).
struct IBase {
    virtual bool QueryInterface(uint32_t, void **) = 0;
    virtual uint32_t AddRef() = 0;
    virtual uint32_t Release() = 0;
};
struct Face : virtual IBase {
    virtual void Update() = 0;
};
struct CountedRef {
    Face *p = nullptr;
    CountedRef() = default;
    CountedRef(const CountedRef &o) : p(o.p)
    {
        if (p) p->AddRef();
    }
    CountedRef &operator=(const CountedRef &o)
    {
        if (&o != this) {
            Face *const old = p;
            if (o.p != old) {
                if (o.p) o.p->AddRef();
                p = o.p;
                if (old) old->Release();
            }
        }
        return *this;
    }
    ~CountedRef()
    {
        if (p) p->Release();
    }
};
using V = std::vector<CountedRef>;
V::iterator Insert(V &v, V::const_iterator where, const CountedRef &r) { return v.insert(where, r); }
#endif

#if FAM == 15
// (lane 261205e) operator+(const string &, const string &) (0x1c451e).
template std::string std::operator+<char, std::char_traits<char>, std::allocator<char>>(const std::string &, const std::string &);
#endif

#if FAM == 16
// (lane 261205e) the geometry builders' string set (0xa845c0's), ordered by _stricmp of temporary cRZStrings' texts
// (the comparator takes cRZStrings, so each std::string argument converts; the texts come through the table):
// _Lower_bound_duplicate (0xa848a0).
struct RZText {
    RZText(const std::string &text); // declared only: the game's 0x2574c0
    ~RZText();                        // declared only: the game's 0x141193
    virtual void Slot0();
    virtual void Slot1();
    virtual void Slot2();
    virtual void Slot3();
    virtual void Slot4();
    virtual const char *ToChar() const;
    uint32_t mWords[7];
};
struct RZNoCaseLess {
    bool operator()(const RZText &a, const RZText &b) const { return _stricmp(a.ToChar(), b.ToChar()) < 0; }
};
using RZNoCaseTree = std::set<std::string, RZNoCaseLess>::_Mybase;
template bool RZNoCaseTree::_Lower_bound_duplicate<std::string>(const RZNoCaseTree::_Nodeptr, const std::string &) const;
#endif

#if FAM >= 17 && FAM <= 18 || FAM == 98 || FAM == 28 || FAM == 33 || FAM == 39 || FAM == 73 || FAM == 78
// (lane 261205h) the allocator-service allocator: allocate inline, fetching the service once into a function-local
// static and calling its slot 3; deallocate is the out-of-line member the game folds into 0x197100/0x1d0903.
struct AllocService {
    virtual void Slot0();
    virtual void Slot1();
    virtual void Slot2();
    virtual void *Allocate(size_t size);
    virtual void Free(void *mem);
};
AllocService *__cdecl GetService();              // declared only: the game's 0x1be693
template <class T> struct ServiceAlloc {
    using value_type = T;
    ServiceAlloc() noexcept {}
    template <class U> ServiceAlloc(const ServiceAlloc<U> &) noexcept {}
    T *allocate(size_t n)
    {
        static AllocService *const service = GetService();
        return static_cast<T *>(service->Allocate(n * sizeof(T)));
    }
    void deallocate(T *p, size_t n); // declared only: the game's 0x197100 (one body for every T)
    template <class U> bool operator==(const ServiceAlloc<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const ServiceAlloc<U> &) const noexcept { return false; }
};
#endif

#if FAM == 17
// (lane 261205h) vector<16-byte resource key> over the allocator-service allocator: resize (0x9b2fb0) and its
// reallocation (0x1f4b70).
struct ResKey {
    uint32_t mType = 0, mGroup = 0, mInstance = 0, mResource = 0; // value-initialised by a loop (0x1f4ce0), not memset
};
using ResKeys = std::vector<ResKey, ServiceAlloc<ResKey>>;
template void ResKeys::resize(size_t);
template void ResKeys::_Resize_reallocate<std::_Value_init_tag>(size_t, const std::_Value_init_tag &);
#endif

#if FAM == 18
// (lane 261205h) list<RZ text> over the allocator-service allocator: the destructor (0x20fadb), whose node walk
// _Free_non_head is 0x1d5ea0.
struct RZText18 {
    ~RZText18(); // declared only: the game's cRZString destructor
    uint32_t mWords[7];
};
using RZTexts = std::list<RZText18, ServiceAlloc<RZText18>>;
void Destroy(RZTexts *texts) { texts->~RZTexts(); }
#endif

#if FAM == 19
// (lane 261205h) vector<4-byte trivial>::insert(where, first, last) from a forward range: _Insert_counted_range
// (0x9a3c90), which takes the unwrapped iterator.
template void std::vector<uint32_t>::_Insert_counted_range<const uint32_t *>(std::vector<uint32_t>::const_iterator,
                                                                            const uint32_t *, size_t);
template void std::vector<uint32_t>::_Insert_counted_range<uint32_t *>(std::vector<uint32_t>::const_iterator, uint32_t *,
                                                                      size_t);
#endif

#if FAM == 20
// (lane 261205h) vector<char>::insert(where, first, last) from a pointer range: _Insert_counted_range (0x1be8b6).
template void std::vector<char>::_Insert_counted_range<const char *>(std::vector<char>::const_iterator, const char *, size_t);
template void std::vector<char>::_Insert_counted_range<char *>(std::vector<char>::const_iterator, char *, size_t);
#endif

#if FAM == 21
// (lane 261205h) vector<const char *>(count, value) (0xa7b0f0).
template std::vector<const char *>::vector(size_t, const char *const &, const std::allocator<const char *> &);
#endif

#if FAM == 22
// (lane 261205h) equal_range over 16-byte named entries (the text at +0, a flag at +0xc that sorts an entry before a
// key of the same text) with a comparator holding whether case counts (strcmp, else _stricmp) (0xb0bb50).
struct NamedEntry {
    const char *mText;
    uint32_t mWords[2];
    bool mBeforeEqual;
};
struct NameKey {
    const char *mText;
};
inline int CompareNames(const char *a, const char *b, bool caseSensitive)
{
    return caseSensitive ? std::strcmp(a, b) : _stricmp(a, b);
}
struct NameLess {
    bool mCaseSensitive;
    bool operator()(const NamedEntry &entry, const NameKey &key) const
    {
        const int order = CompareNames(entry.mText, key.mText, mCaseSensitive);
        return order == 0 ? entry.mBeforeEqual : order < 0;
    }
    bool operator()(const NameKey &key, const NamedEntry &entry) const
    {
        return CompareNames(key.mText, entry.mText, mCaseSensitive) < 0;
    }
};
template std::pair<NamedEntry *, NamedEntry *> std::equal_range(NamedEntry *, NamedEntry *, const NameKey &, NameLess);
template std::pair<std::vector<NamedEntry>::iterator, std::vector<NamedEntry>::iterator>
std::equal_range(std::vector<NamedEntry>::iterator, std::vector<NamedEntry>::iterator, const NameKey &, NameLess);
#endif

#if FAM == 23
// (lane 261205j) vector<28-byte entry>::resize(n): the entry's constructor is user-provided and empty, so growing
// leaves the new entries' bytes as they were.
struct Entry28 {
    alignas(4) char mBytes[28];
    Entry28() {}
};
template void std::vector<Entry28>::resize(size_t);
#endif

#if FAM == 24
// (lane 261205j) list<counted pointer>: _Free_non_head (0x99df40), Release through the table, called from clear (the
// destructor would also match 0x8c1260, which has its own status entry).
struct CountedFace {
    virtual bool QueryInterface();
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct CountedPtr {
    CountedFace *mObject = nullptr;
    CountedPtr() = default;
    CountedPtr(const CountedPtr &other) : mObject(other.mObject) { if (mObject) mObject->AddRef(); }
    ~CountedPtr() { if (mObject) mObject->Release(); }
};
void ClearCountedList(std::list<CountedPtr> &list) { list.clear(); }
#endif

#if FAM == 25
// (lane 261206k) cTextureManager's record map (src/sg/cTextureManager.h): map<name cell, record> ordered by the cell's
// handle. The cell's destructor (closing its handle) is out of line (0xaeb760); the record holds its texture through a
// counted pointer (a plain destructor body releasing it puts the EH state change after the name's destructor instead
// of before). _Tree::_Erase_tree (0xadcf80), erase(key) (0xadebb0) and _Unchecked_begin (0xb07a60), /EHsc /O2 /GS-.
// The record and pair destructors (0xadd430, 0xadd3c0) also match but are game code (db/library-exclusions.jsonl).
struct PoolCell {
    uint32_t mValue;
};
struct NamedCell : PoolCell {
    explicit NamedCell(uint32_t value) { mValue = value; }
    NamedCell(const NamedCell &other);
    ~NamedCell();
};
struct PoolCellLess {
    using is_transparent = void;
    bool operator()(const PoolCell &a, const PoolCell &b) const { return a.mValue < b.mValue; }
};
struct TextureFace {
    virtual bool QueryInterface(uint32_t, void **);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct TexturePtr {
    TextureFace *mObject;
    ~TexturePtr()
    {
        if (mObject) mObject->Release();
    }
};
struct TextureRecord {
    NamedCell name;
    TexturePtr texture;
    int32_t references;
    uint32_t id;
    uint32_t flags;
    TextureRecord(const TextureRecord &other);
};
using TextureRecordMap = std::map<NamedCell, TextureRecord, PoolCellLess>;
void ClearTextureRecords(TextureRecordMap &records) { records.clear(); }
size_t EraseTextureRecord(TextureRecordMap &records, const NamedCell &name) { return records.erase(name); }
#endif

#if FAM == 26
// (lane 261206k) unordered_map over a 16-byte key hashed by its third word (the resource manager's by-key table; its
// lookup 0x1f5570 is src/std/StdHash.h's Find128) to a 0x28-byte value whose destructor is out of line (0x99e7b0,
// game code: it inlines the RZ text destructor): erase(iterator) (0x99e110).
struct Key16 {
    uint32_t mWords[4];
};
struct Key16Hash {
    size_t operator()(const Key16 &key) const noexcept { return key.mWords[2]; }
};
struct Key16Equal {
    bool operator()(const Key16 &a, const Key16 &b) const noexcept
    {
        return std::memcmp(&a, &b, sizeof(a)) == 0;
    }
};
struct Value28 {
    alignas(4) char mBytes[0x28];
    Value28();
    ~Value28();
};
using Key16Map = std::unordered_map<Key16, Value28, Key16Hash, Key16Equal>;
Key16Map::iterator EraseKey16(Key16Map &map, Key16Map::const_iterator at) { return map.erase(at); }
#endif

#if FAM >= 27 && FAM <= 30
// (lane 261206s) the game's units call the over-aligned allocation (0x1412ed) out of line where a small unit inlines
// it: declared here and defined nowhere (probe_knobs.h's KN bit 0), so the call stays.
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
#endif

#if FAM == 27
// (lane 261206s) vector<counted pointer to an interface, Release in slot 2> (the effects maps, the lighting manager's
// per-light lists, the imposter creator's level images): resize's _Resize_reallocate (0x2941e0) and the resize
// callers 0x2b5710 and 0x4991e0, /EHsc /O2 /GS-.
struct CountedFace {
    virtual bool QueryInterface(uint32_t id, void **out);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct FacePtr {
    CountedFace *mFace = nullptr;
    FacePtr() = default;
    FacePtr(const FacePtr &other) : mFace(other.mFace)
    {
        if (mFace) mFace->AddRef();
    }
    ~FacePtr()
    {
        if (mFace) mFace->Release();
    }
    FacePtr &operator=(const FacePtr &other);
};
template class std::vector<FacePtr>;
void PushFacePtr(std::vector<FacePtr> &v, const FacePtr &x) { v.push_back(x); }
#endif

#if FAM == 28
// (lane 261206s) vector<16-byte rect, ServiceAlloc with a construct member> (the footprint rects, src/sg/
// FootprintRects.h): push_back's _Emplace_reallocate (0x255f70; the construct member makes the relocation element by
// element, not a memmove) and the incidental 0x800990 (the same over another 16-byte element), /EHsc /O2 /GS-.
struct Rect16 {
    float mX1, mY1, mX2, mY2;
};
template <class T> struct ConstructAlloc : ServiceAlloc<T> {
    template <class U> struct rebind {
        using other = ConstructAlloc<U>;
    };
    ConstructAlloc() noexcept {}
    template <class U> ConstructAlloc(const ConstructAlloc<U> &) noexcept {}
    template <class U, class... Args> void construct(U *at, Args &&...args)
    {
        ::new (static_cast<void *>(at)) U(std::forward<Args>(args)...);
    }
};
using Rects16 = std::vector<Rect16, ConstructAlloc<Rect16>>;
void AppendRect(Rects16 &rects, const Rect16 &rect) { rects.push_back(rect); }
#endif

#if FAM == 29
// (lane 261206s) vector<0xa4-byte entry whose copy, assignment and destructor are out of line> (cAnimScene's scene
// events, the camera parser's definitions): push_back's _Emplace_reallocate (0xa1ae30, 0xb42ef0), the copy loop
// (0xa1b090), the destroy loops (0xa1ae00, 0xa1b530, 0xb42bc0, 0xb437b0), /EHsc /O2 /GS-. The stand-in's scalar
// deleting destructor folds onto game deleting destructors: db/library-exclusions.jsonl.
struct Entry164 {
    float mTime;
    char mTexts[5][0x20];
    Entry164(const Entry164 &other);
    ~Entry164();
    Entry164 &operator=(const Entry164 &other);
};
void AppendEntry164(std::vector<Entry164> &entries, const Entry164 &entry) { entries.push_back(entry); }
#endif

#if FAM == 30
// (lane 261206s) vector<0xcc-byte entry whose constructors, assignment and destructor are out of line>: resize's
// value-construct loop (0xa63f90) and the over-aligned deallocation (0x2e5910), /O2 /GS-. resize itself (0xa69bf0)
// does not match: the game's calls its element destroy loop through a folded _Tidy (0x2a3d40). The stand-in's scalar
// deleting destructor folds onto game deleting destructors: db/library-exclusions.jsonl.
struct Entry204 {
    char mBytes[0xcc];
    Entry204();
    Entry204(const Entry204 &other);
    ~Entry204();
    Entry204 &operator=(const Entry204 &other);
};
template void std::vector<Entry204>::resize(size_t);
#endif

#if FAM == 31
// (lane 261206s) std::sort over record pointers ordered by the unsigned word at +0x10 (the DBPF index's sorted entry
// pointers): _Sort_unchecked (0x9a5bf0), _Partition_by_median_guess_unchecked (0x9a4450), _Guess_median_unchecked
// (0x9a3b30) and _Pop_heap_hole_by_index (0x9a4ed0), /EHsc /O2 /GS-.
struct KeyedRecord {
    uint32_t mHead[4];
    uint32_t mKey;
};
struct ByRecordKey {
    bool operator()(const KeyedRecord *a, const KeyedRecord *b) const { return a->mKey < b->mKey; }
};
void SortRecords(KeyedRecord **first, KeyedRecord **last) { std::sort(first, last, ByRecordKey()); }
#endif

#if FAM == 32
// unordered_map<uint32_t, void *> _Try_emplace (0x15b2b0, plus 0x1d75b0, 0x1d8050, 0x957f20, 0x5b7bf0), /EHsc /O2 /GS-.
#include <unordered_map>
void UnorderedMapProbe(std::unordered_map<uint32_t, void *> &m, const uint32_t &k, void *v)
{
    std::unordered_map<uint32_t, void *> fresh;
    fresh[k] = v;
    m[k] = fresh[k];
}
#endif

#if FAM == 33
// std::_Tree<..., ServiceAlloc>::_Erase_tree (0x2c9bd0 /EHsc /O2 /GS-, 0xd6ef3f /EHsc /O2, 0x790f9c /EHsc /O1 /GS-).
void EraseTreeServiceAllocProbe(std::set<uint32_t, std::less<uint32_t>, ServiceAlloc<uint32_t>> &s)
{
    s.clear();
}
#endif

#if FAM == 34
// std::vector<counted pointer>::_Reallocate<0> (0x158da0, /EHsc /O2 /GS-): both reserve and push_back keep
// _Change_array out of line while inlining _Allocate_manually_vector_aligned.
struct CountedFace34 {
    virtual bool QueryInterface(uint32_t id, void **out);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct FacePtr34 {
    CountedFace34 *mFace = nullptr;
    FacePtr34() = default;
    FacePtr34(const FacePtr34 &other) : mFace(other.mFace)
    {
        if (mFace) mFace->AddRef();
    }
    ~FacePtr34()
    {
        if (mFace) mFace->Release();
    }
    FacePtr34 &operator=(const FacePtr34 &other);
};
template void std::vector<FacePtr34>::reserve(size_t);
template void std::vector<FacePtr34>::push_back(const FacePtr34 &);
#endif

#if FAM == 35
// std::vector<8-byte non-trivially-copyable>::_Reallocate<0> (0x9cd4d0, /EHa /O2 /GS-).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Blob8Copy35 {
    uint32_t a, b;
    Blob8Copy35(const Blob8Copy35 &o) : a(o.a), b(o.b) {}
};
template <>
Blob8Copy35 *std::_Uninitialized_copy<Blob8Copy35 *, Blob8Copy35 *, std::allocator<Blob8Copy35>>(
    Blob8Copy35 *, Blob8Copy35 *, Blob8Copy35 *, std::allocator<Blob8Copy35> &);
void PushBlob8_35(std::vector<Blob8Copy35> &v, const Blob8Copy35 &x) { v.push_back(x); }
void ReserveBlob8_35(std::vector<Blob8Copy35> &v, size_t n) { v.reserve(n); }
#endif

#if FAM == 36
// std::vector<8-byte with user-defined operator= & defaulted copy ctor>::_Emplace_reallocate (0x9cd360, /EHa /O2 /GS-).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Blob8Assign36 {
    uint32_t a, b;
    Blob8Assign36(const Blob8Assign36 &) = default;
    Blob8Assign36 &operator=(const Blob8Assign36 &o)
    {
        a = o.a;
        b = o.b;
        return *this;
    }
};
template <>
Blob8Assign36 *std::_Uninitialized_move<Blob8Assign36 *, std::allocator<Blob8Assign36>>(
    Blob8Assign36 *const, Blob8Assign36 *const, Blob8Assign36 *, std::allocator<Blob8Assign36> &);
void PushBlob8_36(std::vector<Blob8Assign36> &v, const Blob8Assign36 &x) { v.push_back(x); }
void ReserveBlob8_36(std::vector<Blob8Assign36> &v, size_t n) { v.reserve(n); }
#endif

#if FAM == 38
// std::unordered_map<uint32_t, uint32_t>::operator[] helpers (0x3b9630, 0xbc3e10, 0x1bf838).
using Map38 = std::unordered_map<uint32_t, uint32_t>;
uint32_t &IndexMap38(Map38 &m, const uint32_t &k) { return m[k]; }
#endif

#if FAM == 39
// std::vector<uint32_t, ConstructAlloc>::_Emplace_reallocate (0x41dbd0, 286 B), plus ServiceAlloc<T>::allocate
// for 0x28-byte (0x2e5870) and 0x14-byte (0x204140) nodes.
template <class T> struct ConstructAlloc39 : ServiceAlloc<T> {
    template <class U> struct rebind {
        using other = ConstructAlloc39<U>;
    };
    ConstructAlloc39() noexcept {}
    template <class U> ConstructAlloc39(const ConstructAlloc39<U> &) noexcept {}
    template <class U, class... Args> void construct(U *at, Args &&...args)
    {
        ::new (static_cast<void *>(at)) U(std::forward<Args>(args)...);
    }
};
void PushWord39(std::vector<uint32_t, ConstructAlloc39<uint32_t>> &v, const uint32_t &x) { v.push_back(x); }
struct Node40_39 { uint32_t w[10]; };
struct Node20_39 { uint32_t w[5]; };
Node40_39 *Alloc40_39(ServiceAlloc<Node40_39> &a, size_t n) { return a.allocate(n); }
Node20_39 *Alloc20_39(ServiceAlloc<Node20_39> &a, size_t n) { return a.allocate(n); }
#endif

#if FAM == 40
// std::vector<16-byte struct with 3 dwords + 1 byte + noexcept copy>::_Emplace_reallocate (0x30d610, 377 B)
// and its _Uninitialized_move (0x30dac0, 75 B).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Entry16_40 {
    uint32_t a, b, c;
    uint8_t d;
    Entry16_40(const Entry16_40 &o) noexcept : a(o.a), b(o.b), c(o.c), d(o.d) {}
};
void PushEntry40(std::vector<Entry16_40> &v, const Entry16_40 &x) { v.push_back(x); }
#endif

#if FAM == 41
// std::vector<CountedRef>::_Emplace_reallocate (0x2c9800, 473 B).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Face41 {
    virtual bool QueryInterface(uint32_t, void **);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct FacePtr41 {
    Face41 *mFace = nullptr;
    FacePtr41() = default;
    FacePtr41(const FacePtr41 &o) : mFace(o.mFace) { if (mFace) mFace->AddRef(); }
    ~FacePtr41() { if (mFace) mFace->Release(); }
    FacePtr41 &operator=(const FacePtr41 &o);
};
template <>
FacePtr41 *std::_Uninitialized_copy<FacePtr41 *, FacePtr41 *, std::allocator<FacePtr41>>(
    FacePtr41 *, FacePtr41 *, FacePtr41 *, std::allocator<FacePtr41> &);
void PushFace41(std::vector<FacePtr41> &v, const FacePtr41 &x) { v.push_back(x); }
#endif

#if FAM == 42
// std::map<Key3_int32, std::string>: _Find_lower_bound (0x2eb850, 98 B) and _Erase_tree (0x2eb690, 130 B).
struct Key3_42 {
    int32_t a, b, c;
    bool operator<(const Key3_42 &o) const
    {
        if (a != o.a) return a < o.a;
        if (b != o.b) return b < o.b;
        return c < o.c;
    }
};
using Map42 = std::map<Key3_42, std::string>;
std::string &IndexMap42(Map42 &m, const Key3_42 &k) { return m[k]; }
void ClearMap42(Map42 &m) { m.clear(); }
#endif

#if FAM == 43
// std::vector<0x7c-byte entry with out-of-line copy & dtor>::_Emplace_reallocate (0x2eb1e0, 542 B).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Entry7C_43 {
    uint32_t w[0x7c / 4];
    Entry7C_43(const Entry7C_43 &);
    ~Entry7C_43();
    Entry7C_43 &operator=(const Entry7C_43 &);
};
void PushEntry7C_43(std::vector<Entry7C_43> &v, const Entry7C_43 &x) { v.push_back(x); }
#endif

#if FAM == 44
// std::vector<{CountedRef, uint32[3]}>::_Emplace_reallocate (0x2eb430, 557 B).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Face44 {
    virtual bool QueryInterface(uint32_t, void **);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct Entry16Ref44 {
    Face44 *mFace = nullptr;
    uint32_t a, b, c;
    Entry16Ref44() = default;
    Entry16Ref44(const Entry16Ref44 &o) : mFace(o.mFace), a(o.a), b(o.b), c(o.c) { if (mFace) mFace->AddRef(); }
    ~Entry16Ref44() { if (mFace) mFace->Release(); }
    Entry16Ref44 &operator=(const Entry16Ref44 &o);
};
void PushEntry16Ref44(std::vector<Entry16Ref44> &v, const Entry16Ref44 &x) { v.push_back(x); }
#endif

#if FAM == 46
// (lane 261213y) std::vector<{16 plain bytes}>::_Resize_reallocate (0x9a5640, 351 B), /EHa /O2 /GS-.
struct Plain16_46 {
    uint32_t w[4];
};
template void std::vector<Plain16_46>::resize(size_t, const Plain16_46 &);
#endif

#if FAM == 48
// (lane 261213y) std::sort over 16-byte entries by (hi, lo) (0x9a6330 + 0x9a4130, 0x9a43e0, 0x9a4c70, 0x9a51d0), /EHsc /O2 /GS-.
struct Entry16_48 {
    uint32_t lo, hi, a, b;
};
struct Key64Less48 {
    bool operator()(const Entry16_48 &a, const Entry16_48 &b) const
    {
        if (a.hi != b.hi) return a.hi < b.hi;
        return a.lo < b.lo;
    }
};
void Sort48(Entry16_48 *first, Entry16_48 *last) { std::sort(first, last, Key64Less48{}); }
#endif

#if FAM == 49
// (lane 261213y) std::unordered_map<Key8, vector<Blob16>>: _Emplace (0x9a6760), _Forced_rehash (0x9b2770),
// ~_Hash (0x9a73f0), _Free_non_head (0x9a3ae0), pair dtor (0x9a6550).
// Note: _Find_last (0x1f10b0) is excluded in db/library-exclusions.jsonl pending StdHash reconciliation.
struct Key8_49 {
    uint32_t a, b;
};
struct Key8Hash49 {
    size_t operator()(const Key8_49 &k) const noexcept { return k.a + k.b; }
};
struct Key8Eq49 {
    bool operator()(const Key8_49 &x, const Key8_49 &y) const noexcept { return x.a == y.a && x.b == y.b; }
};
struct Blob16_49 {
    uint32_t w[4];
};
using Map49 = std::unordered_map<Key8_49, std::vector<Blob16_49>, Key8Hash49, Key8Eq49>;
void Emplace49(Map49 &m, std::pair<const Key8_49, std::vector<Blob16_49>> &&p) { m.insert(std::move(p)); }
void Destroy49(Map49 *m) { m->~Map49(); }
#endif

#if FAM == 50
// (lane 261213y) std::map<uint32_t, uint32_t, less, MallocAlloc>::_Emplace (0x9a6a30, 157 B).
void *__cdecl RZ_Malloc50(size_t n);
void __cdecl RZ_Free50(void *p);
template <class T> struct MallocAlloc50 {
    using value_type = T;
    MallocAlloc50() noexcept {}
    template <class U> MallocAlloc50(const MallocAlloc50<U> &) noexcept {}
    T *allocate(size_t n) { return static_cast<T *>(RZ_Malloc50(n * sizeof(T))); }
    void deallocate(T *p, size_t) { RZ_Free50(p); }
    template <class U> bool operator==(const MallocAlloc50<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const MallocAlloc50<U> &) const noexcept { return false; }
};
using Map50 = std::map<uint32_t, uint32_t, std::less<uint32_t>, MallocAlloc50<std::pair<const uint32_t, uint32_t>>>;
template class std::map<uint32_t, uint32_t, std::less<uint32_t>, MallocAlloc50<std::pair<const uint32_t, uint32_t>>>;
void Insert50(Map50 &m, const std::pair<const uint32_t, uint32_t> &p) { m.insert(p); }
#endif

#if FAM == 51
// (lane 261213y) std::vector<8-byte entry with empty default ctor>::vector(size_t, const allocator &) (0x9a6b40, 172 B).
struct Entry8_51 {
    uint32_t a, b;
    Entry8_51() {}
};
template std::vector<Entry8_51>::vector(size_t, const std::allocator<Entry8_51> &);
#endif

#if FAM == 52
// (lane 261213y) std::unordered_set<uint32_t>::unordered_set() (0xac94b0, 289 B).
using Set52 = std::unordered_set<uint32_t>;
Set52 *Construct52(void *at) { return ::new (at) Set52(); }
#endif

#if FAM == 53
// (lane 261213y) std::unordered_map<Key16, Value28, Key16Hash, Key16Equal>::find (0x99e180, 47 B).
struct Key16_53 {
    uint32_t mWords[4];
};
struct Key16Hash53 {
    size_t operator()(const Key16_53 &key) const noexcept { return key.mWords[2]; }
};
struct Key16Equal53 {
    bool operator()(const Key16_53 &a, const Key16_53 &b) const noexcept { return std::memcmp(&a, &b, sizeof(a)) == 0; }
};
struct Value28_53 {
    alignas(4) char mBytes[0x28];
    Value28_53();
    ~Value28_53();
};
using Key16Map53 = std::unordered_map<Key16_53, Value28_53, Key16Hash53, Key16Equal53>;
template class std::unordered_map<Key16_53, Value28_53, Key16Hash53, Key16Equal53>;
Key16Map53::iterator FindKey16_53(Key16Map53 &map, const Key16_53 &k) { return map.find(k); }
#endif

#if FAM == 55
// (lane 261213y) FAM 49's _Forced_rehash (0x9b2770, 300 B) keeping _Hash_vec::_Assign_grow out of line, /O2 /GS-.
struct Key8_55 {
    uint32_t a, b;
};
struct Key8Hash55 {
    size_t operator()(const Key8_55 &k) const noexcept { return k.a + k.b; }
};
struct Key8Eq55 {
    bool operator()(const Key8_55 &x, const Key8_55 &y) const noexcept { return x.a == y.a && x.b == y.b; }
};
struct Blob16_55 {
    uint32_t w[4];
};
using Map55 = std::unordered_map<Key8_55, std::vector<Blob16_55>, Key8Hash55, Key8Eq55>;
template class std::unordered_map<Key8_55, std::vector<Blob16_55>, Key8Hash55, Key8Eq55>;
void Emplace55(Map55 &m, std::pair<const Key8_55, std::vector<Blob16_55>> &&p) { m.insert(std::move(p)); }
#endif

#if FAM == 56
// (lane 261213y bonus) std::unordered_map<uint32_t, {bool, uint32_t}, IdHash>::_Try_emplace (0x99df80, 387 B), /O2 /GS-.
struct IdHash56 {
    size_t operator()(uint32_t k) const noexcept { return k; }
};
struct Val8_56 {
    bool a;
    uint32_t b;
    Val8_56() : a(false), b(0) {}
};
using Map56 = std::unordered_map<uint32_t, Val8_56, IdHash56>;
Val8_56 &Index56(Map56 &m, const uint32_t &k) { return m[k]; }
#endif

#if FAM == 57 || FAM == 60
// (lane 261213y bonus) std::unordered_map<Key16, Blob12, Key16Hash, Key16Eq, MallocAlloc>:
// FAM 57 (explicit class): _Forced_rehash (0x9b28a0, 338 B), _Assign_grow (0x9b26f0), erase (0x9a6910, 103 B), dtor (0x9a7460).
// FAM 60 (single insert): _Emplace (0x9b2c90, 391 B).
// Note: _Find_last (0x1f5570) is excluded in db/library-exclusions.jsonl pending StdHash reconciliation.
void *__cdecl RZ_Malloc57(size_t n);
void __cdecl RZ_Free57(void *p);
template <class T> struct MallocAlloc57 {
    using value_type = T;
    MallocAlloc57() noexcept {}
    template <class U> MallocAlloc57(const MallocAlloc57<U> &) noexcept {}
    T *allocate(size_t n) { return static_cast<T *>(RZ_Malloc57(n * sizeof(T))); }
    void deallocate(T *p, size_t) { if (p) RZ_Free57(p); }
    template <class U> bool operator==(const MallocAlloc57<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const MallocAlloc57<U> &) const noexcept { return false; }
};
struct Key16_57 {
    uint32_t w[4];
};
struct Key16Hash57 {
    size_t operator()(const Key16_57 &k) const noexcept { return k.w[2]; }
};
struct Key16Eq57 {
    bool operator()(const Key16_57 &a, const Key16_57 &b) const noexcept
    {
        return a.w[0] == b.w[0] && a.w[1] == b.w[1] && a.w[2] == b.w[2] && a.w[3] == b.w[3];
    }
};
struct Blob12_57 {
    uint32_t w[3];
};
using Map57 = std::unordered_map<Key16_57, Blob12_57, Key16Hash57, Key16Eq57, MallocAlloc57<std::pair<const Key16_57, Blob12_57>>>;
#if FAM == 57
template class std::unordered_map<Key16_57, Blob12_57, Key16Hash57, Key16Eq57, MallocAlloc57<std::pair<const Key16_57, Blob12_57>>>;
Map57::iterator Erase57(Map57 &m, Map57::const_iterator at) { return m.erase(at); }
#else
void Insert60(Map57 &m, const std::pair<const Key16_57, Blob12_57> &p) { m.insert(p); }
#endif
#endif

#if FAM == 59
// (lane 261213y bonus) std::string::compare(size_t, size_t, const std::string &) const (0x1e8de0, 182 B), /O2 /GS-.
template int std::string::compare(size_t, size_t, const std::string &) const;
#endif

#if FAM == 61
// (lane 261213zd) std::string::find_first_not_of / find_last_not_of (const char *, size_t) (0x1adc1a, 0x1adc4e).
template class std::basic_string<char, std::char_traits<char>, std::allocator<char>>;
#endif

#if FAM == 62
// (lane 261213zd) std::vector<Elem32>::_Resize_reallocate (0x18b9a0) & _Uninitialized_value_construct_n (0x18bad0).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Elem32_62 {
    uint32_t w[8];
    Elem32_62();
};
template <> Elem32_62 *std::_Copy_memmove<Elem32_62 *, Elem32_62 *>(Elem32_62 *, Elem32_62 *, Elem32_62 *);
template void std::vector<Elem32_62>::resize(size_t);
#endif

#if FAM == 63
// (lane 261213zd) /EHsc /Od std::unordered_map<int, int>::find iterator ctor (0x57c230).
using Map63 = std::unordered_map<int, int>;
Map63::iterator Find63(Map63 &m, const int &k) { return m.find(k); }
#endif

#if FAM == 67
// (lane 261213zd) std::vector<Plain8>::_Reallocate<0> (0x9a5500), /EHa /O2 /GS-.
struct Plain8_67 {
    uint32_t a, b;
};
void Reserve67(std::vector<Plain8_67> &v, size_t n) { v.reserve(n); }
#endif

#if FAM == 69
// (lane 261213zd) std::vector<char>::_Reallocate<0> (0x9a52a0), /EHa /O2 /GS-.
void Reserve69(std::vector<char> &v, size_t n) { v.reserve(n); }
#endif

#if FAM == 70
// (lane 261213zd) std::_Tree<map<Key24, CountedPtr>>::_Erase_tree (0x3044c0), /EHsc /O2 /GS-.
struct Face70 {
    virtual bool QueryInterface(uint32_t, void **);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct FacePtr70 {
    Face70 *mFace = nullptr;
    ~FacePtr70() { if (mFace) mFace->Release(); }
};
struct Key24_70 {
    uint32_t w[6];
    bool operator<(const Key24_70 &o) const;
};
void Clear70(std::map<Key24_70, FacePtr70> &m) { m.clear(); }
#endif

#if FAM == 71
// (lane 261213zd) std::list<CountedPtr>::push_front (0x9a3080), /O2 /GS-.
struct Face71 {
    virtual bool QueryInterface(uint32_t, void **);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct FacePtr71 {
    Face71 *mFace = nullptr;
    FacePtr71(const FacePtr71 &o) : mFace(o.mFace) { if (mFace) mFace->AddRef(); }
    ~FacePtr71() { if (mFace) mFace->Release(); }
};
void PushFront71(std::list<FacePtr71> &l, const FacePtr71 &x) { l.push_front(x); }
#endif

#if FAM == 72
// (lane 261213zd) std::unique<std::vector<uint32_t>::iterator> (0x1d8900).
template std::vector<uint32_t>::iterator std::unique(std::vector<uint32_t>::iterator, std::vector<uint32_t>::iterator);
#endif

#if FAM == 73
// (lane 261213zd) std::list<ServiceString, ServiceAlloc> emplace op2 ctor/dtor (0x236726, 0x236e5d).
struct SvcStr73 {
    uint32_t w[6];
    SvcStr73(const SvcStr73 &);
    ~SvcStr73();
};
using List73 = std::list<SvcStr73, ServiceAlloc<SvcStr73>>;
void Push73(List73 &l, const SvcStr73 &s) { l.push_back(s); }
#endif

#if FAM == 75
// (lane 261213zd) std::sort over uint32_t * (0x1d70f0, 0x1d6e50, 0x1d6fc0, 0x1d5f30).
void Sort75(uint32_t *first, uint32_t *last) { std::sort(first, last); }
#endif

#if FAM == 76
// (lane 261213zd) std::unordered_map<uint32_t, std::vector<uint32_t>, IdHash>::_Try_emplace (0x1d77a0) + helpers.
struct IdHash76 {
    size_t operator()(uint32_t k) const noexcept { return k; }
};
using Map76 = std::unordered_map<uint32_t, std::vector<uint32_t>, IdHash76>;
std::vector<uint32_t> &Index76(Map76 &m, const uint32_t &k) { return m[k]; }
#endif

#if FAM == 78
// (lane 261213zd) std::vector<CountedPtr, ServiceAllocInlineFree>::_Tidy (0x1f1f70, 201 B), /EHsc /O2 /GS-.
struct Face78 {
    virtual bool QueryInterface(uint32_t, void **);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct FacePtr78 {
    Face78 *mFace = nullptr;
    ~FacePtr78() { if (mFace) mFace->Release(); }
};
template <class T> struct ServiceAllocInline78 {
    using value_type = T;
    ServiceAllocInline78() noexcept {}
    template <class U> ServiceAllocInline78(const ServiceAllocInline78<U> &) noexcept {}
    T *allocate(size_t n);
    void deallocate(T *p, size_t)
    {
        static AllocService *const service = GetService();
        service->Free(p);
    }
    template <class U> bool operator==(const ServiceAllocInline78<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const ServiceAllocInline78<U> &) const noexcept { return false; }
};
void Destroy78(std::vector<FacePtr78, ServiceAllocInline78<FacePtr78>> *v) { v->~vector(); }
#endif

#if FAM == 81
// (lane 261213zd) std::_Tree<map<Key12, CountedPtr>>::_Erase_tree (0x2f2610, 128 B), /EHsc /O2 /GS-.
struct Face81 {
    virtual bool QueryInterface(uint32_t, void **);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct FacePtr81 {
    Face81 *mFace = nullptr;
    ~FacePtr81() { if (mFace) mFace->Release(); }
};
struct Key12_81 {
    uint32_t w[3];
    bool operator<(const Key12_81 &o) const;
};
void Clear81(std::map<Key12_81, FacePtr81> &m) { m.clear(); }
#endif

#if FAM == 82
// (lane 261213zd) std::_Tree<map<Key3_zxy, uint32_t>>::_Find_lower_bound (0x32f9b0, 98 B).
struct Key3_82 {
    int32_t x, y, z;
    bool operator<(const Key3_82 &o) const
    {
        if (z != o.z) return z < o.z;
        if (x != o.x) return x < o.x;
        return y < o.y;
    }
};
using Tree82 = std::map<Key3_82, uint32_t>::_Mybase;
template std::_Tree_find_result<Tree82::_Nodeptr> Tree82::_Find_lower_bound<Key3_82>(const Key3_82 &) const;
#endif

#if FAM == 84
// (lane 261213zd) std::unordered_map<uint32_t, CountedPtr>: ~_Hash (0x1d9250) & _Free_non_head (0x1d5dd0).
struct Face84 {
    virtual bool QueryInterface(uint32_t, void **);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct FacePtr84 {
    Face84 *mFace = nullptr;
    ~FacePtr84() { if (mFace) mFace->Release(); }
};
using Map84 = std::unordered_map<uint32_t, FacePtr84>;
void Destroy84(Map84 *m) { m->~Map84(); }
void Clear84(Map84 &m) { m.clear(); }
#endif

#if FAM == 85
// (lane 261213zd) std::deque<uint32_t>::_Tidy() (0x3cfe90, 141 B).
void Destroy85(std::deque<uint32_t> *d) { d->~deque(); }
#endif

#if FAM == 86 || FAM == 87 || FAM == 88
// (lane 261213zm) cRZString layout: std::string base first so it constructs before the polymorphic cIGZString base
// (MSVC places the polymorphic base at +0 and std::string at +4, matching the original's construction order).
struct IStringBase86 {
    virtual void Slot0() = 0;
};
struct RZStr86 : public std::string, public IStringBase86 {
    uint32_t mRefCount;
    RZStr86() : std::string(), mRefCount(0) {}
    RZStr86(const RZStr86 &o, uint32_t pos = 0, uint32_t count = 0xFFFFFFFFu)
        : std::string(o, pos, count), IStringBase86(), mRefCount(0) {}
    void Slot0() override;
};
#endif

#if FAM == 86
// (lane 261213zm) std::list<OptionEntry>::list(const list&) (0xca4b10, 415 B) and
// _Default_allocator_traits::construct (0xca4a60, 86 B), /EHsc /O2 /GS-.
struct OptionEntry86 {
    RZStr86 name;
    uint32_t value;
};
using OptList86 = std::list<OptionEntry86>;
OptList86 *CopyList86(void *at, const OptList86 &src) { return ::new (at) OptList86(src); }
#endif

// FAM 87 (0x2a4cb0) intentionally dropped in coordinator pre-merge review: a 218-byte copy
// constructor of two cRZString members is indistinguishable in machine code between std::pair
// and a two-string game aggregate (SGTextPair), so it is not library-tagged.

#if FAM == 88
// (lane 261213zm) std::unordered_map<Key16, DirFileEntry, Key16Hash, Key16Eq>::operator[] (0x99e9c0, 274 B),
// /O2 /GS- /D_HAS_EXCEPTIONS=0 (keeping _Rehash_for_1 and _Insert_new_node_before out of line).
struct Key16_88 {
    uint32_t w[4];
};
struct Key16Hash88 {
    size_t operator()(const Key16_88 &k) const noexcept { return k.w[2]; }
};
struct Key16Eq88 {
    bool operator()(const Key16_88 &a, const Key16_88 &b) const noexcept { return std::memcmp(&a, &b, 16) == 0; }
};
struct DirEntry88 {
    RZStr86 path;
    std::list<void *> items;
    DirEntry88() {}
};
using Map88 = std::unordered_map<Key16_88, DirEntry88, Key16Hash88, Key16Eq88>;
template <> void Map88::_Mybase::_Rehash_for_1();
template <> Map88::_Nodeptr Map88::_Mybase::_Insert_new_node_before(const size_t, const Map88::_Nodeptr, const Map88::_Nodeptr) noexcept;
template DirEntry88 &Map88::operator[](const Key16_88 &);
#endif

#if FAM == 89
// (lane 261213zm) std::unordered_map<Key16, DirFileEntry, Key16Hash, Key16Eq>::insert(const pair<Key16Sub, DirEntry>&)
// (0x99e1b0, 269 B), /O2 /GS- /D_HAS_EXCEPTIONS=0 (node allocated before _Find_last due to convertible key pair).
struct Key16_89 {
    uint32_t w[4];
};
struct Key16Sub89 : Key16_89 {};
struct Key16Hash89 {
    size_t operator()(const Key16_89 &k) const noexcept { return k.w[2]; }
};
struct Key16Eq89 {
    bool operator()(const Key16_89 &a, const Key16_89 &b) const noexcept { return std::memcmp(&a, &b, 16) == 0; }
};
struct DirEntry89 {
    alignas(4) char bytes[0x28];
    DirEntry89(const DirEntry89 &);
    ~DirEntry89();
};
using Map89 = std::unordered_map<Key16_89, DirEntry89, Key16Hash89, Key16Eq89>;
template <> void Map89::_Mybase::_Rehash_for_1();
template <> Map89::_Nodeptr Map89::_Mybase::_Insert_new_node_before(const size_t, const Map89::_Nodeptr, const Map89::_Nodeptr) noexcept;
std::pair<Map89::iterator, bool> Insert89(Map89 &m, const std::pair<Key16Sub89, DirEntry89> &p) { return m.insert(p); }
#endif

#if FAM == 90
// (lane 261213zm) std::sort over std::pair<Target*, uint32_t> ordered by ptr->key (+8):
// _Sort_unchecked (0x9a5e20, 622 B) and _Partition_by_median_guess_unchecked (0x9a45c0, 614 B), /EHsc /O2 /GS-.
struct Target90 {
    uint32_t head[2];
    uint32_t key;
};
using Pair8_90 = std::pair<Target90 *, uint32_t>;
struct Pair8Less90 {
    bool operator()(const Pair8_90 &a, const Pair8_90 &b) const { return a.first->key < b.first->key; }
};
void Sort90(Pair8_90 *first, Pair8_90 *last) { std::sort(first, last, Pair8Less90{}); }
#endif

#if FAM == 91
// (lane 261213zm) std::_Tree<map<const char*, uint32_t, StrNoCaseLess>>::_Find_lower_bound (0x8135e0, 703 B),
// /EHsc /O2 /GS- /Ob3 (inlining both temporary std::string(const char*) constructions while keeping
// _Allocate_manually_vector_aligned out of line).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct StrNoCaseLess91 {
    bool operator()(const std::string &a, const std::string &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }
};
using Tree91 = std::map<const char *, uint32_t, StrNoCaseLess91>::_Mybase;
template std::_Tree_find_result<Tree91::_Nodeptr> Tree91::_Find_lower_bound<const char *>(const char *const &) const;
#endif

#if FAM == 92
// (lane 261213zm) std::vector<{CountedRef, uint32_t[3]}>::_Emplace_reallocate (0x2eb430, 557 B, prefix 542 B),
// /EHsc /O2 /GS- (CountedRef as a member subobject matches the game's stack layout).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Face92 {
    virtual bool QueryInterface(uint32_t, void **);
    virtual uint32_t AddRef();
    virtual uint32_t Release();
};
struct FacePtr92 {
    Face92 *mFace = nullptr;
    FacePtr92() = default;
    FacePtr92(const FacePtr92 &o) : mFace(o.mFace) { if (mFace) mFace->AddRef(); }
    ~FacePtr92() { if (mFace) mFace->Release(); }
    FacePtr92 &operator=(const FacePtr92 &o);
};
struct Entry16Ref92 {
    FacePtr92 ref;
    uint32_t a, b, c;
};
void PushEntry16Ref92(std::vector<Entry16Ref92> &v, const Entry16Ref92 &x) { v.push_back(x); }
#endif

#if FAM == 93
// (lane 261213zm) std::vector<Entry24>::_Resize_reallocate (0x2ebbb0, 280 B) and resize (0x322e10, 124 B),
// /O2 /D_HAS_EXCEPTIONS=0 (empty user-provided default ctor, _Allocate_manually_vector_aligned and _Copy_memmove out of line).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Entry24_93 {
    uint32_t w[6];
    Entry24_93() {}
};
template <> Entry24_93 *std::_Copy_memmove<Entry24_93 *, Entry24_93 *>(Entry24_93 *, Entry24_93 *, Entry24_93 *);
template void std::vector<Entry24_93>::resize(size_t);
#endif

#if FAM == 94
// (lane 261214i) std::list<std::string>'s _List_node_emplace_op2 constructor (0x236726, 66 B), /EHsc /O1 /GS-,
// with the node allocation (0x2389e4) and the string copy constructor (0x236bb2) out of line.
using Alloc94 = std::allocator<std::_List_node<std::string, void *>>;
template <> void std::_Alloc_construct_ptr<Alloc94>::_Allocate();
template <> std::basic_string<char>::basic_string(const std::basic_string<char> &);
template std::_List_node_emplace_op2<Alloc94>::_List_node_emplace_op2(Alloc94 &, const std::string &);
#endif

#if FAM == 95
// (lane 261214i) vector<uint32_t> over the service's word allocator, _Emplace_reallocate (0x41dbd0, 286 B). The
// allocation (0x1d4b10, GZServiceAllocatorBase::AllocateWords) is kept out of line but defined in this unit, so the
// compiler can share the stack slot of the count it passes, as the game's does.
void *__cdecl RawWords95(size_t bytes);
__declspec(noinline) void *__cdecl AllocateWords95(void *, size_t *count) { return RawWords95(*count * 4); }
template <class T> struct WordAlloc95 {
    using value_type = T;
    WordAlloc95() noexcept {}
    template <class U> WordAlloc95(const WordAlloc95<U> &) noexcept {}
    T *allocate(size_t n) { return static_cast<T *>(AllocateWords95(this, &n)); }
    void deallocate(T *p, size_t n); // declared only: the game's 0x197100
    template <class U, class... A> void construct(U *p, A &&...a) { ::new (static_cast<void *>(p)) U(std::forward<A>(a)...); }
    template <class U> bool operator==(const WordAlloc95<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const WordAlloc95<U> &) const noexcept { return false; }
};
void Push95(std::vector<uint32_t, WordAlloc95<uint32_t>> &v, const uint32_t &x) { v.push_back(x); }
#endif

#if FAM == 96
// (lane 261214i) std::vector<32-byte element>::_Emplace_reallocate (0x14ad00, 370 B), /O2 /D_HAS_EXCEPTIONS=0, with
// the element's copy/move constructors and the uninitialized move out of line.
struct Entry32_96 {
    uint32_t w[8];
    Entry32_96(const Entry32_96 &);
    Entry32_96(Entry32_96 &&) noexcept;
    ~Entry32_96();
};
template <> Entry32_96 *std::_Uninitialized_move(Entry32_96 *const, Entry32_96 *const, Entry32_96 *,
                                                 std::allocator<Entry32_96> &);
template <> template <> void std::_Default_allocator_traits<std::allocator<Entry32_96>>::construct<
    Entry32_96, const Entry32_96 &>(std::allocator<Entry32_96> &, Entry32_96 *const, const Entry32_96 &);
void Push96(std::vector<Entry32_96> &v, const Entry32_96 &x) { v.push_back(x); }
#endif

#if FAM == 97
// (lane 261214q) std::vector<8-byte trivially copyable>::_Emplace_reallocate (0x9a37d0). The allocation helper,
// _Change_array and deallocate stay out of line, as the original calls them.
struct Plain8_97 {
    uint32_t a, b;
};
template <>
void std::allocator<Plain8_97>::deallocate(Plain8_97 *, size_t);
template <>
void std::vector<Plain8_97>::_Change_array(Plain8_97 *, const size_t, const size_t);
template <>
__declspec(noinline) Plain8_97 *std::_Allocate_at_least_helper<std::allocator<Plain8_97>>(
    std::allocator<Plain8_97> &al, size_t &count)
{
    return al.allocate(count);
}
void Push97(std::vector<Plain8_97> &v, const Plain8_97 &x) { v.push_back(x); }
#endif

#if FAM == 98
// (lane 261214q) std::vector<16-byte trivially copyable, ServiceAlloc with a construct member>::_Emplace_reallocate
// (0x1d1370): FAM 28's shape, without an exception frame.
struct Vec16_98 {
    float mX, mY, mZ, mW;
};
template <class T> struct ConstructAlloc98 : ServiceAlloc<T> {
    template <class U> struct rebind {
        using other = ConstructAlloc98<U>;
    };
    ConstructAlloc98() noexcept {}
    template <class U> ConstructAlloc98(const ConstructAlloc98<U> &) noexcept {}
    template <class U, class... Args> void construct(U *at, Args &&...args)
    {
        ::new (static_cast<void *>(at)) U(std::forward<Args>(args)...);
    }
};
template <>
__declspec(noinline) Vec16_98 *std::_Allocate_at_least_helper<ConstructAlloc98<Vec16_98>>(
    ConstructAlloc98<Vec16_98> &al, size_t &count)
{
    return al.allocate(count);
}
void Push98(std::vector<Vec16_98, ConstructAlloc98<Vec16_98>> &v, const Vec16_98 &x) { v.push_back(x); }
#endif

#if FAM == 99
// (lane 261215q) vector<element with a member-by-member inline copy>::push_back: the 28-byte element's push_back
// (0x30b920, its growth 0x3042b0 a call) and the 12-byte element's _Uninitialized_copy (0x333520).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
template <size_t N> struct Words99;
template <> struct Words99<3> {
    uint32_t a, b, c;
    __forceinline Words99(const Words99 &o) : a(o.a), b(o.b), c(o.c) {}
};
template <> struct Words99<7> {
    uint32_t a, b, c, d, e, f, g;
    __forceinline Words99(const Words99 &o) : a(o.a), b(o.b), c(o.c), d(o.d), e(o.e), f(o.f), g(o.g) {}
};
void Push99(std::vector<Words99<3>> &v, const Words99<3> &x) { v.push_back(x); }
void Push99(std::vector<Words99<7>> &v, const Words99<7> &x) { v.push_back(x); }
#endif

#if FAM == 100
// (lane 261215q) vector<0x6c-byte element, copy constructor out of line>::_Emplace_reallocate (0x2c9a10).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Entry6C_100 {
    uint32_t w[0x6c / 4];
    Entry6C_100(const Entry6C_100 &) noexcept;
};
void Push100(std::vector<Entry6C_100> &v, const Entry6C_100 &x) { v.push_back(x); }
#endif

#if FAM == 101
// (lane 261215q) vector<4-byte counted reference>::_Emplace_reallocate, _Uninitialized_copy/_move and _Change_array
// out of line (0xa53cf0, prefix: the catch block follows). _Change_array is defined, not only declared: a declared one
// might throw, and adds a state store.
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Ref101 {
    void *p;
    Ref101(const Ref101 &);
    ~Ref101();
};
template <> Ref101 *std::_Uninitialized_move(Ref101 *const, Ref101 *const, Ref101 *, std::allocator<Ref101> &);
template <> Ref101 *std::_Uninitialized_copy(Ref101 *, Ref101 *, Ref101 *, std::allocator<Ref101> &);
template <> __declspec(noinline) void std::vector<Ref101>::_Change_array(Ref101 *v, const size_t n, const size_t cap)
{
    auto &d = _Mypair._Myval2;
    if (d._Myfirst) {
        _Destroy_range(d._Myfirst, d._Mylast, _Getal());
        _Getal().deallocate(d._Myfirst, static_cast<size_type>(d._Myend - d._Myfirst));
    }
    d._Myfirst = v;
    d._Mylast = v + n;
    d._Myend = v + cap;
}
void Push101(std::vector<Ref101> &v, const Ref101 &x) { v.push_back(x); }
#endif

#if FAM == 102
// (lane 261215q) vector<4-byte handle>::_Emplace_reallocate, everything but the split case's move inlined (0x245cf0).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Handle102 {
    void *p;
    Handle102(const Handle102 &);
    ~Handle102();
};
void Push102(std::vector<Handle102> &v, const Handle102 &x) { v.push_back(x); }
#endif

#if FAM == 103
// (lane 261215q) unordered_map<short, vector>::operator[] (0x80a5d0).
using Map103 = std::unordered_map<short, std::vector<uint32_t>>;
template <> size_t std::_Hash_representation<short>(const short &) noexcept;
template <> void Map103::_Mybase::_Rehash_for_1();
template <> Map103::_Nodeptr Map103::_Mybase::_Insert_new_node_before(const size_t, const Map103::_Nodeptr, const Map103::_Nodeptr) noexcept;
template std::vector<uint32_t> &Map103::operator[](const short &);
#endif

#if FAM == 104
// (lane 261215q) multimap<pair<uint32_t, uint32_t>, uint32_t>::insert (0x207290).
struct Key104 {
    uint32_t a, b;
    __forceinline bool operator<(const Key104 &o) const { return a != o.a ? a < o.a : b < o.b; }
};
using Map104 = std::multimap<Key104, uint32_t>;
void Insert104(Map104 &m, const std::pair<const Key104, uint32_t> &v) { m.insert(v); }
#endif

#if FAM == 111
// (lane 261215q) vector<interface pointer holder, inline AddRef/Release>::_Emplace_reallocate (0x298be0).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Unknown111 {
    virtual void Slot0();
    virtual void Release();
    virtual void AddRef();
};
struct Holder111 {
    Unknown111 *p;
    Holder111(const Holder111 &o) : p(o.p)
    {
        if (p) p->AddRef();
    }
    ~Holder111()
    {
        if (p) p->Release();
    }
};
void Push111(std::vector<Holder111> &v, const Holder111 &x) { v.push_back(x); }
#endif

#if FAM == 112
// (lane 261215q) vector<124-byte element, copy constructor out of line>::reserve's _Reallocate (0x31c1e0);
// _Change_array defined but out of line, as FAM 101's.
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Element112 {
    uint32_t w[124 / 4];
    Element112(const Element112 &);
    ~Element112();
};
template <> __declspec(noinline) void std::vector<Element112>::_Change_array(Element112 *v, const size_t n, const size_t cap)
{
    auto &d = _Mypair._Myval2;
    if (d._Myfirst) {
        _Destroy_range(d._Myfirst, d._Mylast, _Getal());
        _Getal().deallocate(d._Myfirst, static_cast<size_type>(d._Myend - d._Myfirst));
    }
    d._Myfirst = v;
    d._Mylast = v + n;
    d._Myend = v + cap;
}
void Reserve112(std::vector<Element112> &v, size_t n) { v.reserve(n); }
#endif

#if FAM == 113
// (lane 261215q) vector<24-byte, default constructor>::resize, its growth paths out of line (0x412510).
struct Cell113 {
    uint32_t w[6];
    Cell113();
};
template <> template <>
void std::vector<Cell113>::_Resize_reallocate(const size_t, const std::_Value_init_tag &);
template <> Cell113 *std::_Uninitialized_value_construct_n(Cell113 *, size_t, std::allocator<Cell113> &);
template void std::vector<Cell113>::resize(size_t);
#endif

#if FAM == 115
// (lane 261215q) vector<40-byte trivially copyable, service allocator with a construct member>::_Emplace_reallocate
// (0x31c000).
template <class T> struct DeclAlloc115 {
    using value_type = T;
    DeclAlloc115() noexcept {}
    template <class U> DeclAlloc115(const DeclAlloc115<U> &) noexcept {}
    T *allocate(size_t n);
    void deallocate(T *p, size_t n); // declared only: the game's 0x197100 (one body for every T)
    template <class U> bool operator==(const DeclAlloc115<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const DeclAlloc115<U> &) const noexcept { return false; }
};
template <class T> struct BuildAlloc115 : DeclAlloc115<T> {
    template <class U> struct rebind {
        using other = BuildAlloc115<U>;
    };
    BuildAlloc115() noexcept {}
    template <class U> BuildAlloc115(const BuildAlloc115<U> &) noexcept {}
    template <class U, class... A> void construct(U *p, A &&...a) { ::new (static_cast<void *>(p)) U(std::forward<A>(a)...); }
};
struct Item115 {
    double a[5];
};
template <>
__declspec(noinline) Item115 *std::_Allocate_at_least_helper<BuildAlloc115<Item115>>(BuildAlloc115<Item115> &al, size_t &count)
{
    return al.allocate(count);
}
void Push115(std::vector<Item115, BuildAlloc115<Item115>> &v, const Item115 &x) { v.push_back(x); }
#endif
#if FAM == 117 || FAM == 105 // 105: only the range erase, as instantiating both clears changes the inlining
// (lane 261215q) vector<interface reference, service allocator>: _Tidy (0x1e6a40), the clear of an unordered_map
// holding such vectors (0x1e8ce0) and, in FAM 105 and over std::hash, the range erase that clear makes
// (0x50c100). The copy constructor is instantiated
// only so that _Tidy stays a call in clear; it comes close to 0x1d89b0 but spills `this` once less.
template <class T> struct DeclAlloc117 {
    using value_type = T;
    DeclAlloc117() noexcept {}
    template <class U> DeclAlloc117(const DeclAlloc117<U> &) noexcept {}
    T *allocate(size_t n);
    void deallocate(T *p, size_t n); // declared only: the game's 0x197100 (one body for every T)
    template <class U> bool operator==(const DeclAlloc117<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const DeclAlloc117<U> &) const noexcept { return false; }
};
struct Face117 {
    virtual void Slot0();
    virtual void AddRef();
    virtual void Release();
};
struct Ref117 {
    Face117 *p;
    Ref117(const Ref117 &);
    ~Ref117()
    {
        if (p) p->Release();
    }
};
template <>
__declspec(noinline) Ref117 *std::_Allocate_at_least_helper<DeclAlloc117<Ref117>>(DeclAlloc117<Ref117> &al, size_t &count)
{
    return al.allocate(count);
}
using Refs117 = std::vector<Ref117, DeclAlloc117<Ref117>>;
template <> Ref117 *std::_Uninitialized_copy(Ref117 *, Ref117 *, Ref117 *, DeclAlloc117<Ref117> &);
template Refs117::vector(const Refs117 &);
#if FAM == 105
using Map117 = std::unordered_map<uint32_t, Refs117>;
void Clear117(Map117 &m) { m.clear(); }
#else
// Not noexcept, so _Hash::clear has no element-by-element branch.
struct Hasher117 {
    size_t operator()(uint32_t k) const { return k; }
};
using Hash117 = std::_Hash<std::_Umap_traits<uint32_t, Refs117, std::_Uhash_compare<uint32_t, Hasher117, std::equal_to<uint32_t>>,
                                             std::allocator<std::pair<const uint32_t, Refs117>>, false>>;
using Cell117 = std::_List_unchecked_iterator<std::_List_val<std::_List_simple_types<std::pair<const uint32_t, Refs117>>>>;
template <> __declspec(noinline) void std::fill(Cell117 *first, Cell117 *last, const Cell117 &value)
{
    for (; first != last; ++first)
        *first = value;
}
template void Hash117::clear() noexcept;
#endif
#endif

#if FAM == 118
// (lane 261215q) vector<4 bytes, service allocator>::operator=(const vector &): over a pointer holder with
// _Copy_memmove_n out of line (0xce0080), and over plain words with it inlined (0x46f810).
struct Word118 {
    void *p;
};
template <class T> struct DeclAlloc118 {
    using value_type = T;
    DeclAlloc118() noexcept {}
    template <class U> DeclAlloc118(const DeclAlloc118<U> &) noexcept {}
    T *allocate(size_t n);
    void deallocate(T *p, size_t n); // declared only: the game's 0x197100 (one body for every T)
    template <class U> bool operator==(const DeclAlloc118<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const DeclAlloc118<U> &) const noexcept { return false; }
};
template <class T> struct BuildAlloc118 : DeclAlloc118<T> {
    template <class U> struct rebind {
        using other = BuildAlloc118<U>;
    };
    BuildAlloc118() noexcept {}
    template <class U> BuildAlloc118(const BuildAlloc118<U> &) noexcept {}
    template <class U, class... A> void construct(U *p, A &&...a) { ::new (static_cast<void *>(p)) U(std::forward<A>(a)...); }
};
template <>
__declspec(noinline) Word118 *std::_Allocate_at_least_helper<BuildAlloc118<Word118>>(BuildAlloc118<Word118> &al, size_t &count)
{
    return al.allocate(count);
}
template <>
__declspec(noinline) uint32_t *std::_Allocate_at_least_helper<BuildAlloc118<uint32_t>>(BuildAlloc118<uint32_t> &al, size_t &count)
{
    return al.allocate(count);
}
template <> Word118 *std::_Copy_memmove_n<Word118 *, Word118 *>(Word118 *, const size_t, Word118 *);
using Words118 = std::vector<Word118, BuildAlloc118<Word118>>;
void Assign118(Words118 &to, const Words118 &from) { to = from; }
void Assign118(std::vector<uint32_t, BuildAlloc118<uint32_t>> &to, const std::vector<uint32_t, BuildAlloc118<uint32_t>> &from) { to = from; }
#endif

#if FAM == 121
// (lane 261215q) set<short>::insert, the lower bound out of line: over std::allocator (0x5103b0) and over the service
// allocator (0x510470).
template <class T> struct DeclAlloc121 {
    using value_type = T;
    DeclAlloc121() noexcept {}
    template <class U> DeclAlloc121(const DeclAlloc121<U> &) noexcept {}
    T *allocate(size_t n, const void *hint = nullptr);
    void deallocate(T *p, size_t n); // declared only: the game's 0x197100 (one body for every T)
    template <class U> bool operator==(const DeclAlloc121<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const DeclAlloc121<U> &) const noexcept { return false; }
};
using Set121 = std::set<short, std::less<short>, DeclAlloc121<short>>;
using Node121 = std::_Tree_node<short, void *>;
template <> template <> std::_Tree_find_result<Node121 *> Set121::_Mybase::_Find_lower_bound(const short &) const;
void Insert121(Set121 &s, const short &x) { s.insert(x); }
using Plain121 = std::set<short>;
template <> template <> std::_Tree_find_result<Node121 *> Plain121::_Mybase::_Find_lower_bound(const short &) const;
void Insert121(Plain121 &s, const short &x) { s.insert(x); }
#endif

#if FAM == 122
// (lane 261215q) set<{x, y, z}, by z, x, y>::insert, the node allocation out of line (0x3cb120).
template <class T> struct DeclAlloc122 {
    using value_type = T;
    DeclAlloc122() noexcept {}
    template <class U> DeclAlloc122(const DeclAlloc122<U> &) noexcept {}
    T *allocate(size_t n, const void *hint = nullptr);
    void deallocate(T *p, size_t n); // declared only: the game's 0x197100 (one body for every T)
    template <class U> bool operator==(const DeclAlloc122<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const DeclAlloc122<U> &) const noexcept { return false; }
};
struct Point122 {
    float x, y, z;
};
struct PointLess122 {
    __forceinline bool operator()(const Point122 &a, const Point122 &b) const
    {
        if (a.z != b.z) return a.z < b.z;
        if (a.x != b.x) return a.x < b.x;
        return a.y < b.y;
    }
};
void Insert122(std::set<Point122, PointLess122, DeclAlloc122<Point122>> &s, const Point122 &x) { s.insert(x); }
#endif

#if FAM == 123
// (lane 261215q) unordered_map<16-byte key, 8-byte value>'s _Find_last (0x55d5b0), the key's operator== out of line.
struct Key123 {
    uint32_t a, b, c, d;
    bool operator==(const Key123 &o) const;
};
struct Value123 {
    uint32_t a, b;
    Value123() : a(0), b(0) {}
    ~Value123();
};
struct Hash123 {
    __forceinline size_t operator()(const Key123 &k) const { return k.a + k.b + k.c; }
};
using Map123 = std::unordered_map<Key123, Value123, Hash123>;
template <> void Map123::_Mybase::_Forced_rehash(size_t);
void Emplace123(Map123 &m, const Key123 &k) { m.try_emplace(k); }
#endif

#if FAM == 124
// (lane 261215q) /O1: map<16-byte resource key, V> by instance only: _Find_lower_bound (0x1a88df) and
// _Lower_bound_duplicate (0x1a897e).
struct Key124 {
    uint32_t a, b, c, d;
    bool operator<(const Key124 &o) const { return d < o.d; }
};
using Tree124 = std::set<Key124>::_Mybase;
template std::_Tree_find_result<Tree124::_Nodeptr> Tree124::_Find_lower_bound<Key124>(const Key124 &) const;
template bool Tree124::_Lower_bound_duplicate<Key124>(const Tree124::_Nodeptr, const Key124 &) const;
#endif

#if FAM == 125
// (lane 261215q) /O1: pieces over the RZ text: _Tree_temp_node (0x1ba0a7), _Uninitialized_backout_al (0x1ba1b9),
// _Uninitialized_copy (0x1ba75c), vector::reserve's _Reallocate (0x1ba612), the list node (0x1c44f0).
struct Text125 {
    Text125();
    Text125(const Text125 &, size_t = 0, size_t = size_t(-1));
    virtual ~Text125();
    uint32_t mWords[7];
};
struct Entry125 {
    Text125 mText;
    uint32_t mValue;
};
void Reserve125(std::vector<Entry125> &v, size_t n) { v.reserve(n); }
void Push125(std::list<Text125> &l, const Text125 &x) { l.push_back(x); }
Text125 &At125(std::map<uint32_t, Text125> &m, const uint32_t &k) { return m[k]; }
#endif

#if FAM == 126
// (lane 261215q) /O1: allocator<4 bytes>::allocate (0x1ac03b).
template uint32_t *std::allocator<uint32_t>::allocate(size_t);
#endif

#if FAM == 127
// (lane 261215q) /O1: basic_string<char, service allocator>::assign's _Reallocate_for (0x1beaa6).
template <class T> struct DeclAlloc127 {
    using value_type = T;
    DeclAlloc127() noexcept {}
    template <class U> DeclAlloc127(const DeclAlloc127<U> &) noexcept {}
    T *allocate(size_t n, const void *hint = nullptr);
    void deallocate(T *p, size_t n); // declared only: the game's 0x197100 (one body for every T)
    template <class U> bool operator==(const DeclAlloc127<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const DeclAlloc127<U> &) const noexcept { return false; }
};
using Text127 = std::basic_string<char, std::char_traits<char>, DeclAlloc127<char>>;
template Text127 &Text127::assign(const char *, size_t);
#endif

#if FAM == 128
// (lane 261215q) the case-blind const char * map's _Lower_bound_duplicate (0x8138a0), FAM 91's tree.
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
template <> std::string::basic_string(const char *const);
struct StrNoCaseLess128 {
    bool operator()(const std::string &a, const std::string &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }
};
using Tree128 = std::map<const char *, uint32_t, StrNoCaseLess128>::_Mybase;
template bool Tree128::_Lower_bound_duplicate<const char *>(const Tree128::_Nodeptr, const char *const &) const;
#endif

#if FAM == 129
// (lane 261215q) /O1: list<RZ text>::sort's _Inplace_merge (0x1c468e).
struct Text129 {
    virtual ~Text129();
    std::string mText;
    bool operator<(const Text129 &o) const { return mText.compare(o.mText) < 0; }
};
void Sort129(std::list<Text129> &l) { l.sort(); }
#endif

#if FAM == 131
// (lane 261216g) the memset behind fill / fill_n over bytes (0x17bd90: pointer, byte value, count).
template void std::_Fill_memset<char *, char>(char *, const char, const size_t);
#endif

#if FAM == 132
// (lane 261216g) vector of 8-byte trivially copyable points with an empty user-provided constructor: resize (0x2b57f0)
// and its reallocation (0x299660, which the game calls its _Change_array and _Copy_memmove out of line).
struct Pt8 {
    Pt8() {}
    float x, y;
};
#if V == 0
template class std::vector<Pt8>;
#elif V == 1
template void std::vector<Pt8>::_Resize_reallocate<std::_Value_init_tag>(size_t, const std::_Value_init_tag &);
template void std::vector<Pt8>::resize(size_t);
#else
void Resize132(std::vector<Pt8> &v, size_t n) { v.resize(n); }
void Push132(std::vector<Pt8> &v, const Pt8 &p) { v.push_back(p); }
void Copy132(std::vector<Pt8> &v, const std::vector<Pt8> &w) { v = w; }
#endif
#endif

#if FAM == 133
// (lane 261216g) FAM 132's shape over 12-byte points (0x299710, the 12-byte vector's reallocation; FAM 13 alone did not).
struct Pt12 {
    Pt12() {}
    float x, y, z;
};
void Resize133(std::vector<Pt12> &v, size_t n) { v.resize(n); }
void Push133(std::vector<Pt12> &v, const Pt12 &p) { v.push_back(p); }
void Copy133(std::vector<Pt12> &v, const std::vector<Pt12> &w) { v = w; }
#endif

#if FAM == 134
// (lane 261216g) range destroy over vectors of 12-byte points (0x2b3670): each element's _Tidy inlined in the loop.
struct Pt12b {
    Pt12b() {}
    float x, y, z;
};
void Destroy134(std::vector<Pt12b> *first, std::vector<Pt12b> *last) {
    std::allocator<std::vector<Pt12b>> a;
    std::_Destroy_range(first, last, a);
}
void Dtor134(std::vector<std::vector<Pt12b>> &v) { v.~vector(); }
void Clear134(std::vector<std::vector<Pt12b>> &v) { v.clear(); }
#endif

#if FAM == 135
// (lane 261216ze) /EHsc /O2 /GS-: std::sort over 16-byte resource keys: _Partition_by_median_guess_unchecked (0x1d1840)
// and _Sort_unchecked (0x1d1ca0).
struct Key16 {
    uint32_t type;
    uint32_t group;
    uint32_t instance;
    uint32_t resource;
    bool operator<(const Key16 &o) const {
        if (type != o.type) return type < o.type;
        if (group != o.group) return group < o.group;
        if (resource != o.resource) return resource < o.resource;
        return instance < o.instance;
    }
};
void SortKeys135(Key16 *first, Key16 *last) { std::sort(first, last); }
#endif

#if FAM == 136
// (lane 261216ze) /EHsc /O2 /GS-: std::map<char, std::vector<uint32_t>>::operator[] (0x1eb050).
template class std::map<char, std::vector<uint32_t>>;
#endif

#if FAM == 137
// (lane 261216ze) /EHsc /O1 /GS-: std::vector<16-byte, ServiceAlloc>::_Tidy() (0x22ea36, 0x685ec2).
struct AllocService {
    virtual void Slot0();
    virtual void Slot1();
    virtual void Slot2();
    virtual void *Allocate(size_t size);
    virtual void Free(void *mem);
};
AllocService *__cdecl GetService();
template <class T> struct ServiceAlloc {
    using value_type = T;
    ServiceAlloc() noexcept {}
    template <class U> ServiceAlloc(const ServiceAlloc<U> &) noexcept {}
    T *allocate(size_t n) {
        static AllocService *const service = GetService();
        return static_cast<T *>(service->Allocate(n * sizeof(T)));
    }
    void deallocate(T *p, size_t n);
    template <class U> bool operator==(const ServiceAlloc<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const ServiceAlloc<U> &) const noexcept { return false; }
};
struct B16 { uint32_t w[4]; };
using VS16 = std::vector<B16, ServiceAlloc<B16>>;
template class std::vector<B16, ServiceAlloc<B16>>;
template void VS16::_Insert_counted_range<const B16 *>(VS16::const_iterator, const B16 *, const VS16::size_type);
template void VS16::_Insert_counted_range<B16 *>(VS16::const_iterator, B16 *, const VS16::size_type);
#endif

#if FAM == 138
// (lane 261216ze) /EHsc /O1 /GS-: std::_Uninitialized_move for a 16-byte struct (0x79867f).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Entry16_40 {
    uint32_t a, b, c;
    uint8_t d;
    Entry16_40(const Entry16_40 &o) noexcept : a(o.a), b(o.b), c(o.c), d(o.d) {}
};
void PushEntry138(std::vector<Entry16_40> &v, const Entry16_40 &x) { v.push_back(x); }
void ResEntry138(std::vector<Entry16_40> &v, size_t n) { v.reserve(n); }
#endif

#if FAM == 139
// (lane 261216zj) /EHsc /O2 /GS-: std::_Allocate_at_least_helper<ServiceAlloc<B12>> (0x194dc0).
struct AllocService {
    virtual void Slot0();
    virtual void Slot1();
    virtual void Slot2();
    virtual void *Allocate(size_t size);
    virtual void Free(void *mem);
};
AllocService *__cdecl GetService();
template <class T> struct ServiceAlloc {
    using value_type = T;
    ServiceAlloc() noexcept {}
    template <class U> ServiceAlloc(const ServiceAlloc<U> &) noexcept {}
    T *allocate(size_t n) {
        static AllocService *const service = GetService();
        return static_cast<T *>(service->Allocate(n * sizeof(T)));
    }
    void deallocate(T *p, size_t n);
    template <class U> bool operator==(const ServiceAlloc<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const ServiceAlloc<U> &) const noexcept { return false; }
};
struct B12 { uint32_t w[3]; };
using VB12 = std::vector<B12, ServiceAlloc<B12>>;
__declspec(noinline) void PushB12_139(VB12 &v, const B12 &x) { v.push_back(x); }
#endif

#if FAM == 140
// (lane 261216zj) /EHsc /O2 /Ob1 /GS- (0x314ec0) and /O2 /D_HAS_EXCEPTIONS=0 (0x9b3cf0):
// std::_Hash<std::_Umap_traits<uint32_t, uint32_t, ..., true>>::emplace<std::pair<const uint32_t, uint32_t>>.
using UMM140 = std::unordered_multimap<uint32_t, uint32_t>;
__declspec(noinline) UMM140::iterator InsertMove140(UMM140 &m, uint32_t k, uint32_t v) { return m.insert({k, v}); }
#endif

#if FAM == 141
// (lane 261217e) /EHsc /O2 /GS-: std::vector<Entry56> (56-byte cLerpLightSet::Entry):
// _Emplace_reallocate (0x3c08e0), _Resize_reallocate (0x3c0ab0), _Uninitialized_copy (0x3c0c80),
// and _Uninitialized_value_construct_n (0x3c0cf0).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct Entry56_141 {
    uint32_t w[14];
    Entry56_141();
    Entry56_141(const Entry56_141 &o);
    ~Entry56_141();
};
void Push141(std::vector<Entry56_141> &v, const Entry56_141 &x) { v.push_back(x); }
void Resize141(std::vector<Entry56_141> &v, size_t n) { v.resize(n); }
void Assign141(std::vector<Entry56_141> &v, const std::vector<Entry56_141> &w) { v = w; }
#endif

#if FAM == 142
// (lane 261217e) /EHsc /O2 /GS-: std::set<WallSeg24, SegmentLess, SegAlloc>::insert (0x3cbab0)
// and range insert(first, last) (0x3cbb80).
struct WallSeg24_142 {
    uint32_t w[6];
};
struct SegmentLess_142 {
    bool operator()(const WallSeg24_142 &a, const WallSeg24_142 &b) const;
};
WallSeg24_142 *__cdecl AllocSegNodes_142(size_t n, void *hint);
template <class T> struct SegAlloc_142 {
    using value_type = T;
    SegAlloc_142() noexcept {}
    template <class U> SegAlloc_142(const SegAlloc_142<U> &) noexcept {}
    T *allocate(size_t n) { return reinterpret_cast<T *>(AllocSegNodes_142(n, nullptr)); }
    void deallocate(T *p, size_t n);
    template <class U> bool operator==(const SegAlloc_142<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const SegAlloc_142<U> &) const noexcept { return false; }
};
using SegSet_142 = std::set<WallSeg24_142, SegmentLess_142, SegAlloc_142<WallSeg24_142>>;
void Emplace142(SegSet_142 &s, const WallSeg24_142 &k) { s.insert(k); }
void InsertRange142(SegSet_142 &s, SegSet_142::const_iterator a, SegSet_142::const_iterator b) { s.insert(a, b); }
#endif

#if FAM == 143
// (lane 261217e) /EHsc /O2: std::_Tree::_Find_lower_bound (0x291210) for FloorTileGroupKey / FloorTileGroupLess.
// FloorTileGroupLess_143::operator() also matches 0x291810 (excluded in db/library-exclusions.jsonl).
struct IRzStr_143 {
    virtual ~IRzStr_143() {}
    virtual void v1() = 0;
    virtual void v2() = 0;
    virtual void v3() = 0;
    virtual void v4() = 0;
    virtual const char *ToChar() const = 0;
};
struct RzStr_143 : public IRzStr_143 {
    std::string s;
    uint32_t m_unk;
    __forceinline RzStr_143(const RzStr_143 &o) : s(o.s), m_unk(0) {}
    ~RzStr_143() override;
    void v1() override;
    void v2() override;
    void v3() override;
    void v4() override;
    const char *ToChar() const override;
};
struct FloorTileGroupKey_143 {
    RzStr_143 a;
    RzStr_143 b;
    uint32_t u[6];
    uint8_t b0, b1, b2, b3;
};
struct FloorTileGroupLess_143 {
    bool operator()(const FloorTileGroupKey_143 &x, const FloorTileGroupKey_143 &y) const {
        int c1 = std::strcmp(x.a.ToChar(), y.a.ToChar());
        int c2 = std::strcmp(x.b.ToChar(), y.b.ToChar());
        if (c1 != 0) return c1 < 0;
        if (c2 != 0) return c2 < 0;
        if (x.u[0] != y.u[0]) return x.u[0] < y.u[0];
        if (x.u[1] != y.u[1]) return x.u[1] < y.u[1];
        if (x.u[2] != y.u[2]) return x.u[2] < y.u[2];
        if (x.u[3] != y.u[3]) return x.u[3] < y.u[3];
        if (static_cast<int32_t>(x.u[4]) != static_cast<int32_t>(y.u[4]))
            return static_cast<int32_t>(x.u[4]) < static_cast<int32_t>(y.u[4]);
        if (static_cast<int32_t>(x.u[5]) != static_cast<int32_t>(y.u[5]))
            return static_cast<int32_t>(x.u[5]) < static_cast<int32_t>(y.u[5]);
        if (x.b0 != y.b0) return x.b0 < y.b0;
        if (x.b1 != y.b1) return x.b1 < y.b1;
        if (x.b3 != y.b3) return x.b3 < y.b3;
        return !x.b2 && y.b2;
    }
};
using FTGSet_143 = std::set<FloorTileGroupKey_143, FloorTileGroupLess_143>;
void Insert143(FTGSet_143 &s, const FloorTileGroupKey_143 &k) { s.insert(k); }
#endif

#if FAM == 144
// (lane 261217e) /EHsc /O2 /GS-: std::map<int, Val8_144>::operator[] (0x81ffb0).
struct Val8_144 {
    Val8_144() : a(0) {}
    uint32_t a;
    uint32_t b;
};
template class std::map<int, Val8_144>;
Val8_144 &Subscript144(std::map<int, Val8_144> &m, const int &k) { return m[k]; }
#endif

#if FAM == 145
// (lane 261217e) /EHsc /O1 /Oi /GS-: std::_Hash::_Forced_rehash (0x238a64) for log string hash table.
struct AllocService_145 {
    virtual void Slot0();
    virtual void Slot1();
    virtual void Slot2();
    virtual void *Allocate(size_t size);
    virtual void Free(void *mem);
};
AllocService_145 *__cdecl GetService_145();
template <class T> struct ServiceAlloc_145 {
    using value_type = T;
    ServiceAlloc_145() noexcept {}
    template <class U> ServiceAlloc_145(const ServiceAlloc_145<U> &) noexcept {}
    T *allocate(size_t n) {
        static AllocService_145 *const service = GetService_145();
        return static_cast<T *>(service->Allocate(n * sizeof(T)));
    }
    void deallocate(T *p, size_t n);
    template <class U> bool operator==(const ServiceAlloc_145<U> &) const noexcept { return true; }
    template <class U> bool operator!=(const ServiceAlloc_145<U> &) const noexcept { return false; }
};
struct LogHash_145 {
    size_t operator()(const std::string &s) const {
        extern size_t __cdecl HashChars_145(const char *);
        return HashChars_145(s.c_str());
    }
};
using LogSet_145 = std::unordered_set<std::string, LogHash_145, std::equal_to<std::string>, ServiceAlloc_145<std::string>>;
void Insert145(LogSet_145 &s, const std::string &k) { s.insert(k); }
#endif

#if FAM == 146
// (lane 261217f) /EHsc /O2 /Ob1 /GS-: std::deque<Blob364_146>::_Growmap (0x303ac0, 343 B).
struct Blob364_146 { uint32_t w[91]; };
template class std::deque<Blob364_146>;
#endif

#if FAM == 147
// (lane 261217f) /EHsc /O2 /Ob1 /GS-: std::vector<Elem28_147>::_Resize_reallocate (0xbe0f30, 252 B).
struct Elem28_147 {
    uint32_t a;
    uint32_t rest[6];
    Elem28_147() noexcept : a(0) {}
};
template class std::vector<Elem28_147>;
void Resize147(std::vector<Elem28_147> &v, size_t n) { v.resize(n); }
#endif

#if FAM == 148
// (lane 261217f) /EHsc /O2 /Ob1 /GS-: std::vector<Elem28_148>::_Resize_reallocate (0xbece30, 244 B).
struct Elem28_148 {
    uint32_t w[7];
    Elem28_148() noexcept {
        w[0] = 0; w[1] = 0; w[2] = 0; w[3] = 0; w[4] = 0; w[5] = 0; w[6] = 0;
    }
};
template class std::vector<Elem28_148>;
void Resize148(std::vector<Elem28_148> &v, size_t n) { v.resize(n); }
void CtorN148(void *p, size_t n) { ::new (p) std::vector<Elem28_148>(n); }
#endif

#if FAM == 149
// (lane 261217f) /EHsc /O2 /GS- /Ob3: std::vector<Elem60_149>::_Emplace_reallocate (0x800760, 551 B) and
// _Uninitialized_move (0x800f60, 192 B); /EHsc /O2 /Ob1 /GS-: _Reallocate_exactly (0x800b40, 193 B).
template <> void *std::_Allocate_manually_vector_aligned<std::_Default_allocate_traits>(const size_t);
struct IStringBase_149 {
    virtual void Slot0() = 0;
};
struct RZStr_149 : public std::string, public IStringBase_149 {
    uint32_t mRefCount;
    RZStr_149() : std::string(), mRefCount(0) {}
    __forceinline RZStr_149(const RZStr_149 &o, uint32_t pos = 0, uint32_t count = 0xFFFFFFFFu)
        : std::string(o, pos, count), IStringBase_149(), mRefCount(0) {}
    ~RZStr_149();
    void Slot0() override;
};
struct Array2D_149 {
    uint32_t w[7];
    Array2D_149(const Array2D_149 &o);
    ~Array2D_149();
};
struct Elem60_149 {
    RZStr_149 name;
    Array2D_149 arr;
};
void Push149(std::vector<Elem60_149> &v, const Elem60_149 &x) { v.push_back(x); }
void Reserve149(std::vector<Elem60_149> &v, size_t n) { v.reserve(n); }
#endif

#if FAM == 150
// (lane 261217f) /EHsc /O2 /GS- /Ob3: std::unordered_map<RZStr_150, uint32_t, ...>::_Try_emplace (0x800d30, 545 B).
struct IStringBase_150 {
    virtual void Slot0() = 0;
    virtual void Slot1() = 0;
    virtual void Slot2() = 0;
    virtual void Slot3() = 0;
    virtual void Slot4() = 0;
    virtual const char *ToChar() const = 0;
};
struct RZStr_150 : public std::string, public IStringBase_150 {
    uint32_t mRefCount;
    RZStr_150() : std::string(), mRefCount(0) {}
    __forceinline RZStr_150(const RZStr_150 &o, uint32_t pos = 0, uint32_t count = 0xFFFFFFFFu)
        : std::string(o, pos, count), IStringBase_150(), mRefCount(0) {}
    ~RZStr_150();
    void Slot0() override;
    void Slot1() override;
    void Slot2() override;
    void Slot3() override;
    void Slot4() override;
    const char *ToChar() const override;
};
size_t __cdecl HashChars_150(const char *s);
struct Hash_150 {
    size_t operator()(const RZStr_150 &s) const { return HashChars_150(s.ToChar()); }
};
struct Eq_150 {
    bool operator()(const RZStr_150 &a, const RZStr_150 &b) const {
        return static_cast<const std::string &>(a) == static_cast<const std::string &>(b);
    }
};
using Map_150 = std::unordered_map<RZStr_150, uint32_t, Hash_150, Eq_150>;
uint32_t &Sub150(Map_150 &m, const RZStr_150 &k) { return m[k]; }
#endif

#if FAM == 151
// (lane 261217f) /EHsc /O2 /GS-: std::_Hash<...>::_Forced_rehash (0x8050a0, 750 B).
struct IStringBase_151 {
    virtual void Slot0() = 0;
    virtual void Slot1() = 0;
    virtual void Slot2() = 0;
    virtual void Slot3() = 0;
    virtual void Slot4() = 0;
    virtual const char *ToChar() const = 0;
};
struct RZStr_151 : public std::string, public IStringBase_151 {
    uint32_t mRefCount;
    RZStr_151() : std::string(), mRefCount(0) {}
    void Slot0() override;
    void Slot1() override;
    void Slot2() override;
    void Slot3() override;
    void Slot4() override;
    const char *ToChar() const override;
};
size_t __cdecl HashChars_151(const char *s);
struct Hash_151 {
    size_t operator()(const RZStr_151 &s) const { return HashChars_151(s.ToChar()); }
};
struct Eq_151 {
    bool operator()(const RZStr_151 &a, const RZStr_151 &b) const {
        return static_cast<const std::string &>(a) == static_cast<const std::string &>(b);
    }
};
using Map_151 = std::unordered_map<RZStr_151, uint32_t, Hash_151, Eq_151>;
template class std::unordered_map<RZStr_151, uint32_t, Hash_151, Eq_151>;
std::pair<Map_151::iterator, bool> Emplace151(Map_151 &m, const RZStr_151 &k) {
    return m.emplace(std::piecewise_construct, std::forward_as_tuple(k), std::forward_as_tuple());
}
uint32_t &Sub151(Map_151 &m, const RZStr_151 &k) { return m[k]; }
#endif
