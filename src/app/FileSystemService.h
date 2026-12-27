#pragma once
// The file-system service as the game's other code reaches it (the service 0x2073215d's cIGZFileSystem face).
#include "app/AppServices.h"
#include "game/owned.h"

// The cached face (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(cIGZFileSystem *, 10f51c4);

// 0x9c59d9 (__cdecl): the face, asked of the framework on first use and cached; null without a framework. The cached
// pointer is not counted.
cIGZFileSystem *__cdecl CachedFileSystem();
