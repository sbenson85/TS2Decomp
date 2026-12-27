# Framework: the web system, its network classes and the sendable message

Working notes for lanes on cGZWWWSystem and the RZ network classes under it (RVAs 1.18.0.187). The rest of the
framework is in `foundations.md` and `startup.md`. Status and per-function notes: `db/status/cGZWWWSystem.jsonl`,
`db/status/cTSWebService.jsonl`, `db/status/cRZMessage2NetStandard.jsonl`.

## What it is

`cGZWWWSystem` (clsid 0x849b190a) turns a URL into data for a message target. The credits panel and the HTML window
(`cGZWinHTML`) use it. A request goes, in this order, to:

1. a registered protocol handler (`cIGZWWWProtocolHandler`) that claims the URL;
2. by the URL's kind, a file (`LoadFile`), the HTTP client (after the disk cache), or the FTP client.

The target gets `kMessageDone` (0x75758483) with the `cGZWWWOperation`, before `Request` returns when the data is at
hand. A second request for a URL already under way waits in `mPending` and gets the same answer.

| Class | Size | Source | Ours |
|---|---|---|---|
| `cGZWWWSystem` (four vtables) | 0x78 | `src/gz/cGZWWWSystem.*` | all |
| `cRZHTTPClient` | 0x164 | `src/rz/cRZHTTPClient.*`, `src/rz/cRZHTTPClientWorker.cpp` (the thread) | all |
| `cRZNameLookup` | 0x20 | `src/rz/cRZNameLookup.*` | all |
| `cRZHTTPPing` | 0x10 | `src/rz/cRZHTTPClient.*`, `src/rz/cRZHTTPPing.cpp` | all; `cTSWebService` makes the only one |
| `cRZHTTPMessage`, namespace `rzhttp` | 0xb4 | `src/rz/cRZHTTPMessage.*` | all; the destructor 0x98d879 is not hooked yet (below) |
| `cRZURL`, namespace `rzurl` | 0x12c | `src/rz/cRZHTTPUrl.*` | all |
| `rzftp::cRZFTPClient` | 0x5c | `src/rz/cRZHTTPFtpClient.*`, `src/rz/cRZFTPClientWorker.cpp` (the thread) | all |
| `rzftp::cRZFTPClientLowLevel` | 0xb1c | `src/rz/cRZFTPClientLowLevel.*` | all but what only its unused asynchronous mode reaches (below) |
| `NetworkFileCache` | 0x80 | `src/rz/cRZHTTPFileCache.*` | all |
| `cRZCookieManager` | 0x48 | `src/rz/cRZHTTPCookies.*` | all |

## Threads and ownership

- A client queues requests under its lock and starts one worker thread, which sends them in turn. The client's
  `mWorker` is the worker that may still take requests: `AbortWorker` flags it, lets go of it and starts another if
  the queue is not empty. The thread frees its own worker record.
- The FTP client and its worker work the same way.
- `cRZNameLookup`'s queue, cache and (at most three) threads are one set for all its objects, under one lock. Both
  workers ask it without a target, so the answer comes at once and no lookup thread starts.
- The clients hold a counted reference to the system as their target, and the system one to each client. `Shutdown`
  breaks the circle; without it the system is never freed.
- A response's body can be a file. After the done message the file belongs to the targets, so the response forgets it
  (its destructor would delete it).

## The HTTP worker

`cRZHTTPClient::WorkerThread` runs `Run`, which takes requests until the queue is empty or the worker is told to stop; the
next request then starts a new worker. For each one (`HTTPSession` in `cRZHTTPClientWorker.cpp`):

1. `FormatRequest`, then connect, unless the connection from the request before leads to the same host, port and kind and
   the last server spoke HTTP/1.1. https goes through the SSL manager's socket.
2. Send, taking in whatever the server already answers; `ReadHeaders`; `ReadBody` by Content-Length, in chunks, or until
   the server closes the connection. A body over 16 KB goes on in a file of the client's temporary directory.
3. `HandleAnswer`: a GET or HEAD follows up to 5 redirections, each through the front of the queue.
4. `Complete` tells the target (`kMessageDone`) with the transaction's status; `ReportProgress` does every 10 percent.

A request that fails on the way is tried up to 3 times, except when the server speaks HTTP/1.0. `AbortWorker` and `Cancel`
work through the worker's `mAbort` and `mStop`, which are looked at between the socket's calls (each waits a second at most).

## The FTP worker

`cRZFTPClient::WorkerThread` runs `Run`, which takes transfers until the queue is empty or the worker is told to stop. Each
file gets a connection of its own (`cRZFTPClientLowLevel`), always as `anonymous`:

1. `Connect`: USER, PASS and ACCT as far as the server asks for them, then SYST.
2. `GetFile`: TYPE I, PORT with the address of a socket that listens here, RETR. The server connects to that socket (active
   mode only) and the file is written as it comes; `kMessageBytes` tells the client every 16 KB.
3. `Disconnect` (QUIT), and `Complete` tells the client's target (`cRZFTPClient::kMessageDone`) with the transfer's status.

`cRZFTPClientLowLevel` also has an asynchronous mode, in which each call starts a thread (`RunCommand`, 0x9989a1) that makes it
again. Its flag, `mAsync`, is cleared by the constructor and the worker and set by nothing, so nine functions that only
`RunCommand` calls (upload, directories, renaming and so on) are left out: 0x996ed5, 0x995d9c, 0x99666a, 0x995f1d, 0x9974aa, 0x9958fd,
0x996125, 0x995a48, 0x995bf2.

## What is kept between sessions

Both files are in the directory given to `cGZWWWSystem::SetDirectory`.

- `CookieData.ini`: `[CookieData] CookieData00000=<Set-Cookie text>`, with the domain and path the cookie had or got
  from its URL. Session cookies are not saved. With `[Admin] Binary` the texts are in hexadecimal; nothing sets that.
- `FileCache.ini`: `[Cache Entries] CacheEntry00000=URL,file,size,flag,lifetime,stored,used,expires`, the times in
  seconds since 1970. The files are `<number>.<the URL's extension>.cache`; one that is not in the list is removed when
  the cache starts. `Shutdown` writes the entries that are in memory only to files. The memory and disk limits are kept
  but nothing reads them: only the expiry removes entries, with every 41st call.

## Original bugs kept

Each is marked `ORIGINAL-BUG` at its place in the source. Those a caller can notice:

- A request that cannot start (an empty URL, "news:") and a cancelled one never release the target.
- Cancelling an HTTP request leaks its message; cancelling an FTP one lets the download go on.
- HTTP and FTP requests are numbered separately but matched by number only, so with both under way a report can reach
  the wrong operation.
- "max-age=..." in Cache-Control is never recognised.
- The cache is given the time a response expires where it wants a lifetime. The sum passes the largest number since 2004,
  so a cached response has expired at once and is loaded again every time.
- A cookie for one port is sent to any, and the last port of a list is left out; one for the port it came from gets 80.
- FTP progress is always 1%, or 50% when the size is not known.
- FTP: the user and password of "ftp://user:password@host/file" are not used. A server that refuses the login counts as
  connected. One that does not know SYST is left. A file whose server falls silent counts as complete. A server that
  announces a file and never connects keeps the thread for good, and so does a reply line of 2048 bytes. The socket opened
  for the data is never closed, for the one the server's connection comes with takes its place.
- The first HTTP request leaves the worker's hold count at -1.
- "mailto:" URLs are never parsed; "http://user@host/" loses the host; "ftp://host" has an empty path.
- asctime dates lose the last digit of the minutes and the seconds.
- With a proxy set, the request line is written for one, but the connection goes to the host itself.
- A POST's redirection is an error: the new place is looked for in the request. An answer to HEAD with a Content-Length
  fails, for the worker waits for the body. An empty body in chunks, or until the connection closes, fails too.
- After a redirection the Host field is still the first host's, and the first response leaks.
- Progress of a transfer over 43 MB starts again from 0 now and then; a second upload by the same worker reports none.

## `cTSWebService` (the game's web site)

The Body Shop and lot exchange, the album keywords and the patch check of a site that is gone: `src/ts/cTSWebService.*`
and `cTSWebServiceMessages.size.cpp`, behind `cITSWebService` (31 slots; what each does is said there). Everything is
asynchronous: a slot queues a request with the service's own `cRZHTTPClient` and returns; the client's message comes
back through `cIGZMessageTarget2`, the answer is handled by the kind in the request's `Request` record, and the result
goes out as a message (`kMessage...`), with progress to a window.

- **Connecting** is a stack of steps (`cTSWebServiceSteps`, a static at 0x10cb7e4): get the ini file that names the
  server and the paths, read it, log in, read the login's answer, tell the game. Each step pushes what comes after it, and
  `Advance` pops one when a request ends.
- **Local ini:** with a file `web_test` in the configuration directory, `TSWebService.ini` there is used and kept;
  without it the file is fetched, read and deleted.
- **Kept logins** are the `autoLoginInfo` setting; the testing service's `autoLogin` property switches them.
- **Uploads** are multipart forms: the document (its closing tag moved behind a `<teleport>` element with the transaction
  id and the description), then the files.
- **`autoPatch -on` / `-off`** (`cCheckForPatchCheat`) is the cheat that turns the content browser's patch check on or off.

What it gets wrong, kept (`ORIGINAL-BUG`): connecting while logged in leaves a step on the stack for the next request to
run; `Shutdown` leaks the array of paths; a failed file check leaks the list and its names; a form's last boundary has no
closing dashes; without the common system `ClientEnvironment` is never closed. Not kept (`DEVIATION(ub-fix)`): a file
that cannot be read, or an empty answer to be saved, made it use a block nobody filled. An address in numbers is pinged at
port 0, and a ping that fails leaves its socket open.

## `cRZMessage2NetStandard` (the sendable message)

`src/rz/cRZMessage2NetStandard.*`, class id 0xfa198bb2, 0x38 bytes: a whole `cRZMessage2Standard` at +8 behind
`cIGZMessage2NetStandard` (+0, iid 0x9b522635) and `cIGZSerializable` (+4). Only its factory 0x1c053f builds one, and it
returns the +8 face; nothing in the game asks for the first interface.

- **Stream:** the flag byte, the type, then only what the flags name: data words 1 to 3, the extra object (class id, then
  its own data), the string, data word 4. `Read` makes the extra object through `GZCOM()->GetClassObject`; when that
  fails, the message has none and the rest is read as if it had.
- **Original bug kept:** the flag for the counted object (`SetIGZUnknown`) is sent, the object is not (0x1c094a), so the
  message read back says it has an object that is null.
- `Write` and `Read` answer true even when the stream fails.
- UNKNOWN: the byte at +0x34 (slots 4 and 5 of the first interface).

## `cGZExpatTester` (the expat parser's try-out)

`src/gz/cGZExpatTester.{h,size.cpp}` (0x1c bytes, lane 261226j): a handler of each of the six kinds that `cGZExpatXmlParser` calls
(the interfaces are in `gz/cIGZExpatXmlParser.h`). It copies what it is given into a string, drops it and lets the parser go on.
It is the one class of `cGZExpatCOMDirector`'s table that nothing in the game asks for; its factory `0x1ab28e` is hooked and
everything else is in effect through it. Test: `tests/gz_expat_tester.cpp`.

## Next

1. `src/misc/DeletingDestructors.size.cpp` calls the original message destructor 0x98d879 from its replacement of
   0x98da4f (`HTTPMessage`). Switch it to `cRZHTTPMessage`, then hook 0x98d879.
2. `src/misc/ClassesRound3.*` has slots 0, 2, 4 and 5 of `cRZFTPClient` and 2 to 4 of `cRZFTPClientLowLevel` on partial
   layouts; they call the destructors and `Shutdown` of the classes here. Hook the slots of the `rzftp` classes in their
   place and drop the partial ones (and the namespace).
3. `src/ts/cTSCustomContentSupportUpload.h` keeps its own view of the service: switch it to `cITSWebService`
   (`SubmitUpload`'s last argument is the description).

Tests: `tests/gz_www_system*.cpp`; `gz_www_system_fakes.h` has the shared parts and says how the network stays out.
`tests/rz_http_worker*.cpp` runs the HTTP worker against a made-up server (`rz_http_worker_fakes.h`), and
`tests/rz_name_lookup*.cpp` the lookups.
`tests/ts_web_service*.cpp` on top of it, with the game around the service in `ts_web_service_fakes.h`.
