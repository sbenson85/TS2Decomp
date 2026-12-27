#pragma once
// Runtime classes of a function's receiver and arguments (a diagnostic for reverse engineering; tools/argclass.py).
// With TS2HOST_ARGCLASS set to a site list ("<rva> <first byte>" per line, hex), the host puts a breakpoint on each
// listed function start. The first 48 calls of a site are looked at and a call is recorded when its words differ from
// every record of that site so far (16 records a site at most), so a long session costs memory and disk by the
// functions and cases it reaches, not by its length. A record holds what could tell a class: for `ecx`, for
// each of the first kArgs stack words above the return address and for each of the first kFields words of the object
// `ecx` points at, the first word of the object it points to when that word lies in the image (a vtable, if the
// pointer is an object: the tool checks it against db/classes.jsonl), or the word itself when it lies in the image
// (an embedded object's or secondary face's vtable). Nothing is interpreted here.
//
// Mechanism: as first-call coverage (src/hook/coverage.h), but re-armed: the handler restores the byte, sets the trap
// flag, and the single step that follows writes the breakpoint back, until the site has had its calls or its records. Calls of
// other threads between the two exceptions go unrecorded. Sites that start with our jump or whose byte is not the
// expected one are left alone. Not combined with TS2HOST_COVERAGE (both own the first byte): coverage wins.
//
// ts2argclass.txt, beside the host's log (hex without 0x):
//   # ...                                  comments
//   S <rva> armed|ours|mismatch            each site's state at arming
//   H <rva> <from> <thread> e=<w> a=<w>,<w>,... f=<w>,<w>,...
//       one call: <from> the return address (i<rva> in the image, x<address> outside); e = ecx, a = stack words 1..,
//       f = the words of *ecx. Each <w> is "-" (nothing in the image), "p<rva>" (points at an object whose first word
//       is image address <rva>), "v<rva>" (is itself image address <rva>) or "n<decorated name>" (points at an object of
//       our own build: its vtable is outside the image, the name is its RTTI's).
#include <cstdint>

// Call after every hook, trap and control patch is in and before any image code runs. False when off.
// Each record also says where ecx and each stack word point (l=: 's' the thread's stack, 'i' the image, 'o' elsewhere,
// '-' nowhere readable): an object on the stack or in the image with a member's vtable first is likely a structure
// holding that member, not the member's class. Every 15 s the writer thread also reads the image's writable data for
// global cells that hold or point at an object ("G <cell rva> <kind><class>": 'o' a static object starts at the cell,
// 's' the cell points at a static object, 'p' at an object elsewhere; a cell's first four readings are written).
bool StartArgClass(uint8_t *base, uint32_t imageSize, const wchar_t *dir);
