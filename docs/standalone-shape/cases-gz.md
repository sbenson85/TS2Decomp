# Shape cases: the gz framework classes (lanes EF, EL, EN, EO, EQ, ER, EU, EV)

Part of the standalone shape (`docs/standalone-shape.md`: the rules, the recipe and the checklist; read that first).

Worked conversions, one section per class, named by the situation each one shows. Read the section whose situation
matches yours (headings: `tools/py -I tools/docsize.py docs/standalone-shape/cases-gz.md`).

## Property-set factory and serializer delegates (lane EF)

The property-set family (lanes DP, DU, DV, DY) is a web of classes that contain or derive from each other, so the order is by
what creates what and what derives from what: cGZPropertySetFactory (top: creates resources), the binary and XML delegates
(leaves: created by the dispatcher), then the dispatcher, the sets and the resources. Done here: the factory and both
delegates (src/gz/cGZPropertySetResource.h, src/gz/cGZPropertySetSerializer.h, src/gz/cIGZPropertySetSerializer.h).

- **A template-instantiation class keeps its RTTI name** as an explicit specialization: `template <> class
  cGZPropertySetSerializerBinaryT<cKeyStringTraitsT<ibasic_string<char>, 0x4bb0d269, 0x6bb22f38>> : ...` with a `using` alias for
  readable code. matchcheck v7 then resolves a store of our vtable to the original's (0xdd4418). Read the template's integer
  arguments from the mangled name with MSVC's digits (A-P are 0-15: `$0GLLCCPDI@` is 0x6bb22f38, not ...fd8). Members of an
  explicit specialization are defined without `template <>`; the constructor and destructor are named by the template's name
  (`Alias::~cGZPropertySetSerializerBinaryT()`), not the alias.
- **Interfaces with default bodies.** cIGZExpatContentHandler's slots 6-11 are the interface's own `return false` bodies (shared
  by every handler: 0x147480, 0x1474b0, 0x18a7a0, 0x147110): declared virtual with inline bodies in the interface, so every
  implementer's vtable gets them; never hooked, no entries.
- **A secondary base with the destructor and a primary without one** (the factory: cIGZPersistResourceFactory + rz::cRZUnknown,
  as cTSNeighborhoodInfo): the original's deleting destructor 0xc0edaa is reached through the folded thunk 0xc0ed0e (shared with
  other classes of the same layout, e.g. cTSBinInfoFactory): no hook, no entry.
- **A bool argument passed on through a slot** (the factory's Write hands the serializer `binary`): the inlined adapter copy
  left stale upper bytes in the pushed dword (0x6e0000xx) where the original pushes a clean 0 / 1; only the adapters test saw it.
  Pass a `uint32_t` 0 / 1 through `VirtualCall` where the original pushes a dword.
- **A game class derived from ours, built inline**: cTSWantTreeLoader::vf3 0x553210 builds a 0x64-byte class derived from the
  XML delegate (vtables 0xdd4370 / 0xdd438c), storing the base's handler vtable itself. Those objects never carry our vtables;
  the slot adapters serve them (their bodies run on the derived object as on the base). Reported, not converted.
- **Trap vtables on a game-built object with two faces**: copy both of the game's vtables, trap only the forwarded slots of each
  face (handler slots 3-5 with arities 4 / 1 / 2), and leave slots the body calls (QI's AddRef) as the game's.
- **A class built only by our code** (the binary delegate: no constructor function, the dispatcher builds it inline): the
  original side of the tests builds the game's shape by hand (vtable word, fields), as the original's inline code does.
- **Byte matches**: the factory and the XML delegate had none. Lost: the binary delegate's deleting destructor 0x552160 (33 B,
  a v6 MATCH; v6 refuses our vtable store; v7 resolves the vtable by RTTI name but then fails the forwarding tie because the
  adapters' `Self` is the alias name and our vtable's symbol is the template's: a matchcheck fix, alias-aware).
- Left for the next lane: the dispatcher (only ever a base of the resources: no standalone object exists), the two sets
  (many creation sites: appinit, cTSSimDNA, SimAntics, the CAS factories), the resources (they derive from cGZPersistResource
  (ctor 0x9b5fd0 / dtor 0x9b6030 / Release 0x9b6260 still the game's), the set and the dispatcher: all three must be classes
  first), and the uint32 serializers (their slots are still the game's).

## A shared base with game-built subclasses, a partly hook-shaped base (cGZPersistResource and the string property-set resource, lane EL)

Continuing EF: src/gz/cGZPersistResource.*, src/gz/cGZPropertySetResource.h / cGZPropertySetResourceString.cpp, the dispatcher in
src/gz/cGZPropertySetSerializer.*, the set interface in src/gz/cIGZPropertySet.h; tests tests/gz_persist_resource.cpp,
tests/gz_property_set_resource.cpp, tests/gz_property_set_serializer.cpp.

- **A base class whose subclasses are mostly the game's.** cGZPersistResource (0x1c bytes, one face) has ~70 RTTI subclasses
  (every cSGResource, cRZStringResource, cGZBufferResource, ...); only the property-set resources are ours. The game's subclasses
  call the base's constructor 0x9b5fd0 / destructor 0x9b6030 directly and jump to its Release 0x9b6260: those three hooks plus the
  deleting destructor 0x9b6050 are adapters (placement new / qualified destructor / forwarding), so every game subclass now runs our
  base part (its vtable word is ours until the subclass's constructor overwrites it, and again after its destructor). Nothing else
  in a subclass changes; no subclass needed converting. The base's vtable 0xe603ac is referenced only by its own three functions.
- **A hook-shaped class taking over a global name.** The global `cGZPersistResource` was TopCallersA's 8-byte struct holding
  Release only: removed (struct, hook entry, status line, test) and the real class took the name, so its RTTI name and vtable
  symbol are the original's. matchcheck v7 then resolves our vtable store to 0xe603ac: the destructor and the hand-written deleting
  destructor adapter MATCH under v7 (v6: 0.500 / 0.917); Release kept its v6 MATCH.
- **A hook-shaped caller of a converted base.** The uint32 resource stays hook-shaped; its Construct / Destruct call the base's
  adapters through a `__thiscall` cast of the adapter's address (`reinterpret_cast<void(__thiscall *)(void *)>(&Adapters::Destruct)
  (self)`: a `__fastcall (self, void *)` adapter is the same ABI, and calling it as fastcall would load the dummy edx, one more
  instruction): Destruct 0xc2bcb3 and the deleting destructor 0xc2bcf0 kept their MATCH (the call resolves to 0x9b6030's hook).
  Its QI's default is a qualified call `reinterpret_cast<cGZPersistResource *>(this)->cGZPersistResource::QueryInterface()`.
- **A base that stays hook-shaped elsewhere: a real twin under a namespace.** The resource's +0x1c face is the string set, whose
  global name is the hook-shaped struct (lane DP; standalone sets have many creation sites outside the group). `gz::cGZPropertySetString`
  is a real class with the struct's layout (static_asserts on every offset against the struct) whose 15 slots run the struct's
  bodies on `this` (`Hooked()->SetProperty(...)`, a reinterpret_cast); calls those bodies make on `this` through the `ifaces` views
  reach our vtable. Its destructor frees the key text first (a union member, destroyed by hand), then clears the entries, as the
  original's 0x1777e0 / 0x1bed22. When the set takes the shape, the twin becomes the class and the struct goes.
- **Template-argument naming.** The resource is `cGZPropertySetResourceT<cKeyStringTraits, cGZPropertySetString>` (explicit
  specialization; the second argument is the global hook-shaped struct, only its name matters for the mangled name): its RTTI name
  is the original's. Inside it, `cGZPropertySetString` names the *base's* injected class name (the gz twin): spell the struct
  `::cGZPropertySetString`.
- **Same-named slots in three bases**: QueryInterface / AddRef / Release / the destructor override all three faces at once (the
  compiler's thunks are the original's 0x5553ed / 0x5553f5, 0x5522bd / 0x55609d, 0x5520c3 / 0x5520cb; the set face's AddRef /
  Release thunks 0x5522b5 / 0x556095 are folded). No other slot names collide.
- **Tests: vtable words with base vtables after destruction.** Each of the three words maps to 1 (the side's live vtable of that
  face), 2 (what the side's destructor leaves: the original's 0xe603ac / 0xda3dc0 (the set's RTTI base) / 0xdd4270, ours read from
  an object our destructor ran on), or stays raw (`ResWords`). The resource tests destroy through each face's destructor slot in turn
  (the two thunks).
- **The dispatcher has no object of its own** (only a base of the resource): the original side of its tests builds the game's
  shape by hand (vtable 0xdd4270, fields); its non-virtual ReadWith is called directly on ours, its adapters on the game's shape with
  arity-matched traps in slots 3-5.
- **Byte matches**: none lost; gained (v7 only) 0x9b6030 and 0x9b6050. The dispatcher and the string resource had none (EH frames,
  inlined adapters); the template-class adapters cannot get a v7 tie (matchcheck's `member_of` reads `?f@Class@` and does not parse
  a template class's `?f@?$Name@...` symbol, besides EF's alias issue).
- **Left**: the uint32 resource (0x44 bytes) needs the uint32 set and the uint32 dispatcher in the shape (its slots 0-2, Read 0x2425ad,
  Write 0x242899 and its two delegates are still the game's); the sets themselves (standalone creation sites: appinit, cTSSimDNA,
  SimAntics, the CAS factories).

## A service on the rz:: bases, built before the hooks (cGZCOM and cGZCOMLibrary, lane EN)

cGZCOM (startup F1) is the first framework service in the shape on EI's `rz::cRZSystemService`. What was new:

- **Faces.** `class cGZCOM : public cIGZCOM, public rz::cRZThreadSafeObject, public rz::cRZSystemService` gives the game's
  layout: cIGZCOM at +0, the system service's cIGZSystemService at +4 and cRZUnknownMT at +8, the lock pointer at +0x20.
  QueryInterface handles cIGZCOM's id and forwards the rest to `rz::cRZSystemService::QueryInterface`; AddRef and Release
  forward to the base (Release to `RemoveRef`, as the original's tail jump). The +4 face's SetServiceRunning (slot 11) is the
  compiler's thunk into our override.
- **Built before the hooks** (wrong: the hooks go in before the entry point; see the correction at the top of
  docs/subsystems/startup.md). The game constructs the framework, and cGZCOM inside it, before our hooks are in, so the live object
  never gets our vtables: in game every call goes through the game's vtables into the hooked RVAs, i.e. the adapters. The
  constructor and the framework's construct/destruct base (fw_lifecycle) are ours and placement-new our class, so the tests and
  any later build of the object get our vtables. The adapter is the only route in game; GZCOM_Adapters (trap vtables matched to
  each slot's arity) is what checks it. Nothing in the hook shape could tell these apart.
- **Objects we create inside a game-built object.** cGZCOMLibrary values live in cGZCOM's `std::set` (ordered by `operator<`,
  which asks the other library's path through its vtable). AddLibrary inserts our class, so once the hooks are in, the set holds
  libraries with our vtable inside an object with the game's; both work because every slot of both vtables is a body we own or
  a compiler thunk. The path is a hook-shaped `cRZString` in an anonymous union, built and destroyed by hand (its class is not
  in the shape yet).
- **Tests across a clock.** CreateGuid / CreateGuids read `_time64` and the local seconds since the GUID epoch and wait in
  quarter seconds. The tests fake the GetSystemTimeAsFileTime and SleepEx import slots (shared by both sides) and patch both
  0x145774 and our `appbase::SecondsSinceGuidEpoch` with a jump to one fake, so the two sides see the same clock.
- **Void slots in an adapter test.** A trap vtable comparison must not compare eax for void slots (FreeUnusedLibraries,
  RealShutdown, SetServiceRunning, UnloadLibraries, the callback enumeration): the result mode is per case.
- **matchcheck and adapters.** `--brief` compares the hooked RVA with the adapter: for a one-statement adapter that the compiler
  turns into a 5-byte `jmp` to the member (the constructors, FreeUnusedLibraries, UnloadLibraries, RealShutdown) it reports
  "size 5 vs original N" rather than checking the member. Where the member inlines into the adapter (CreateGuid, CreateGuids,
  Release, GetPath) it matches.

## One class per data-driven family, static storage, D2 forwards (the COM directors, lane EO)

src/rz/RZCOMDllDirectorShape.h, RZCOMDllDirector.cpp / .size.cpp, COMDirectors.cpp; tests/com_directors.cpp, tests/static_getters.cpp.
What was new:

- **A family of 41 classes from one table.** The directors differ only in RTTI name, id, constructor steps and a few
  overrides, so they are one template, `rz::cCOMDirectorT<N>` over the index in `comdir::kDirectorSpecs` (the steps stay
  data: `RunSteps(N)` in the constructor). Overrides are explicit specialisations of members the template declares
  (OnStart for 22, the hooks face for TSUI 3/5, Sound 5/6, HitMan 4/6); the template's own forwards exist only so they
  can be specialised. `template class cCOMDirectorT<N>;` for every N emits all vtables in one object.
- **Statics in the game's storage.** Each getter (and GetCOMDirector, the MadCow initialiser) does placement new of our
  class into the game's static under the game's guard and registers our own exit handler (a qualified destructor call).
  Every creation site of the 41 + root is one of these hooked functions (xrefs of the base constructor 0x1adffa and of
  every director vtable), so all 42 carry our vtables. The audio director (three faces) stays hook-shaped.
- **An override still in game code (handoff D2).** Our slot forwards with `OriginalFunction<Fn, rva>()(this, ...)` and the
  getter's status entry lists the RVA in `original_calls` (13 of them). The original runs on our object: the layouts are
  the same and it dispatches through our vtables.
- **A test object with no steps.** `cCOMDirectorT<N>(NoSteps{})` gives a director of class N without running its
  registrations (and without building its sub-directors): the slot tests and the vtable-word learning use it.
- **Vtable codes.** Take/Snap map each class's game vtable and ours (learnt once from objects built on a scratch buffer)
  to one code per class and face; "destroyed" in the exit-handler tests is "its +0 code became the base's".
- **DirectorSlots.** For every class, each slot the game's vtable shares with the base is called on both sides (or must be
  the base's function in ours), and each slot the game overrides must be an override in ours (28 expected).
- **Shared bodies.** 0x18e5f0 / 0x1ab22a (deleting destructors) and 0x1fc520 (id of PathPlan and TSCommon) are folded
  across classes: not hooked, tested through each class's own vtable slot only. TSPersist's slot 6 (0x1d3b30) is a
  5-byte jump to the base's GetClassObject: ours inherits it.
- **Exceptions.** Our derived constructors always unwind the base if a step throws (C++); the originals without
  `kCtorUnwinds` leave it. Only reachable on out-of-memory.
- **Numbers** (184 hooked entries in the group): 43 MATCH under v7 and v6 alike (46 before: the five deleting destructors
  of classes with an out-of-line destructor body are lost because ours inlines the empty derived destructor, and v7 cannot
  tie classes in namespace rz anyway; gained StoreFrameWork 0x1448f7 and the audio id 0x20f022). Bisect switch: the getters,
  GetCOMDirector, the constructors and InitMadCow together.


## Property sets, the uint32 dispatcher and the uint32 resource (lane EQ)

Continues EF and EL: every class of the property-set family that the game builds through a hooked constructor now carries our
vtables.

- **One table, two sets**: `gz::cGZPropertyTable` (non-polymorphic: refcount, sorted entry vector, cursor; 0x14 bytes) holds the
  bodies both sets share (find, set, remove, clear, first / next, value, count). `cGZPropertySetUint32` (an explicit specialization
  `cGZPropertySetT<cKeyUint32Traits>`, so the RTTI-style name matches the original's) and `cGZPropertySetString` (the hook-shaped
  struct and EF's `gz::` twin are gone: one class) are interface vptr + table. `cKeyUint32TraitsT` takes `long` template
  arguments because the mangled IID is negative. The string set's key text vector sits in an anonymous union so its destructor
  can run the original's order (key text, then entries); the RTTI base destructor 0x1bed22 is `DestroyEntries`.
- **Creation sites** (decided per caller): the uint32 set constructor 0x1bec5f and the string set constructor 0x22b157 (moved from
  AppInit's table) are placement-new adapters, so their 14 / 5 game callers and our uint32 resource build our class. Sites that
  inline the base constructor 0x1bec45 and store 0xd9f718 themselves (Prim6D's original, cTSConfigurationManager, 0x1774a0, the
  0xcb1xxx / 0xccdf90 group) stay on game vtables served by the adapters. (cGZPropertyManagerString, which derives from the set,
  is our class since lane PU: src/gz/cGZPropertyManager.h.) Our SimAntics `NewPropertySet` still builds a game-vtable set because its test patches 0xd9f718.
- **The uint32 dispatcher** is a real class (`cGZPropertySetSerializerT<cKeyUint32Traits>`) with Read / ReadWith / Write ours; its
  two delegates (binary 0x236be6, XML 0x241ea6) are still the game's classes, built through `OriginalFunction` constructors.
- **The uint32 resource** derives from cGZPersistResource, the set and the dispatcher (0x44 bytes, faces at +0x1c / +0x34); our
  factory's CreateInstance2 builds it with `new`, its only creation site. Its six adjustor thunks are compiler-made and named in
  PropSetRes_Uint32ConstructDestroy / PropSetRes_QueryInterface.
- **Tests**: as EM's two routes. Sequence tests alternate the route by seed parity; adapter-route traps are matched to each slot's
  arity (Trap1 / Trap2), and tests that end with Release restore the game vtable first (Release's delete goes through slot 13).

## A base class whose live object is a subclass, members the game's subclass overrides (gz::cGZFramework, lane ER)

The framework base (startup F2). The live object is a cCTGFramework built by the game before the hooks; its own slots 41..48 are
item F3. What was new:

- **Slots the subclass owns.** The base's slots 41..46 and 48 are never reached in game (cCTGFramework overrides them); until the
  subclass is in the shape, ours call the original bodies through `OriginalFunction` (listed in `original_calls` of the
  constructor's entry, the file's anchor), so the vtable is complete and the deleting destructor (slot 40) is ours.
- **Two routes in every test, chosen by seed half.** tests/framework.cpp (the hook-shape suite, ported with no lost case) runs each
  seed loop twice: the first half calls the adapters on an object from the original cCTGFramework constructor (the live object's
  case) with trap vtables on both faces (every slot a logging trap of the slot's arity, so a self-call that goes through the
  vtable shows up), the second half calls the pristine slots of our own vtable on an object from our constructor. One `Ops`
  table per route; only the vtable words are left out of the comparisons.
- **A process exit in a difftest.** AbortiveQuit ends in `exit`. The original's call (0x82f6bf) is redirected with a jump and ours
  goes through a static function pointer (`sExit`, default `&exit`); both reach a recorder that logs the code and `longjmp`s back.
  The function is not hooked: from the plugin `exit` would be our CRT's, and the game's atexit list would not run.
- **Static original callees in a template.** `origsyms.py` emits link symbols only for literal `OriginalFunction<Fn, 0xRVA>` uses,
  so a helper templated on the RVA does not link (LNK2019 `OriginalEntry<...>`). Pass a lambda that holds the literal use instead.
- **Secondary-face adapters.** As in lanes ED / EA, the one-statement form keeps the face-to-object null test and lost GetMainHWND
  / SetMainHWND's byte matches; those two use `__assume(self != nullptr)` + reference cast and match under v6 and v7.
- **matchcheck v7 ties and namespaces.** The v7 vtable tie looks our vtable up by its RTTI name: ours is `.?AVcGZFramework@gz@@`,
  the game's `.?AVcGZFramework@@`, so no adapter of a `gz::` (or `rz::`) class is ever tied, and every adapter that compiles to a
  5-byte `jmp` reports "size 5 vs original N". v6 and v7 give the same 13 / 65 here. Comparing the name without the namespace
  (or recording each class's namespace in classes.jsonl) would let the tie work.

## One template per delegate for both key types (the uint32 serializer delegates, lane EU)

Finishes the property-set family: the uint32 dispatcher's binary and XML delegates are our classes, and they share every body
with the string delegates.

- **Traits, not copies**: `cGZPropertySetSerializerTraits<cKeyStringTraits / cKeyUint32Traits>` holds what differs (set and key
  types, magic, original vtables, the XML name cells); `cGZPropertySetSerializerBinaryT<Traits>` and
  `cGZPropertySetSerializerXmlT<Traits>` are the classes, their bodies and adapters in `src/gz/cGZPropertySetSerializerDelegates.h`.
  The key differs only through overloads (`ReadKey` / `WriteKey` / `KeyFromText` / `KeyText` on `GZServiceString *` or
  `uint32_t *`). Explicit instantiations keep each build profile: string in `cGZPropertySetSerializer.cpp` /
  `cGZPropertySetSerializerXml.cpp` (/O2), uint32 in `cGZPropertySetSerializerUint32Delegates.size.cpp` (/O1). RTTI names are the
  template's, as the original's.
- **Read db/ names against the code**: 0x1adad0 is labelled "append" but calls assign 0x144402; the uint32 XML delegate assigns
  key attributes and the root name, as the string one does. Check a helper's callees before giving traits a behaviour flag.
- **Creation sites**: the dispatcher's `new` (Read / ReadWith / Write; the `OriginalFunction` constructors are gone) and the
  constructor hooks 0x236be6 / 0x241ea6 (adapters; the game's own stack-built binary delegates in 0x238159 / 0x2386c5 reach them).
  A hook was refused for WriteText 0x238987 (inside Write's chunk, not a function start): covered through Write.
- **Inline-built string sets** (0x1bec45 + 0xd9f718 at the site): only our SimAntics `NewPropertySet` was ours, and it now builds
  our class; the Prim6D test patches slot 3 of both the game vtable and ours (read from an instance). The game's sites
  (cTSConfigurationManager vf5 / vf15, 0x1774a0, 0xcb1790 / 0xcb18a0 / 0xcb1cf0 / 0xcb1e60 / 0xcb28b0, 0xccdf90) are unowned and
  stay on the slot adapters. cGZPropertyManagerString, derived from the set, is our class (lane PU, src/gz/cGZPropertyManager.h).
- **Status `src` for template bodies**: `tools/origcalls.py` pairs each `OriginalFunction` call with an entry whose `src` is the
  file that contains it, so entries whose body calls an original name the header.

## A system service with the app face, created only by an unconverted subclass (gz::cGZApp, lane EV)

- **Class**: `gz::cGZApp : rz::cRZSystemService, cIGZApp` (0x40 bytes, faces at +0 / +4 / +0x1c), moved out of
  `cTSAppFWShape.h` into `src/gz/cGZApp.{h,size.cpp}`. AddRef / Release are written as overrides calling the base (the game
  folds them into 0x1cc320 / 0xb359c9, so the thunks 0xc5a02e / 0xc5a036 jump into the folded bodies); the name stays a
  hook-shaped cRZString in an anonymous union.
- **Creation**: the subclass cTSAppFW (A2, hook-shaped) is the only creator and stores the game vtables itself, so the hooks on
  the cGZApp members are served by adapters until A2 converts the subclass; the deleting destructor 0xc59fc7 got its own entry.
- **Tests**: Slots goes through all 34 slots of the three faces on both sides (a fake g_Framework; the bare-ret slots 11 / 12
  have no result to compare), Adapters uses game-built objects with the slot under test trapped. Each thunk RVA is named in the
  test that calls it (kThunks in tests/gz_app.cpp).
- **Interface facts in the shared header can be wrong**: cITSAppCommon slots 13-16 return bool (al), which only showed when the
  bodies were ported (a void declaration let a caller's tail call through slot 14 pass unnoticed).

## Many small subclasses on shared bases, built by an owned registration function (the parser's commands, lane 261202c)

The command parser's 36 built-ins and cAliasStubCommand were hand-built objects carrying the game's vtables, with every
slot hooked. The bases came first (gz/CommandBase.h, namespace gzcmd, lane 261128e), then the subclasses as real
classes, built with `new` by the creators that are already ours (cBaseParser::Initialise, cAliasCommand::Execute).

- **The bases' state word is typed**: `cBaseParser *mState`, set by the T base's SetContext from the parser's cState
  face (a static_cast does the -4; null stays null). No raw offsets in any subclass.
- **Slot bodies only the image's vtables reach are dropped and trapped**, on static evidence (xrefs, `tools/callers.py
  --vtable-only`), then `tools/traps.py --sync --write-traps` after rebuilding ts2host. Their byte-match rows lose
  `verify: match` (matchcheck skips unhooked rows), so the difftests and targeted mutants carry them.
- **slotaudit counts what it can see**: a slot is accounted when its RVA is named on, or near, the override line. Classes
  declared through a macro are invisible to it, so declare each class explicitly and keep macros for the bodies only.
- **Tests call our members qualified** (`obj->C::Execute(args)`), and a recorded table word from one of our objects is
  mapped to the game's with `vtpair::ToGame` before comparing.
- **Families that still build in place** keep an interim layout header (gz/CommandLayout.h) whose members run the real
  base's bodies qualified; it goes when the last family is converted.
