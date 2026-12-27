# The animation recorder (row A14)

Scouted by lane 261128b, 2026-11-28. Names are recorded in the shared Ghidra (tentative until a test settles them). The
plan is the end of this page; the summary and the row are in `animation.md`, section 4.

## What it does and who starts it

The game's video capture: the "record a movie" button of the live-mode toolbar. cTSMainToolbar::DoMessage 0x61bc58 makes
the capture window (cTSWinAnimationRecorder, constructor 0x775645, from the call at 0x61ce50; the window has a pause
button, a border frame and a time readout). The window's message face (+252) DoMessage 0x775a3c takes
cIGZMessage2Standard (0x65297976) messages:
- 0xecc08534 starts (StartRecording 0x7764b9) or, when recording, stops (StopRecording 0x77674b(1));
- 0xecc0851b toggles pause when recording (+0x219): Pause 0x776277 when +0x218 is clear, Resume 0x776343 when set;
- 0xed6c1159 with data 0x3b6decd1 (a resize) runs Relayout 0x776a81;
- the 17 ids of the set at word [99] (built by the constructor) call 0x7759de(flag), which stops the recording;
  0x2ccf4bf9's flag comes from the message's slots 0x20/0x24.

StartRecording asks the camera service and the testing-service options, builds a file name, makes the recorder through
the director (GetClassObject(0x8ccef6a6, 0x6ccef68e) into word [0x96]; the factory 0x37b670 is registered by the COM
director table, `src/rz/COMDirectorData.cpp:163`) and calls its Start (slot 3) with (this+0x88 the capture rectangle,
word [0x85] the quality mode, `&fileName.mFull` as a `cRZString *` / `const cIGZString *`). On failure 0x775bf5 shows
the error; on success the recorder goes into the global 0x10dea58 (`g_ActiveAnimationRecorder`), the audio renderer
service `cIGZSndEaRenderer` (0xe99b3207/0x899b182d) gets an audio tap callback (slot 6 / +0x18, callback 0x7764a1, which
forwards `(param2, param4)` to the recorder's `AddAudio` slot 6), the stopwatch restarts and +0x219 is set.
StopRecording(warn) copies the recorder's file name (slot 12) into `mLastMovieFileName`, stops the stopwatch, clears
the audio tap (service slot 7 / +0x1c), warns once (global 0x10dea12 `g_AnimationRecorderSlowWarned`, message
0x6da7796c / 0x45) when the frame rate fell short (recorder slots 10, 11 and Elapsed), then calls Stop (slot 4) and
drops the recorder.

The recorder never ran in the reference runs (17 B of the window did).

## nTSSG::cAnimationRecorder (0x1b0 bytes)

Bases: nTSSG::cIAnimationRecorder (a cIGZUnknown, +0, vtable 0xdbbee8, 15 slots) and cIGZMessageTarget2 (+4, vtable
0xdbbf28, 4 slots). Constructor 0x37adb0 (781 B, from the factory 0x37b670 through operator new(0x1b0)), destructor
0x37b0c0 (727 B), deleting destructor slot 14 0x37b3a0.

| slot | body | name | notes |
|---:|---|---|---|
| 0 | 0x37e320 | QueryInterface | ids 1 and 0x6ccef68e answer +0, 0x452294aa the +4 face; AddRef |
| 1 | 0x146a40 | AddRef | shared_vf (++[+0x10]) |
| 2 | 0x37e620 | Release | at 1 the deleting destructor (slot 14) |
| 3 | 0x37b8d0 | Start(rect, mode, fileName) | 9,188 B, ret 0xc; phases below |
| 4 | 0x37e6b0 | Stop | 449 B: game clock restored, capture texture released, AVI streams and file released, AVIFileExit, readback ReleaseAll (thunk 0x404070) and released, ICSeqCompressFrameEnd, ICClose, ICCompressorFree |
| 5 | 0x37e380 | CaptureFrame | 671 B: frame due by the stopwatch and fps (or the fixed game step), ReadFrame (RGB) or ReadYuv into the aligned buffer, ICSeqCompressFrame when compressing, AVIStreamWrite (key frame flag), status from AviErrorToStatus |
| 6 | 0x37b6e0 | AddAudio(sampleCount, samples) | 416 B: 8/16-bit, mono/stereo packing into the 0x800 B buffer at +0x100, FlushAudio, AVIStreamWrite |
| 7 | 0x37e280 | Pause | stopwatch stopped, game clock restored |
| 8 | 0x37e640 | Resume | stopwatch started, fixed game step set again |
| 9 | 0x1694c0 | FrameIndex ([+0x38]) | shared_vf getter |
| 10 | 0x1674b0 | FramesWritten ([+0x3c]) | shared_vf getter |
| 11 | 0x254bb0 | FramesPerSecond ([+0x68]) | shared_vf getter |
| 12 | 0x158f90 | FileName (this+0x18, a cRZString) | shared_vf address-of |
| 13 | 0x255730 | Status ([+0x6c]) | shared_vf getter: 0 fine, 1 readback failed or device lost, 2 no compressor, 3 other |
| 14 | 0x37b3a0 | deleting destructor | operator delete 0x1b0 |
| +4: 3 | 0x37b5c0 | DoMessage | 0xed6c1159 with data 0x9b6c3e15 and kind 4 (device lost): status = 1 |

The shared_vf getters (slots 1, 9-13) are folded across unrelated classes: implemented as overrides in our vtable, not
hooked. Layout (from the constructor, Start and Stop): +8 the director's texture source, +0xc the capture texture
(class 0xbb892198), +0x10 reference count, +0x14 started, +0x15 AVIFileInit done, +0x16 compressing, +0x18 file name
(cRZString), +0x38 frame index, +0x3c frames written, +0x40 game time, +0x44 fixed game step (0 when real time), +0x48
PAVIFILE, +0x4c video stream, +0x50 audio stream, +0x54 second stream, +0x5c audio position, +0x60 channels (1), +0x64
16-bit, +0x68 fps (10), +0x6c status, +0x70 frame buffer (vector), +0x7c the cImageReadback, +0x84 a list head, +0x90
cRZStopwatch, +0xa8 start time, +0xac and +0xcc cRZStrings (prefix "movie", directory "Movies"), +0xec paused, +0xf0
7500, +0xf4 300, +0xf8 5, +0xfc 1, +0x100 audio buffer (vector of 0x800), +0x10c bytes pending, +0x110 1, +0x114 50,
+0x118/+0x11c capture width and height, +0x154 COMPVARS (0x40 bytes; +0x158 its flags, +0x15c the HIC).

Helpers: AviErrorToStatus 0x37e880 (46 B, pure), FlushAudio 0x37e8b0 (86 B, AVIStreamWrite), EnsureCaptureTexture
0x37b3d0 (496 B, graphics only), the codec setup from the ini 0x37dcc0 (1,464 B), the ini key callback 0x37b880.
0x37ad40 is library code (std::operator+(std::string&&, const char *)): the toolchain's, never reimplemented.

### Start 0x37b8d0, phases (as written in src, lane 261128f)

Its three arguments (rect, mode, file name; ret 0xc) are never read: the file name always comes from the ini.

1. VideoCapture.ini in the directory of app option 0xade2e3ba (CommonImplSlot4), opened as a cRZIniFile; every key is
   read from its config section with GetString.
2. A multisampled device (settings +0x20) with AllowAntialiasing 0 ends with status 4 (Stop).
3. FilenameBase and Folder (the folder under app option directory, '/' appended, separators normalised);
   EnsureDirectory; the first `<dir><base>NNN.avi` (`%0.3ld`) PathExists says is free, at most 999999 tries.
4. PreferredCodec's first 4 bytes (default VP60) into cell 0x1009c54 and the front of the codec list.
5. The options' quality (0-3) and size (0-2) indices through the settings service's property set (default 1 each);
   quality picks the q value and the data rate, size the width/height; key interval 5. The codec settings text is
   GlobalSettings, `<size>Settings`, `<quality>QualitySettings` and `<size><quality>Settings` joined by the list
   delimiter, parsed by ParseCodecSettings 0x37dcc0 (size "W x H", fps, datarate, minq, maxq, vbr, keyinterval, mode,
   reset: outputs and the 0x870-byte VP6 state). fps 0 becomes 1.
6. Audio: AudioCapture (a leading '0' turns it off), then the options' "audio on" bool overrides; NoFillFrames,
   AudioRateDivisor (rounded down to a power of two, clamped 1-4), AudioStereoOutput. The [Codecs] section's values are
   appended by CollectCodec 0x37b880 (ForEachKey's callback; the preferred fcc skipped). Without audio the clock steps
   (int)(1000.0f / fps) ms per frame.
7. No device or not ready: status 1, false (no Stop). The capture size is the chosen one within the back buffer's
   (slot 39, taken without QueryInterface and never released), rounded down to a multiple of 8.
8. AVIFileInit; PathDelete; AVIFileOpenA (OF_CREATE); the video stream with the first fcc of the list that
   AVIFileCreateStreamA takes.
9. The quality read again (unchecked settings: ORIGINAL-BUG); a new cImageReadback, Begin(w, h) (false: return false,
   no Stop), IsMode1 picks YV12 first. Unless quality is 4 (uncompressed) the codec search: ICOpen, ICM_COMPRESS_QUERY
   (YV12 then RGB24), ICGetInfo (VIDCF_CRUNCH with a data rate: ICQUALITY_HIGH and the rate), VP60/VP61 get the parsed
   state through ICM_GETSTATE / ICM_SETSTATE; the stream's fcc is pushed to the list front. No codec: the toolbar's
   message box (slot 82), quality set to 4 and message 0x0dd0342c posted.
10. The compressed format (ICM_COMPRESS_GET_FORMAT, ICM_COMPRESS_FRAMES_INFO, frame size limit, ICSeqCompressFrameStart)
    or the input format; AVIStreamSetFormat; the audio stream (PCM 16-bit, 44100 / divisor, mono or stereo).
11. EnsureCaptureTexture; the device reflector (class 0xad6c43e8) set to this +4; the capture queue's request (the
    texture's surface, the rect, flags 1, 1); the fixed step and the clock override; started.

## nTSSG::cImageReadback (0xf8c bytes): the helper cluster 0x401f00-0x404150

The GPU readback the recorder uses: it renders the captured texture into a lockable render target and copies the pixels
out, either as 24-bit rows (mode 2) or as Y, U, V planes produced by a ps_1_1 shader in three passes (mode 1), converted
back to RGB on the CPU when the caller wants rows. None of it is library code; every body is the class's own (no
imports: graphics through the device interfaces, memcpy/memset are the CRT's). Its three slots (QueryInterface
0x402cb0, AddRef 0x4020e0, Release 0x403e70) were verified by byte match in group ClassesRound3 (lane IC).

**Done (R1, lane 261128b):** all 21 bodies except ReadYuv in `src/sg/cImageReadback.*` (group cImageReadback), tested
by tests/sg_image_readback.cpp: the row helpers and tables against the original directly; ConvertYuvToRgb on an
object the original constructor built; the rest as a fuzzed op sequence over a fake world (director, device, device
state logging every state command, vertex/index arrays, render target with a lockable surface, pixel format, shader
and declaration managers; the fakes are local to the test file, not a shared fixture header yet). **ReadYuv 0x403340
(2,854 B) stays the original's**, called through OriginalFunction from ReadFrame; in the test a CodePatch stands in
for it on both sides. It is the next piece of R1: the ps_1_1 passes that render the Y, Cr and Cb planes into the
target, locked and copied into the caller's planes; its test can reuse the sequence fakes. Padding in state
commands is undetermined in the original (`docs/lane/test/pitfalls.md`).

| RVA | B | name | touches |
|---|---:|---|---|
| 0x401f00 | 11 | AlignUp16 (static) | pure |
| 0x401f10 | 150 | constructor | BuildYuvTables |
| 0x401fb0 | 297 | destructor | ReleaseAll, counted pointers, vectors |
| 0x4020f0 | 609 | ConvertYuvToRgb | pure (tables, Upsample2xRow, AverageRows) |
| 0x402360 | 45 | Begin(w, h) | CreateResources |
| 0x402390 | 442 | CreateResources | director, device, vertex/index arrays, render target, pixel formats |
| 0x402550 | 289 | SetupMode2 | state blocks |
| 0x402680 | 690 | SetupMode1 | device caps, shader programs manager, state blocks |
| 0x402940 | 273 | EnsureVertexDecl(texcoords) | vertex declaration manager |
| 0x402a60 | 321 | BuildYuvTables | pure (BT.601 integer tables) |
| 0x402bb0 | 92 | Upsample2xRow | pure |
| 0x402c10 | 132 | AverageRows | pure |
| 0x402ca0 | 8 | IsMode1 | pure |
| 0x402ce0 | 1,628 | ReadFrame(dst, pitch, texture, rect) | device, state, arrays, render target |
| 0x403340 | 2,854 | ReadYuv(y, yPitch, u, uPitch, v, vPitch, texture, rect) | the same, pixel constants |
| 0x403ea0 | 462 | SetBaseStates(state) | device state |
| 0x404070 | 5 | thunk to ReleaseAll | not a hook point |
| 0x404080 | 87 | ReleaseAll | releases |
| 0x4040e0 | 107 | ReleaseTargets | releases |
| 0x404150 | 186 | IsReady | device, arrays, render target |

## cTSWinAnimationRecorder (ui-windowing, about 5.9 KB)

A cGZWin (+0, vtable 0xdfbb28) with two new faces: +248 (0xdfbde4; slot 3 0x776028 returns this+0x9c) and the message
target +252 (0xdfbdf8, DoMessage 0x775a3c). Own slots against cGZWin: 0 QueryInterface 0x7762b5, 4 Activate 0x776042
(565 B: children found, readout, layout), 5 Teardown 0x7763a2, 85 Hide 0x77602f (cGZWin's hide, then StopRecording(1)),
155 OnMouseDown 0x775f38, 157 OnMouseUp 0x775fa7, 159 OnMouseMove 0x775f5e (the window dragged by its body), 164 OnTick
0x775fc0 (readout update 0x7762f9; hides, so stops, when the recording passes its length limit), 165 OnCommand 0x775e4a
(button 0x80293a3 posts message 0xccf2ce5 while recording, 0x80293a4 stops, 0x4cbde9f4 / 0xad9123ff toggle pause), 170
deleting destructor 0x7759bc (destructor 0x77589b), 173 Show 0x776378 (shown, brought to front, StartRecording).

## Plan (callees first; each lane 5 KB or more)

| lane | bodies | B | fixture | depends on |
|---|---|---:|---|---|
| R1 | cImageReadback whole (20 bodies; moved out of ClassesRound3 into `src/sg/cImageReadback.*`) | 8,688 | graphics fakes: director, device, device state, vertex/index arrays, lockable render target, pixel formats, shader programs and vertex declaration managers (`tests/sg_image_readback_fixture.h`) | nothing |
| R2 (done, 261128c) | cAnimationRecorder: constructor, destructor, QI/Release, slots 4-8 and 14, DoMessage, AviErrorToStatus, FlushAudio, EnsureCaptureTexture, the getters as overrides | 4,700 + getters | VfW import stand-ins (below), the R1 fixture, game-clock service fake | R1 |
| R3 (done, 261128f) | Start 0x37b8d0, the codec setup 0x37dcc0 and the ini callback 0x37b880 | 10,726 | R2's plus cRZIniFile / file-system stand-ins (the ini written to a temp folder, or a fake ini file) | R2 |
| R4 (done, 261129a) | cTSWinAnimationRecorder whole (28 functions: 26 hooked bodies + 2 compiler-emitted QI adjustor thunks) | 5,940 | standalone-shape tests (`tests/ui_win_animation_recorder.cpp`), slots + trap-vtable adapters, fake `cIAnimationRecorder` & UI services | R2 interface (calls go through slots) |

R2 and R3 together are 15.3 KB; split as above if R3's ini fixture is heavy.

**Import-touching bodies.** Stop, CaptureFrame, AddAudio, FlushAudio and Start call AVIFIL32 (AVIFileInit, AVIFileExit,
AVIFileOpenA, AVIFileRelease, AVIFileCreateStreamA, AVIStreamSetFormat, AVIStreamWrite, AVIStreamRelease) and MSVFW32
(ICOpen, ICClose, ICSendMessage, ICGetInfo, ICSeqCompressFrameStart, ICSeqCompressFrame, ICSeqCompressFrameEnd,
ICCompressorFree). Our code calls each through `ImportSlot<decltype(&::Api), slot>()` (game/import_slots.h; the
slot constants are at the top of src/sg/cAnimationRecorder.cpp), which reads the image's import address table slot at
call time. In the harness every import slot is a stop, so the test plants impfx stand-ins in those slots
(`impfx::Imports`, `recfx::AddVfw` in tests/sg_recorder_fixture.h): both sides reach the same handlers, which log their
arguments (handles by name, data by region offset and hash) and draw their results from one script per seed.
AviErrorToStatus 0x37e880 maps 0x8004406e (AVIERR_FILEWRITE) and 0x8004406f (AVIERR_FILEOPEN) to status 2 and any
other failure to 3; CaptureFrame's code for a null ICSeqCompressFrame is 0x80044070 (AVIERR_COMPRESSOR). The scripted
results are S_OK, those three, E_FAIL and 1, and ICSeqCompressFrame returning null.

**R2 done (lane 261128c).** Everything but Start is ours and hooked (15 bodies; the folded getters, slots 1 and 9-13,
are our overrides, not hooked; the +4 face's thunks reach the hooked bodies). Test: `AnimationRecorderSequence`
(tests/sg_animation_recorder.cpp), with the shared fakes in tests/sg_recorder_fixture.h (VfW handlers, the
stopwatch stand-ins, the fake pool and naming). What R3 needs on top: impfx entries for AVIFileInit, AVIFileOpenA,
AVIFileCreateStreamA, AVIStreamSetFormat, ICOpen, ICSendMessage, ICGetInfo and ICSeqCompressFrameStart; the system
service's slot 67 (GetCaptureQueue) and the queue's slot 9 (AddRequest) on the fixture's fakes; the ini and file
stand-ins.

Everything else in the class is pure or graphics-interface code, testable with fakes alone.

**R3 done (lane 261128f).** The whole class is ours: Start, ParseCodecSettings and CollectCodec hooked; the
constructor's vtable no longer carries an original. Start runs as one more operation of `AnimationRecorderSequence`
(over fresh, started, planted and stopped recorders); ParseCodecSettings also alone (`AnimationRecorderParseCodecSettings`,
random setting lists over a random state block). Start's stand-ins (all in tests/sg_animation_recorder.cpp, each named
after the real producer): the app options (0x1d0c00), cRZIniFile construct / GetString / ForEachKey / destruct (a fake
ini: per-key value lists at each parse's edges, or absent), string conversions, PathExists / EnsureDirectory /
PathDelete, the device's slots 33/35/39 and the back buffer's size, the settings service, the readback's Begin and
Release, the reflector, the capture queue, the toolbar / table texts / RZMemory::Malloc / standard message / message
server of the no-codec path, the allocator service cells (0x10c95d4/d8: the original's memcpy reached them), and
`recfx::AddStartVfw` for the AVI / VfW imports. The original side's log must show each of Start's paths five times
(`kPathMarks`).

**R4 done (lane 261129a).** All 28 functions (5,940 B: 26 hooked bodies + 2 compiler-emitted `QueryInterface` adjustor
thunks `0x7762e3` and `0x7762ee`) are verified in standalone shape in `src/ui/cTSWinAnimationRecorder.h`,
`src/ui/cTSWinAnimationRecorder.size.cpp`, `src/hook/tables/cTSWinAnimationRecorder.cpp`, and
`db/status/cTSWinAnimationRecorder.jsonl`, tested by `tests/ui_win_animation_recorder.cpp` (8 `DIFF_TEST`s, 294 cases).
Two original bugs are reproduced and marked `// ORIGINAL-BUG:`: `UpdateReadout` (`0x7769e4..0x7769fa`) passes the
32-byte `cRZString` `mReadoutPrefix` by value to varargs `Sprintf("%s %ld", ...)` instead of `ToChar()`, and `Activate`
(`0x776198`) stores `mPauseButton` without `AddRef` while `Teardown` (`0x7763c3`) zeroes it before its release check.
Note on `cIAnimationRecorder::Start`: `StartRecording` passes `&fileName.mFull` (`cRZString *` / `const cIGZString *`)
as argument 3 (ignored by `cAnimationRecorder::Start`; declared `const char *fileName` in `src/sg/cAnimationRecorder.h`).
