# Audio (subsystem notes)

Working notes for the lanes in `src/audio/`: what is ours, what the classes do together, what is left out and why.
Facts only; each header holds its class's layout and slots. RVAs are 1.18.0.187.

## How a sound plays

The sound manager (`cTSAudioSoundManager`) builds one `cTSAudioSoundInstance` per request (class 0x2d8ccccc, from the
audio COM director), gives it the 64-bit id of its definition, an instance id and a place, calls `Init` and `Play`, and
steps it with `Update` until it is done.

- **Definition:** a `cIGZPropertySetUint32` from the resource manager (or `SetDefinition`'s), under a second set of the
  instance's own properties that wins over it. A sound with no definition plays its data directly; one with neither
  posts message 0x4d213401 with the user data.
- **Engine sound:** `cIGZSnd` (`cGZSndEa3d`, class 0x8b0446df, or `cGZSndEa`, class 0xa99b181a, without a place), reached only through its
  interfaces: `cIGZSnd3D`, `cIGZSndEa3d` (extent), `cIGZSndEaEffects` (filters, reverb), `cIGZSndDataSourceHolder`,
  `cIGZSndStreamed`, `cIGZSndCompletionNotification`. Its data is the decoder of the hit list's pick or of the own id.
- **Volume** (0x22fb76): own x definition x category x volume fade x pause fade x game speed, and for 3D the listener
  attenuation, the group's and the level's.
- **Update** (0x231744): the two fades, the distances to the listener's two points, the facing, the filters from the
  manager's curves, the reverb, the start delay, then (while it plays) the place, volume, filters and pitch, and last the
  pauses for being out of range (reason 3) and for the game's speed (reason 4).
- **Groups:** a master holds its children (not counted) and plays at their weighted middle (0x232715). When the master
  goes, `HandOverToFirstChild` (0x2316bb) gives the engine sound and the other children to the first child.
- **Services:** the listener, the ambience system and the resource manager are cached in cells without a reference
  (0x10cc644, 0x10cc650, 0x10cc654; `cTSAudioSoundInstanceServices.h`). No class in the image answers the Esper
  statistics service (0x8d127822).

## Movies and televisions (lanes 261224zw, 261226zw, 261227m)

- **MadCow** (`MAD` files: the logo, the intro, the television channels) is ours and `verified`: the players in
  `gz/cGZMadCowPlayer.h`, EA's MAD pictures and ADPCM sound in `gz/MadCowCodec.h`. Pictures are kept as they are read and
  decoded when they are due, by the sound's clock or, without sound, the player's own.
- A decoder is also the `cIGZSndDataSource` of its own sound track (+4). The sound system calls `Read` on its own thread;
  a player takes the sound system's lock before its own.
- **ORIGINAL-BUG:** a file that is not open, is empty or ends one to three bytes into a chunk's tag is read forever.
- **DirectShow** (any other file) is ours and `verified`: the players in `gz/cGZVideoDecoderDshow.h`, the pins, media types
  and sample grabber's callback in `gz/cGZVideoDecoderDshowGraph.h`. With both players ours, the contract that skipped these
  movies (video-skip) is retired.
  - The filter graph runs without a clock, as fast as it goes. Sample grabbers hand each picture and sound sample over on
    DirectShow's threads; the player keeps up to five pictures and a 256 KB sound ring. A branch (picture or sound) is
    paused by its last filter when enough waits, and run again when little is left. A picture is drawn when it is due by the
    sound's clock or, without sound, the player's own.
  - **ORIGINAL-BUG:** `SetFrameRate` leaves out every other picture instead of those that come too soon (0xc5de3a), and a
    sound sample that finds the ring full is dropped but counted as waiting (0xc5df1b).

## cTSAudioSoundManager: requests (lane 261224l)

Any thread may call the manager. An interface slot does its work at once on the renderer's thread and otherwise posts an
event (`cTSAudioEvent`), which the renderer hands back to `HandleEvent`; both ways end in the same worker
(`cTSAudioSoundManagerRequests.cpp`: the workers, then the `On...` handlers that unpack an event into one).

- **Bookkeeping:** a sound has one reference from the map by instance id (0x40, taken by hand) and one from the list in
  order of making (0x60). `mUpdateSoundsDepth` counts the walks over the list; nothing reads it.
- **Starting** (`StartSound`, 0x220eec): the sound takes the category, the object and what its definition says (looping,
  3D, distances, on the listener's level). It is then dropped, silently to the caller, when its category is silent or
  paused, when the object already has such a sound, or by chance. A sound with a playing twin (same sound id) becomes the
  twin's child if the twin loops or the caller asks for it. Otherwise it needs room: below the performance level's
  counts, in all and per category, or a less important sound to stop.
- **Playing an id that is taken** (`PlayNewSound`, 0x220d0a): the old sound's retrigger policy decides (`RetriggerPolicy`).
- **Stopping** (`StopSound`, 0x221c1e): a master hands over to its first child. A looping or finished sound that is to be
  kept is initialized and started again; anything else is removed.
- **Categories:** effects, voice, ambience, stereo, music, UI, cinematic, television, stitcher. The effects' volume and
  on/off setting also go to UI, television and stitcher, music's to stereo; voice's on/off setting to cinematic.
- **Original bugs kept:** the voice sample rate change uses the effects' percentage; the text of a failed stop is used as a
  format; a kept looping sound that can't be initialized is stopped without end.
- **StartSound and StopSound, and RegistryFor and its registrar, call each other:** one of each pair is hooked so that the
  callers check can decide the other. No live code reaches the originals.

## cTSAudioSoundInstance: what has no row or no hook (lane 261222zq)

Only the factory 0x22fb09 creates instances, so the vtables 0xdab620 / 0xdab78c are ours on every one. Hooked: the
factory, operator new / delete (0x22f2ea, 0x22f357) and the getters other original code calls.

- **STL, never hooked:** `std::bitset<14>::test` 0x232ee8 and `reset` 0x232e57 (slots 57 and 59 are `add ecx, 0xc` and a
  jump to them), `_Set_unchecked` 0x220c69, `_Xran` 0x232e30; the `std::list` helpers 0x141d1c, 0x1ce392, 0x1ce5a4,
  0x1ce31e, 0x1b2cb6, 0x232e72 (`splice`), 0x232e3b (`clear`), 0x232ec3; `_Fill_memset` 0x1b2d1b.
- **Too short to hook, no row:** slot 47 `GetVolume` 0x22fcb0 (4 bytes, folded).
- **Folded with unrelated classes, verified through our vtable, not hooked:** slot 8 0x230b70 and slot 41 0x23013a have
  their rows in `db/status/cTSAudioSoundInstance.jsonl`. The other folded slots (3, 6, 7, 11, 12, 27, 30-36, 71, 79-82, 88)
  have theirs with the classes that got there first.
- **Dead branch:** 0x230db4's way out of the group mode; its one caller, 0x232715, runs only for an instance with children.

Original bugs kept (marked `ORIGINAL-BUG` in the source): 0x2316bb leaves the old master its extent face; 0x232bc5 divides
by a weight sum that can be 0; 0x232231 "opens" the high pass with 65535; 0x232342 compares the sound's own wet level
where it sends the group's.

Two properties of a definition size a streamed sound's buffers (0x8edd153b how many, 0xcef267ba how large), and two keep a sound
alive that would be stopped out of range or at a fast game speed: 0xfffbd55d (also started again when it ends) and
0xeef50068. The float at +0xa0 that the pause log calls "pausevol" is always 0.

## cHitTrackPlayer: the HIT scripts (lane 261223c)

A HIT track is a small byte-code script. The player (`src/gz/cHitTrackPlayer.h`: eight interfaces, their vtables 0xe82330 to
0xe82510, 0xd8 bytes) runs it, holds one engine sound (its channel) and the tracks the script started (its children).

- **Registers:** ten property sets: the player's own, the track's definition, and the definition's parents (at most eight,
  followed by instance id). A read takes the first set that has the property; a write goes to the own set, then to every child
  whose definition does not set the property itself, then `OnRegisterChanged` acts on it (loads a patch, moves the channel...).
  Scripts name registers by number, 0 to 0x59; the table 0x1078628 gives the property of each (`src/gz/HitRegisters.h`).
  Every id below 0x100 is taken for a register number.
- **The interpreter** (0xb33a1b, `cHitTrackPlayerVM.size.cpp`): one instruction a call, an opcode byte (0x01 to 0x61) and its
  operands. `Advance` runs them until the script waits, ends or pauses. Jumps count from the start of the script file
  (`mCodeBase`). A 64-bit id takes two registers (`HighWordRegister`).
- **Waiting:** an instruction that waits for something steps back over itself and tries again 2 ticks later.
- **Fades:** a register moves to a destination at a speed per 1000 ticks. Start fades in and Stop fades out through the same
  registers, so a script's own fade is ended by them.
- **Services:** the HIT manager and the sound manager are cached uncounted in 0x10f51bc and 0x10f51b8, and the player also holds
  its own references. 0x10faec4 counts the players.
- **Containers:** only the source ids take their nodes from the allocator service (`GZServiceAllocator`; 0xb33303 frees through
  0x197100). The children, the call stack and the property sets use operator new.

**Hooks.** Every slot of its own is hooked, through `cHitTrackPlayerAdapters`. The factory 0xb2a39e, 0xb2d56f (slot 16 of
`cHitMan`) and `cHitResourceFactory` (`cHitResource<cHitTrackPlayer>`, `src/audio/cHitResource.h`) make players with our tables,
so no object carries the game's any more and the slot hooks are only a safety net.

Not hooked:

- **Folded with unrelated classes** (slots 3, 4, 6, 14, 17, 21-23, 27 and 33 of the primary face and the constant or empty slots of
  the others; ours are the class's own small bodies, compared through both sides' tables in `HitTrackPlayer_SmallSlots`):
  0x147110, 0x67ef80, 0x377e0, 0x147130, 0x147490, 0x1474a0, 0x1474b0, 0x300a0, 0x18a7a0, 0x147480, 0x144910, 0x6c6b0, 0x1674b0,
  0x20c6f0, 0x1aedba, 0x229b60, 0x6e70ed, 0x3a4f40, 0x1c04e0, 0xb359c9.
- **STL:** `std::set::insert`'s node 0xb33270 and its erase and copy 0xb33303, 0xb33325, 0xb2e91f, 0xb37643, 0xb37674; vector and
  list helpers 0xb314ec, 0xb334d8, 0x1b2cb6, 0x1c64c6, 0x1416fa, 0x1441ac.

Original bugs kept (`ORIGINAL-BUG` in the source). Those a script or a player can meet:

- `And` runs `Greater` (0xb34948), `throw` does not throw (0xb33a47), test-range sets its three flags the wrong way round
  (0xb34544), and "set from target" reads the player's own register (0xb33e9a).
- "Set local target" never writes: the target is looked up as a property set, which no player is (0xb35dcb).
- A script that never waits is reported after 100 instructions but not stopped (0xb36010).
- `Play` passes only the volume on (0xb3648b), `AddSource` never adds (0xb33827), and `QueryHitList` ignores the default list
  (0xb359a2).
- Leaks: the default hit list at a start with a list of its own (0xb36681), the other track of a sequence group (0xb34f42).

Unknown: the members +0x40, +0x44, +0x58, +0x60 and +0x6c, which the class never reads; the registers called `kUnidentified...`;
the names of the instructions no error text names.

## The HIT resources and scripts (lane 261223o)

HIT is the script engine under the sounds: `cHitMan` loads script files, keeps the control groups and plays tracks, which
`cHitResourceFactory` reads from the resource system. The manager and the factory have a section below.

- **Track definitions:** `cHitPropertySetTrackResource` is a `cGZPropertySetUint32` with a key, keyed by the ids of
  `HitTrackProperties.h`. Type 0x0b8d821a is a text line, 0x0b9eb87e the framework's XML. The line is
  `TKDT,version,name,` then a number per field, then `ETKD`; `kTextFields` (the .cpp) holds the fields' order, the version
  each came with and how each is written. A track whose patch is itself is refused (0xb2fcb4), and one without an environment
  model gets the 2D or 3D default by its positional field (0xb2ffee, 0xb3004b).
- **Plain sets:** `cHitPropertySetResource`, types 0xebfee345 (XML) and 0xebfee349 (binary).
- **Script files:** `cHitMan::LoadTrackData` (0xb2df5c) reads a whole file into a `cHitTrackDataBlock`. The track table is
  between the words `ENTP` and `EENT`: pairs of a track id and its offset. The bytes belong to the manager, whose destructor
  frees them (0xb2d025), not to the block.
- **Control groups:** `cHitControlGroup` answers as a `cIGZSnd` that never plays; only its volume, name and id are kept.
  `cHitMan::GetControlGroup` (0xb2d488) makes one for each id asked for.
- **Imported sounds:** `cHitFileNameToResKeyConverter` turns a file name into a key: eight hexadecimal digits that end or begin
  the name are the instance, any other name is hashed; the type comes from the segment's extension map.
- **No row:** slots under 5 bytes (0x242060, 0x377e0, 0x147130) and the count at +0x0c (0x15e520, library code). The folded
  bodies have rows but no hook: other classes share them.

## cHitMan and cHitResourceFactory (lane 261223zf)

- **The manager** (`src/audio/cHitMan.h`, 0x120 bytes, vtables 0xe818e8, 0xe81938 and 0xe81954) is system service 0x1b2ce671. Its
  interface is `cIHitMan` (`src/gz/cIHit.h`, 50 slots). It holds the script files' blocks, newest first, and finds a track by asking
  each; the sound environment models by id; the control groups; the provider of the source parameters; and what tracks share:
  globals, sequence groups, segments and duck priorities.
- **The default sets:** `Init` puts three property sets into the resource cache: the globals, what a track's registers are when
  neither its script nor its definition says (`kTrackDefaults`, from 0x1078790) and the same for a channel (`kChannelDefaults`,
  0x1078948). `cHitResourceFactory` makes the second one the parent of every new track definition.
- **Script files** come by path (`AddTrackFile`) or by resource key; a file name with three numbers of eight hexadecimal digits is a
  key (`ParseResourceKey`).
- **The sound environment models** (`src/audio/cHitSemDefaults.h`) turn a track's registers into its channel's, one for 2D and one
  for 3D sounds. The volume is the caller's times the script's, halved while a track of a higher duck priority plays.
- **The factory** (`src/audio/cHitResourceFactory.h`, vtable 0xe81ca4, COM class 0x5b945038) makes the resource of a record type and
  has it read itself: 0x0b8d821a and 0x0b9eb87e a track definition, 0x7b1acfcd a hit list, 0xa3cd96cf a track player, 0xebfee345 and
  0xebfee349 a plain set. The list and the player become resources through `cHitResource<T>` (`src/audio/cHitResource.h`).
- **Hooks:** only the two class factories (0xb2a343, 0xb2a35c). They make every manager and factory, and those make every object of
  the other classes, so all slots run through our vtables.
- **Original bugs, kept:** ducking does nothing, since `Duck` stores the highest priority under the register's number (0xb2d64d)
  and the models read it under the property's id (0xb37fcc); a script file with a small letter in its path is loaded again each
  time (0xb2de84); `Shutdown` loses the script files' bytes (0xb2e6b2) and the destructor the control groups (0xb2d08b); a
  resource's `Clone` copies the reference count (0xb2ee2c, 0xb2eebc), so the copy is never freed while the first is held; the
  channel's defaults set the smallest distance twice and the largest never (0x1078950).
- **Unused:** +0x21 (slot 8 hands it out, nothing calls it), +0x34, +0x38 and +0xa4 (two maps nothing fills), +0x94 to +0x9f (the
  rest of the generator's type) and +0x11c.
- **No row:** 0x1ba7c2, `std::list::remove`, library code; the folded one-instruction slots other classes share.

## cHitChannel, cHitList, cHitIniFile (lane 261223t)

- **The channel** (`src/gz/cHitChannel.h`, 0x44 bytes, eight interfaces, vtables 0xe82164 to 0xe82304) is the engine sound of a
  track player: a `cIGZSnd` that holds the real one and drives it from registers. `cHitMan` slot 18 (0xb2d42c) makes it. It
  creates the sound on demand, 2D or 3D by the register `kPlayIn3D`, from the class ids of the sound manager. A register that
  is set acts at once (`OnRegisterChanged`): the patch register loads the sound's data, `kParentPatch` puts the property sets
  of the patch and its parents under the channel's own, the others go to the sound's faces (volume, pan, pitch, place, extent,
  filters and levels).
- **The list** (`src/gz/cHitList.h`, 0x20 bytes, vtable 0xe83670) is what `SmartChoose` picks from without repeating itself: a
  chosen sound waits in the history until enough others were chosen. Only `cHitResource<cHitList>` (`src/audio/cHitResource.h`)
  is made of it.
- **The ini file** (`src/gz/cHitIniFile.h`, 0x78 bytes, vtables 0xe816a0 and 0xe816fc) sets the sound system up; the header lists
  the sections. Made by 0x22d308 (from a resource), 0x22d995 (from a path) and the COM class 0x3d802d67 (0xb2a9d2).
- **Statics:** 0x10faec0 counts the lists; 0x10fae60 holds the section of each data source creator between two passes over the
  file. The ini file's key "AllowTextAsKey" is a static string (0x10fae18, pointer 0x10fae58) that ours doesn't use.

- **The property set reader** (`src/gz/cPropertySetUint32XmlReader.h`, 0x38 bytes, vtables 0xe8152c and 0xe81564; lane 261226i)
  is an expat content handler that turns elements into properties: the element's name is the kind (`PropertyUint32String`,
  `PropertyUint32Uint32`, `PropertyUint32Float32`), the CRC24 of its "Name" the key, its "Value" or its text the value. Nothing in
  the image asks for the class (0xaba06ef4) or gives a reader its set.
- **Factories** (lane 261226i): the reader 0xb2a2d5, the channel 0xb2a2f6 and the list 0xb2a32d, with which the HIT manager's COM
  director (`cHitManCOMDirector`) has all of its classes; `cTSAudioEvent` 0x210300 and `cTSAudioSoundPlaylist` 0x23421a do the same
  for `cTSAudioCOMDirector`.

Library code, not hooked and without a row: 0xb376a6 (132 bytes), `std::list<uint64_t>::remove` (it moves the equal nodes to a
list of its own, then frees that), and 0xb3777c (29 bytes), the comparison it calls. `cHitList::Remove` is their only user. The
helpers 0xb2b83e to 0xb2c9f5 of the ini file are all the game's own code.

Folded with unrelated classes, not hooked; ours are the classes' own small bodies, compared through both sides' tables: the
channel's 0x85c074, 0x144910, 0x147480, 0x6c6b0, 0x147110, 0x1474b0, 0x300a0, 0x18a7a0, 0x1474a0, 0x3a4f40, 0x6e70ed, 0x1477b0,
0x142700 and 0x140fe0; the list's 0x148fb0, 0x18a7a0, 0x1474b0 and 0x147a30; the ini file's 0x148fb0.

## Freshness: music that keeps choosing its next sound (lane 261223r)

"Freshness" (the COM director's name for it) plays a score without an end: a grid of sounds from which it keeps starting
a few, chosen at random. `src/audio/cIFresh.h` has the interfaces. The ambience manager (`cTSAudioAmbienceManager`) is the
one user in the image: it asks for class 0x3c1cf59e and loads a score by its resource key.

- **Score** (`cFreshScore`): a text that starts with `version` 5, 6 or 7, then a line of settings and one line for each cell,
  row by row. A cell line has 17 numbers (18 in version 7), the sound's name and the cells it does not start with. A cell
  named `NONE` is an empty place. Any other text gives an empty score without an error.
- **Cell** (`cFreshCell`): a sound and its rules: volume, place, fades, loop length in beats, pitch range, group (one cell
  of a group plays at a time) and chance, from 0 (never) to 20 (always).
- **Player** (`cFreshPlayer`): owns a score and one cell player for each cell. Two sliders, in permille, move a window over
  the grid; only cells in the window start.
  - `Update` runs every 250 ms and plays the beats that have passed. On two beats of the bar (the last, and five before it)
    `PlayBeat` may stop one cell and start one, until the number of voices that the score's settings, the window and the
    intensity ask for is reached.
  - `RateCell` decides who may start; the chance goes through the table 0x1074bb8, divided by the cells in the window,
    against `rand()`.
  - A volume fade has 20 steps on a callback timer. One critical section (0x10fab88) guards all players; a step that finds
    it taken is left out.
- **Cell player** (`cFreshCellPlayer`): owns the sound (`cIGZSnd`), found by the eight hexadecimal digits at the end of the
  cell's name or, without them, by the name. With an external sound system (the ambience system) it sends the calls there
  and has no sound of its own.
- **Placement** (`cFreshPlacementGrid.h`): each start draws one of the 3 x 3 points around the listener that are on, not the
  last one used.
- **Dimension player** (`cFreshDimensionPlayer`): holds several players and starts cells from all their windows itself, at most
  four at a time and one every 2 to 6 seconds, each as likely as its share of all the chances. Nothing in the image asks for its
  class (0xbdda72dd).

**Hooks.** The five factories (0xb0e0e3 cell, 0xb0e0f9 cell player, 0xb0e10f dimension player, 0xb0e133 player, 0xb0e157
score) that `cFreshnessCOMDirector` registers. Every object carries our tables, and all else is in effect through them.
`src/rz/COMDirectorData.cpp` still names the factories by RVA: a standalone program needs our `Create` there.

Not hooked:

- **Folded with unrelated classes**, compared through both sides' tables. Those of 5 bytes and more that no other group had
  entered are in `db/status/cFreshAudio.jsonl`: 0x18a5c0, 0x1dff80, 0x5ccb00, 0x6f6dd0, 0x9784e9.
- **Too short, no row:** 0xb0e616 (4 bytes, `cFreshCell::HasRandomPosition`) and the folded 4-byte getters.
- **STL:** the `std::map` helpers of the dimension player 0xb11ae3, 0xb11b34, 0xb11b85, 0xb11ba8, 0xb11bcb, 0xb11bfe, 0xb11c30,
  0xb11c60, 0xb11ca4, 0xb11cc2, 0xb11ce2, 0xb11d6e, 0xb11e04, 0xb12069 and 0xb120f6, and 0xb12b4a; shared with other code
  0x978a95, 0x2340c1, 0x22207d, 0x978985, 0x97e577, 0x97429c, 0x987aeb. **CRT:** `abs` 0xc4b173.

Original bugs kept (`ORIGINAL-BUG` in the source):

- A cell fades in over its fade-out time (0xb0f4f0).
- With an external sound system a lowered pitch goes up (0xb0f6f8), and a sound without a fade-out stays "playing" (0xb0fa3c).
- The pitch draw is taken as signed, so half of the draws land below the cell's range (0xb0f5b9, 0xb0f6da).
- Only the first of several conflicts on a line is read (0xb0ea48).
- Leaks: a sound that a finished fade-out left (0xb0f365, 0xb0f3b6) and a score that could not be read (0xb107aa).

Not kept (`DEVIATION` in the source): the dimension player counts the scores of its players (0xb123a2), which nobody else
does, so its end deletes each score a second time; ours holds them uncounted. Groups above 31 mark memory past an array on the
stack (0xb11aa9). The players of empty places are asked through null (0xb10346, 0xb10e14). The other four are the pitch table's
end (0xb0f5d7, 0xb0f6e7), the length of a name (0xb0e9d2, 0xb0edb8), two lists that leak (0xb10514, 0xb1052a) and members that
a constructor leaves unset.

Unknown: the members `mUnidentified...`, which are only stored and read back, and the third slider.

## The game's music (lane 261224b)

`cTSAudioMusicManager` (service 0x4bb90be0) and what it owns; every one of these objects is ours (the factory 0x214c96
builds the manager, the manager builds the rest).

- **State** (`cTSAudioMusicManagerState`, one per music mode: neighborhood, Create-a-Sim, live, build, buy): the pieces of
  music that belong to the mode. The *current* state takes what is started, the *playing* state is the one heard; they
  differ only while a lot loads (0x21670f: the neighborhood's music goes on while the live mode's is filled). Changing the
  playing state pauses the old one's music and resumes the new one's.
- **Piece of music** (`cTSAudioMusicPlayingInstance`): a playlist played through one sound instance of the sound manager. For
  the interface (object 0) or placed at an object: a stereo, a TV, a wall speaker. Its fades, distances and priority come from
  the "MusicManager" property set (type 0xebfee33f, group 0x4c1940c5), read again for each piece. When its sound ends, or a
  crossfade's length before that (0x239c38), it restarts with the playlist's next sound. An object's string table 0x94,
  entry 4 ("hipass=<level>") thins its music.
- **Directory** (`cTSAudioMusicDirectory`): one category's tracks, from the game's sound packages and from the player's
  folder of that name (mp3, wav), with which tracks are enabled (the folder's `settings` file). Its hit list is a
  `cTSAudioSoundPlaylist` of the enabled ones.
- **Station**: a name with one or more categories (the "musicCategories" property set and the ini file's stations,
  0x216d55), or one of the player's own (`cTSAudioCustomPlaylistManager`, `customstation.xml`). A type of music names a
  station; 0x215dd5 looks among the game's first and reads the player's again when it is not one of them.
- **Ids**: a track or station is a 64-bit id made of its name: low word CRC24 (as written) with the private-group byte, high
  word CRC32 of the lowercase text (`music::IdOf`).
- **From objects**: a sound event named `stereo_<type>[_<quality>]` starts music at the object; `off`, `volume`, `lopass`,
  `hipass` change what plays; `wall` plays what the nearest stereo in the room, on the level or anywhere plays (0x215f00).

Differences from the original, each marked in the source: 0x215f00 releases the found music without having counted it (the
music dies while the state still lists it); 0x2343b8 leaves the playlist's position on a freed node; 0x238d24, 0x23a84c and
0x23ae14 leave fields unwritten. Kept as it is (`ORIGINAL-BUG`): a first track fades in over the fade-*out* time, since
"trackfadeintime" is read and never used (0x2398d5); every rebuild of the player's stations reports them as listed twice
(0x216a18).

Folded bodies without a hook: the playlist's Init (0x2342a0) and Shutdown (0x23443a) are also slots of the game's
`cTSAudioSoundMultiPlaylist` (0xdabd58), which is not ours yet.

Mutants left out of the lane's list as equivalent (34, each seen to survive): two independent statements in the other order
(fields or property keys of their own; a log line and an assignment; two containers cleared; `*out` and `AddRef`; the
playlist's erase and push of a shuffled id; the user folder's check before its settings are read, which are not there without
it), the null check in `cTSAudioCustomPlaylistManager::AddSounds` (0x23a9c1: 0x23a8f0 always gives a playlist), and the
`Close` in `LoadStations` (0x23ae14) that the file's destructor repeats.

## The audio director: splash music, output mode, cheats (lane 261224zc)

`comdir::AudioDirector` (`src/rz/COMDirectorsAudioMusic.size.cpp`, `src/audio/cTSAudioCheats.*`), when its message 0xeded3807
comes:

- **Output mode** (0x20f60e): "DefaultOutputMode" of the "SoundManager" property set (mono, stereo, 4.0, 5.1; anything else is
  reported and is stereo) goes to the sound renderer between a shutdown and an init.
- **Splash music** (0x20f028): unless the settings turn the music off, each content directory's `Res/Sound/Music/Splash/`, from
  the last to the first, becomes a segment of the group "splash" (xa, wav and mp3 files, keyed by the names' hashes). The sound
  named "splash" is then played by itself (0x20f805), at the settings' "MusicVolume" percent of 0x400: no sound manager is
  there yet. The director keeps the sound (+0x8c, until message 0xca hands it to the sound service) and its key.
- **Cheats**: `aev <event name> [object id]` posts the event an animation's sound key would, for the object, the selected Sim
  or, without either, the listener's place. `eh <...>` sends its arguments to `cTSAudioEventHandler`, which has the
  subcommands. Their help texts are ours (`DEVIATION(prose)`).

## The ambience system: what can be heard around the player (lane 261224a)

`cTSAudioAmbienceSystem` owns a scene and a list of layers. The files of one name start with `cTSAudioAmbience`.

- **Scene:** a grid of partitions (`cTSAudioAmbienceSceneCache`, `...ScenePartition`) that hold nodes: a place, a type and
  flags. On a lot, `AddTileNodes` and `AddObjectNodes` make them for water, rooms, the road and the objects whose
  string table names some; in a neighbourhood `AddNeighborhoodNodes` does for land, water, trees and lots. The names'
  numbers are in the property set "AmbienceSceneNodeConstants".
- **Layer** (`cTSAudioAmbienceLayer`): one ambient sound, from a property set: a score that the ambience manager plays (see
  Freshness), a loop that the sound manager plays, or both. What a layer's own set leaves out comes from "defaultlayer".
- **Primitives:** what volumes, filters and conditions are made of. A *global* one has one value (season, weather, time); a
  *partition* one also one for each partition (how much water is there). "PrimitiveClassIds" gives their class ids, and
  the system makes each once. `cTSAudioAmbiencePrimitiveAggregate` is the product of several, and
  `cTSAudioAmbienceGlobalTuningPrimitive` another's value through a curve.
  - The 32 global ones (`cTSAudioAmbienceGlobalPrimitives.h`, lane 261225zo) ask the game: 1 or 0, but for the time of day,
    the light, the zoom and `...Outside`: the part of the near partitions without a room, where "near" grows with the zoom
    ("InsideAmbienceZoomRadiusCurve" in the property set "AmbienceSystem").
  - The 8 partition ones (`cTSAudioAmbiencePartitionPrimitives.h`) add one point: the average place of the nodes for plants,
    water and the shore, the partition's centre for the others.
- **Pass:** `Update` (0x2256ad) works for a time budget. Every layer visits every partition in earshot and gathers points;
  at the end each layer starts or stops its sounds and sends its new targets as an event. On the sound renderer's thread
  the layer's `Update` moves the values heard towards them.

**Hooks.** The factory 0x22460b and the primitives' 40: `LoadLayers` makes the layers, so all else is in effect through our
tables. 0x23d140 (a layer's `Release`) is folded with an unrelated class: compared through both tables, not hooked.

Original bugs kept: with no layers a pass asks the end of the layer list (0x2256ad); a node name without a ":" is added
twice, as type and as flag (0x223abd). Not kept: a primitive that couldn't be made is
initialised through null (0x23c348); without weather `...NoPrecipitation` reads through null (0x236286).

Unused: a node's word at +0x10, always the constructor's 0.

## cTSAudioResourceManager: where the sounds are (lane 261224a)

- **Maps** (`cTSAudioResourceManagerMaps.size.cpp`): the audio ini files name the packages and directories that hold
  sounds; the header lists their sections. Each segment's keys go into one of three maps (definitions, hit lists, sounds)
  by a 64-bit id.
- **Sounds in memory** (`cTSAudioResourceMemory.h`): a preloaded sound is a buffer; each decoder reads it through a record of
  its own.
- **Decoders** (`cGZSndSegmentDataSources.h`): `CreateDecoder` offers the stream to a source for .xa (Maxis's ADPCM) and one
  for .wav, and keeps the one that opens it.

**Hooks.** The factory 0x22c83b, and the constructors of the two data sources, 0xb22549 and 0xb22c42, which the engine's
`cGZSndSegmentDataSourceCreator` (0xb26999, ours since lane 261225zr) called too. The sources' `QueryInterface` 0xb22ae2 and `Release`
0xb22bf1 are each one body for both classes, and not hooked.

Original bugs kept: a data source stays open after a header it can't read, so a second `Open` answers true (0xb22a35,
0xb22daf); the .wav source looks for a place from the start of the file, not of the samples (0xb22ea5); a value from an ini
file is logged as a format (0x22cd1a). Not kept: a predictor over 3 (0xb226b9) and a format chunk larger than the
members it is read over (0xb22dd1).

## The engine's data sources, caches and creators (lane 261225zr)

What the engine's sound system (`cGZSndSys`) and sound manager (`cGZSndMgr`) make through the COM director. A sound that
nobody has registered is looked for by its 64-bit id:

- **Creators** (`cHitSegmentCreators.h`): `cHitIniFile` gives the sound manager both. The track creator looks in its groups
  for a HIT track with the id (type 0x0b8d821a as text, 0x0b9eb87e as XML) and gives a track player for it. The channel
  creator asks the manager for a data source and gives an engine sound (0x3b1ea5be) that plays it, with the default
  channel's track as its parent.
- **`cGZSndSegmentDataSourceCreator`**: finds the sound's data (type 0x2026960b) in its groups and offers the stream to one
  source after another until one supports it: the registry's 0x6d4df5bf (Speex) and 0x3cec2b47 (MPEG), then .xa, .wav and
  speech.
- **Sources** all have `gzsnd::cIGZSndDataSource` (`gz/cIGZSndFaces.h`). From streams: `cGZSndSegmentDataSourceUTalk`
  ("UTM0", with the codec in `MicroTalkDecoder.h`) and `cHitMp3DecoderDataSource`, which takes a file too. From files:
  `cGZWave` (multimedia library) and `cWaveXA`.
- **`cGZSndPropertyCache`**: named values, global or of one object, that the game and the HIT scripts share. Each object's
  are a property set in the resource manager's cache; the global ones are those of object 0xcc3014ee. Changes to the global
  ones and removals are posted as events.
- **`cGZSndDefaultEventHandler`** does what the sound system's own events say: play, stop or finish a sound, change the
  property cache. **`cGZSndInstanceCache`** keeps lists of numbers by group; no caller of its slots has been found.

**MPEG frames** are decoded by `CMpegBase` (`audio/CMpegBase.h`), the game's third-party library replaced with minimp3 (lane
261226zn; `docs/contracts/mpeg-decoder.md`). `cHitMp3Decoder` is its only user.

**Hooks.** The ten factories only (`cGZSndEventStd`'s with them). The source for speech has none: the creator makes it.

Original bugs kept:
- The creator doesn't rewind the stream between two sources (0xb26999), and the .wav source reads on to its end, so speech
  is never recognized.
- `cGZWave::Lock` compares what it read with what is left after that (0xb280c0), so it never gives any samples.
- Speech: every read begins with a new frame (0xb28ba9), and the read that comes to the end is silence (0xb28c33).
- `cWaveXA`: with two channels the last 8 bytes of a read stay unwritten (0xb28520); a missing file isn't noticed until the
  first read (0xb282af).
- MPEG: 4096 bytes have to follow for a sound to be recognized (0xb38591); a tag after the last frame loses the last samples
  (0xb38c48).

Not kept, because the original hangs, crashes or leaks: removing a value from the property cache never returns (0xb270c5); a
.wav file with too few samples never ends (0xb28435); MPEG from a file goes through a null stream (0xb386fe), and a read
without channels divides by zero (0xb38a8d); data read past the end of a speech stream (0xb29758). The sources' `DEVIATION`
comments have the rest.

## cGZSpeexCodec: compressed speech (lane 261226zu)

`audio/cGZSpeexCodec.h`, class 0x6d4df5bf: an encoder and decoder of speech (`cIGZSpeexCodec`), and the engine's data
source of a sound in that format (`gzsnd::cIGZSndDataSource`, +4). The header has the stream's format. Speex itself is the
released libspeex 1.0.3 (BSD), fetched by CMake (`ts2speex`). Only the factory 0xb1681a is hooked; the rest is trapped
behind it.

**How the game's library differs from the released one**, measured with the original's code in the image against ours:
- **Encoder: not at all, as far as the tests see.** The bytes were equal in 300 of 300 runs of `SpeexCodec_Encode` (all three
  modes; quality, complexity, variable and average bit rate, voice detection, silence) and in 100 of 100 sounds of 20 frames
  in each mode. The byte matching in `db/third-party.jsonl` leaves its functions open, but not because they behave differently.
- **Decoder: only its last step.** A mode has one function more, which decodes to 16-bit samples.
  - Narrowband (0xb18567): the released decoder, then a conversion that wraps around.
  - Wideband and ultra-wideband (0xb1b1c9): the two bands are put together in 16-bit integers with the filter in 1.15 fixed
    point, and clamped.
  - The lower band of ultra-wideband (0xb1b109): in floats, but the products are added in another order. With the released
    function there, 698 of 1,280,000 samples differed, by 1 at most.
  - With all three as in our .cpp, all 2,240,000 samples measured (320,000, 640,000 and 1,280,000 by mode) are equal, and so
    are damaged and cut off streams.

Our library is built with /O1 /Oi /Oy /GS-, close to the game's build, so that its float arithmetic rounds alike.

Original bugs kept: a narrowband sample past 16 bits wraps around (0xb176cd); a frame that can't be decoded plays the last one
again (0xb16e23); the format's bytes per second are bits (0xb16ceb). Not kept: a codec deleted or started again in the middle of
a sound leaks its state (0xb16921, 0xb16aa8); a header with too small a frame lets the library write past the buffer (0xb16a1b);
an encoder and a decoder in one codec free their shared bits twice (0xb16a5f, 0xb16b2a). Nothing in the game makes both.

## Sound events and their modifiers (lane 261225n)

An event (`cITSAudioEvent`, `audio/cTSAudioSoundEvents.h`) asks for a sound by its name, for an object or a place.

- **Manager** (`cTSAudioEventModManager`): receives the events as message 0xcc1533b9. The "events" property set gives, by
  sound name, the names of the modifiers to run ("destfootstep,sourcefootstep"); every event also gets `alias`, and one whose
  name starts with "vox" gets `vox`. The changed event goes to the sound manager.
- **Modifiers** (`cEventModifierBase`, `cEventModifiers.h`, `cEMObjectQualityEffect.h`): most add a suffix to the name: the
  surface walked on, the shoes ("shoetypes" set), the surfaces of an object and of what it is put on, its quality, the
  level of a skill ("stringRanges" set: "0,low,400,high,1000"), the age, gender and voice of a Sim. The quality effect sets
  filter frequencies by two curves, `stitcher` changes the event's id, `alias` replaces the name ("aliases" set). A modifier
  that finds nothing leaves the event alone.
- **Handler** (`cTSAudioEventHandler`): the sound system hands it the events; it starts and stops the sounds. Three names are
  commands: "stopallsounds", "startmusicdipping" and "stopmusicdipping" (the other sounds are lowered meanwhile, by the
  "EventHandler" set). Footsteps are heard at normal speed only.

**Hooks.** Only the two factories, 0x226057 and 0x2136d9; both are registered with the audio COM director. The modifiers have
no factories: the manager's `Init` makes them.

Library code met here, without rows: 0x141136, 0x141455, 0x141caf, 0x14205a, 0x144402, 0x1441c5, 0x1441eb, 0x145ca4, 0x1a952f,
0x1ba265, 0x1bec0e, 0x2220c8, 0x22586c, 0x225aac, 0x225b38, 0x225b4f, 0x225c12, 0x225d33, 0x227312 (strings, vectors and
maps), 0x824624, 0x824632, 0x8248b0, 0x8248d0, 0x84479b, 0x845799 (runtime).

Not kept: a second `Init` without a `Shutdown` loses the modifiers (0x22608f); a log line of the vox modifier for an object that
is a person and then is not (0x2418e6), which cannot be reached.

Footsteps need the normal game speed and an audio performance level above 0 (event 0x2cbf1a2b, the handler's +0x29).

## Bands: sounds stitched together (lane 261225zq)

Players of a band keep time however they come and go. The modifier `stitcher` (above) sends their sounds to
`cTSAudioSoundStitcherManager` as the event 0x6e88fca4 instead of to the sound manager.

- **Manager**: the "StitcherManager" property set names the bands, "Stitchers" = "prefix,count,prefix,count,...": the first four
  letters of its sounds and how many can play (1 to 8). A last band, "band", takes every other sound with 8 players. A message
  0x8ef23da7 (object, index, value) sets a word of a band's object.
- **Stitcher** (`cTSAudioSoundStitcher`): the first sound sets the phrase length and the format of all players, which are
  made then and go when the last one stops. The first player that plays leads.
- **Player** (`cTSAudioSoundStitcherInstance`): to the sound manager one endless sound, of which it is the data source. The
  engine's `Read` opens the next sound that waits (three at most) at every phrase; a phrase without one is silent. Sound names end
  in a variant and a part, "_a_b" (not those of "synth"): all but the leader play the leader's variant. When its sound begins or
  ends to be heard, and when no player was free, the object gets the message 0x8ef23da7 with index 0x19 and value 1.

**The audio's own resources.** `cTSAudioResourceFactory` makes and reads two: the sound playlist (type 0x7b1acfcd: version, count,
ids; version 1 has 32-bit ids, 0x38 has 64-bit) and the sound definition (0x0b9eb87e, a property set).
`cTSAudioResourceFileNameToResKeyConverter` gives the keys of loose files: eight hexadecimal digits at the end or start of the
name, else its hashes. It is a second copy of `cHitFileNameToResKeyConverter`. `cTSAudioSoundMultiPlaylist` plays several
playlists as one. `cTSSoundInfo` finds the name of an object's sound by number (string set 0x4132, or an 'FWAV' record).

**Hooks.** The five factories: 0x22ecd9, 0x2332ee, 0x233ce5, 0x2345c2, 0xc0a1ec, all registered with the audio COM director.

Original bugs kept: a resource stays given out when reading it failed (0x22eb9e); a sample rate in the definition of a band's
sound is never taken, the definition is asked for an interface it does not have (0x243433). Not kept: a playlist record without
its first two words is read past its end (0x243040); the multi playlist reads the end of its list, or a playlist that was
removed, until its next Reset (0x23455d, 0x234605).

Library code met here, without rows: 0x141455, 0x141caf, 0x141d1c, 0x14205a, 0x1a89bc, 0x1a9422, 0x1adad0, 0x1adaef, 0x1b2d1b,
0x1bec0e, 0x213c8e, 0x217d42, 0x217dab, 0x2223ee, 0x2340c1, 0x234773 (strings, vectors and lists), 0x824624, 0x824632, 0x8248b0,
0x8254c0, 0x8287a0 (runtime).

Unknown: what the object does with word 0x19; the stitcher's reference at +0x08, which nothing sets.

## The engine's sound object: cGZSndEa and cGZSndEa3d (lane 261227o)

`src/gz/cGZSndEa.*` and, with a place in the world, `src/gz/cGZSndEa3d.*`: a data source played through the mixer below as a
packet player. The header comments say how the parts work; what is easy to miss:

- **Whole or streamed:** a whole sound is one packet, submitted again when it ends if it loops. For a streamed one, `Update`
  (from the sound system, every 20 ms) keeps up to `mMaxLoaded` packets loaded and up to eight submitted.
- **Threads:** the mixer thread calls back with played frames and returned packets (`FramesPlayed`, `PacketReleased`); the two
  packet lists are under `mPacketLock`, the filters under `mFilterLock`.
- **Shared services:** the sound system and the renderer are had with the first `Init` and let go with the last `Shutdown`.
- **Volume in 3D:** each axis of the listener attenuates on its own and the three are multiplied, so a sound with extent 0
  along an axis loses nothing along it. `ApplyVolume` scales by the result; `Update` works it out again after a move.
- **Original's faults kept** (`ORIGINAL-BUG` in the source): the completion function is not released by the destructor, a
  whole 8-bit sound that loops is converted again each round, 8-bit stereo is not taken apart, a
  sound above or below the listener is panned half as steeply as it should be, and a sound shut down between its
  voice's end and the next `Update` stays an update target. **Mended** (`DEVIATION(ub-fix)`): filter reference counts, a half
  frame at the end of 16-bit stereo, a source with no frame size or taken away, `Init` without services, `Play` without a
  first packet.

## EA iSND mixer: the library the sounds play through (lanes 261226zx, 261227e)

EA's own C library, statically linked and self-contained: `cGZSndEaRenderer` calls it, and it talks to DirectSound. Code:
`src/audio/EaSoundMixer*` (namespace `isnd`), all of it ours: `EaSoundMixer.h` is what the game calls, `EaSoundMixerInternal.h`
declares every other function with its RVA, `EaSoundMixerTypes.h` has the structures, `EaSoundMixerState.h` the variables and
`EaSoundMixerDecoders.h` the decoders. Each `.size.cpp` has one part: `Packets` (players), `Controls` (what the game does to a
sound), `Voices`, `Channels`, `Pan`, `Service` (the thread and DirectSound's buffer), `Mix`, `Nodes` and `Filters` (run and set up),
`Stream` (tempo), `Kernels` (inner loops), `Pcm` / `Xa` / `MicroTalk`, `Effects`, `Heap`, `Device`.

- **State**: 0x10fe580..0x10fff08 and 0x1083280..0x1083a90 of the image, owned statics
  (`standalone/owned_statics/EaSoundMixer.cpp`) behind one accessor per variable (`Voices()`, `CurrentSettings()`, ...). A
  standalone build has no reference to the image left from here.
- **Memory**: one work buffer from the game (200,000 bytes). `Heap` keeps blocks in address order, first fit, 16-byte aligned; its
  table grows down from the buffer's end. All of the below lives in it. Callers hold the lock.
- **Lock**: the mixer thread and the game share one mutex, through the two pointers 0x108328c / 0x1083290.
- **Settings**: `Settings` = device caps + options. The first `GetSettings` opens and closes the device once for each speaker
  layout (`ProbeSoundDevice`). While the library runs, a new voice count, rate or output mode is only noted
  (`Deferred*`), and the next `Initialize` drops the note.
- **Voices** (`Voice`, 0x90 bytes, one for each channel of a sound): the lowest-numbered voice of a sound leads: its id is
  `index | generation << 8`, the others have -1 and point back. `AllocateChannels` takes the longest free voices, then
  less important ones (priority 101 and up is never taken). A nonzero `group` ties sounds: they stop together, and the one marked
  as leader keeps its voice until the others have ended.
- **Service tick** (`ServiceVoices`): vibrato, tremolo, fade and envelope of each voice; level = envelope x volume x fade x
  tremolo, through the volume curve, x master volume.
- **Mixer channels** (`MixChannel`, same number as the voice): a list in which each node pulls from the next: lowpass, highpass, resampler,
  stream (packets at a tempo of their own), decoder. The resampler has four kernels (SSE or not, quality from 50 up or not).
- **The thread** (`MixerThreadMain`, every 10 ms) calls `ServiceDevice`: it mixes from where it stopped up to DirectSound's write
  cursor plus the latency and a margin, the longest gap between two services lately (10 to 200 ms), and
  does nothing when it is past that already. A cursor that stands still for 100 services makes it open the device again.
- **Mixing**: `MixAhead` cuts the frames at the service ticks, `MixOutput` into blocks of 256 (`MixFrames`). A block: each channel's
  list makes its samples into a scratch buffer, which is added to the outputs and buses at the channel's gains; `RunEffects` adds
  the buses' graphs; each output becomes 16-bit. A changed gain is ramped over the first 16 samples (`RampChannel`), an ended
  channel leaves a tail that fades out over 16 more (`FadeOutTail`). A node returns the samples it made: fewer than asked, or -1,
  ends the sound; 0 means its packets haven't come yet.
- **Packets**: `SubmitPacket` puts one buffer for each channel into the player's ring; the decoder of each channel takes them on its own
  (`TakePacket`). The callbacks for a used packet and for frames played are queued and run after the mixing (`DeliverPacketEvents`).
- **Tempo** (`Stream`): the source is cut into blocks; to go faster or slower a block is left out or repeated at the offset a stream
  header's hints name, with a cross-fade over the join. The header comes from the game; without it a sound has its own tempo only.
- **MicroTalk** is the codec of `src/audio/MicroTalkDecoder.h` (0xf1180), linked a second time with float output: the same codebooks and
  reflection table are in both files.
- **Codecs** (`Codec`, EA's numbers): 4 and 0x16 MicroTalk, 8 and 9 signed 16 / 8 bit, 0xa EA-XA, 0x10 and 0x17 Layer 3, which
  this game has no decoders for. Each has three decoders: once, loop, packets.
- **Pan**: a table of 256 gains around the circle for each speaker (`BuildPanTables`), constant power between neighbours. The
  subwoofer only hears voices marked for it.
- **Effect buses**: every voice sends to bus 0, one with flag 4 to all. An effect preset has a graph for some numbers of outputs
  (`EffectPreset`, big-endian; the next lower one is used when there is none) made of ten kinds of node (`EffectNodeType`): bus input,
  one-pole, three FIR filters, resonator, gain, allpass, sum, split. A record's second byte says which speaker hears the node.

**Hooks**: `EaSoundMixerL0`. The original's stubs 0xe7358 and 0xea2c9 jump to hooked functions; 0xe8c45 (empty) and 0xeb210
(returns 0) are too short for a hook, and ours leaves them out. Of the second half only what the game calls is hooked, and 0xe8f5e (the
default unlock jumps to it); the rest is in effect through its callers.

Original bugs kept: `Initialize` maps a settings error twice and drops the status of the start (0xe7699; `IsInitialized` tells);
effects still loaded at the end leave their nodes in the heap (0xeac40);
the latency preset does nothing: `StartDriver` (0xea1d5) adds it, then `OpenSoundDevice` (0xe9c68) sets 30 ms again;
a pitch isn't set for a group when a member has it already (0xe82d1); an effect's copy for another output is played at the gain of the wrong output
(0xea442); mixing no samples adds the 16 (SSE: 4) in front once more, heard after a ramp in a block of 16 (0xed750, 0xed7d0);
the SSE cubic resampler uses t^4 for t^3 (0xef830). Not kept: a device that doesn't open again or whose buffer can't be locked makes the
thread write to null (0xe9e0d); a pitch lag over 216 reads the decoder's fields (0xf07cf);
a stream's own buffer can be 4 bytes short (0xedd31); opening a bus with a full heap writes to null (0xe779d);
a group without a leader reads before the first voice (0xeb551); an unknown codec reads before the decoder tables (0xebfb2).

A bug the game can't reach: `AllocateChannels` (0xeb2a1) may take the voice of a group leader that waits for the others to end, and
`EndChannel` (0xec18b) then uses the first of no nodes. The game's sounds have no group.

Unknown: the fields marked `// UNKNOWN:`; no other caller of the shutdown hooks, timed callbacks or the recorder was found.
