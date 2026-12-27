# Third-party notices

The MIT licence in [LICENSE](LICENSE) covers only the contributors' own work. The build also uses the libraries below.
None of them is stored in this repository and we ship no prebuilt binaries: CMake (or `tools/thirdparty_build.py`)
downloads each from its publisher or an archive of it, checks it against a pinned SHA-256 (SHA-1 and signature for the
DirectX SDK), and you build it yourself. Each download holds its full licence text. **If you distribute a binary you
built, their licences apply to it**: keep these notices and theirs with it.

## Linked into the engine

| Library | Version | Licence | Copyright |
|---|---|---|---|
| [FreeType](https://freetype.org) | 2.14.3 | FreeType License (FTL), `docs/FTL.TXT` | The FreeType Project |
| [Lua](https://www.lua.org) | 5.0 | MIT, `COPYRIGHT` | 2003 Tecgraf, PUC-Rio |
| [zlib](https://zlib.net) | 1.1.3 | zlib License, `zlib.h` | 1995-1998 Jean-loup Gailly and Mark Adler |
| [libpng](http://www.libpng.org) | 1.0.5 | libpng License, `LICENSE` | 1995-1996 Guy Eric Schalnat, Group 42, Inc.; 1996-1997 Andreas Dilger; 1998-1999 Glenn Randers-Pehrson |
| [libjpeg](https://www.ijg.org) | 6a | Independent JPEG Group License, `README` | 1991-1996 Thomas G. Lane |
| [Expat](https://libexpat.github.io) | 1.2 | MIT, `expat.html` | 1998-2000 Thai Open Source Software Center Ltd |
| [OpenSSL](https://www.openssl.org) | 0.9.7d | OpenSSL License and original SSLeay License, `LICENSE` | 1998-2004 The OpenSSL Project; 1995-1998 Eric Young |
| [minimp3](https://github.com/lieff/minimp3) | pinned commit | CC0 1.0 (public domain), `LICENSE` | lieff |
| [libspeex](https://www.speex.org) | 1.0.3 | BSD 3-Clause (Xiph.Org), `COPYING` | Jean-Marc Valin and the Xiph.Org Foundation |

Some of these are built with small changes, made by the scripts in `cmake/` or by our own source files in place of
theirs; they are not the publishers' original versions.

### Required acknowledgements

- Portions of this software are copyright © 1996-2026 The FreeType Project (www.freetype.org). All rights reserved.
- This software is based in part on the work of the Independent JPEG Group.
- This product includes software developed by the OpenSSL Project for use in the OpenSSL Toolkit
  (http://www.openssl.org/).
- This product includes cryptographic software written by Eric Young (eay@cryptsoft.com).
- This product includes software written by Tim Hudson (tjh@cryptsoft.com).

## Tools only, not in the engine

| Library | Version | Licence | Copyright |
|---|---|---|---|
| [Zydis](https://github.com/zyantific/zydis) | 4.1.0 | MIT | Florian Bernd and contributors |

Zydis is the x86 decoder of the record-and-replay tracer (`record/`).

## Microsoft DirectX 9.0 SDK Update (Summer 2004)

`d3dx9.lib` and `DxErr9.lib`, linked statically, are Microsoft's, under the SDK's own end-user licence agreement.
`tools/thirdparty_build.py --fetch-dxsdk` downloads the SDK installer for you; no part of the SDK, and no binary linked
with it, is distributed here.
