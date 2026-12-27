/* libjpeg 6a's configuration (CMakeLists.txt, "libjpeg 6a"), which the library asks its user to write (its install.doc): a
 * 32-bit ANSI C compiler. `boolean` stays the library's default, a 4-byte int, as in the game's build: a one-byte boolean, the
 * usual choice on Windows, would move the fields of the compress and decompress objects. */
#define HAVE_PROTOTYPES
#define HAVE_UNSIGNED_CHAR
#define HAVE_UNSIGNED_SHORT
#define HAVE_STDDEF_H
#define HAVE_STDLIB_H
