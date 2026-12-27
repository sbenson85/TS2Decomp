#pragma once
// The game's path splitter (the CRT's _splitpath with the game's part limit), used by the exception reporter, the path
// parts (rz/PathFileOps) and cRZFileName.

namespace appbase {

// 0x1c3a97 (__cdecl): the CRT's _splitpath with 255-character limits. Any output may be null. A
// drive is recognised when the second character is ':'; the extension starts at the last '.' after
// the last separator ('\' or '/'). Parts are cut at 255 characters (not 256) and terminated.
void __cdecl SplitPath(const char *path, char *drive, char *dir, char *name, char *ext);

} // namespace appbase
