# ui-game: general window classes (grid, file browser, HTML window, standard dialog)

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on one of these windows, or on a dialog built from them.

## `cGZWinGrid` (lanes 261222zza and 261222zzg, 2026-12-23)

The grid control: a window of columns and rows whose cells hold a text, an image or a window, with optional headers, grid
lines and scrollbars. `src/gz/cGZWinGrid.h`, `cGZWinGridHelpers.cpp` (tables, contents, sizes, layout, scrollbars, keys),
`cGZWinGridWin.cpp` (the window slots and the drawing), `cGZWinGridSlots.cpp` (construction and the grid's own interface),
`src/hook/tables/cGZWinGrid.cpp`, `db/status/cGZWinGrid.jsonl`, `tests/gz_win_grid_slice1.cpp`,
`gz_win_grid_slice1_matrix.cpp` and `gz_win_grid_slice2.cpp`. A class of `0x2f0` B with its own interface `cIGZWinGrid`
(`src/ui/cIGZWinGrid.h`, the only declaration of it) at +0 (`0xe557d0`, 148 slots) and `cGZWin` at +4 (`0xe55a24`).

The class is complete: `new cGZWinGrid` or `cGZWinGrid::Create()` makes one, with the compiler's vtables on both faces, and
every row has `original_calls: []`. The constructor `0x940ae3` and the factory `0x92f659` are hooked, so every grid in the
game is ours; its virtual functions, destructor `0x940d9b` and deleting destructor `0x941038` have no hooks and are trapped
behind the constructor's. Of the virtual functions only `HasFlags` (`0x936a5c`) keeps one: its body is the buttons' style
test as well.

- **Tables.** Contents and the two kinds of formats are sparse: a map of lines, each a map of entries (an entry is a column,
  a line a row; column formats are line 0, row formats entry 0). A line without entries is dropped. Contents (`0x1c` B) and
  styles (`0x24` B) come from two pools (`0x106222c`, `0x106220c`).
- **Sizes.** A column or row has a set size, else a measured one, kept until a change of its cells resets it to -1.
- **Layout** (`0x946818`): how many columns and rows fit, the last one as a fraction; that decides the scrollbars, and a
  scrollbar that comes or goes has the layout done once more (at most two deep, `0x10f4e14`). It runs in the next `Draw`.
- **Drawing** (`0x943aed`): background, lines, headers, cells, the corner between the scrollbars, frames. A draw hook may
  take over a line or a cell. With overflowing texts every cell's background is drawn before the first text.
- **Messages** go to the grid's owner through `cGZWin`'s slot 167: clicked, double-clicked, moved, hovered, key.
- **Original bugs kept:** `0x9419c9` (a copy to an empty cell is lost), `0x949b5b` (the horizontal scrollbar asks the rows),
  `0x943f66` (the hook is told of a row line with the column line's place), `0x9447bf` (corner by the vertical scrollbar's
  height), `0x9447fd` (clip not restored), `0x94142e` (vertical alignment read from the horizontal one), `0x9460ee` (an
  insertion right behind the last cell moves that one into the place), `0x948828` (no flag is set when one of them is),
  `0x946e74` (scrolling columns asks the rows' flag), `0x942562` / `0x942576` (headers hit only with both shown),
  `0x945880` (the row headers' band is as wide as the column headers are high), `0x947a07` (a line's style drops its size),
  `0x947af9` (font not counted), `0x9416fd` (content not freed), `0x941757` (range moved, not cut), `0x9477cb` (the cell gets
  the grid's object), `0x9499bf` (sorted columns look up the selection's row).
- **Undefined behaviour ours leaves out:** `0x940fa3` (the sorts take line numbers for indices: right only without gaps),
  `0x942e09` (a search that finds nothing runs past the end), `0x944ff9` / `0x945043` / `0x947be5` (a content without its
  object), `0x94662c` (any content taken for a window), `0x9421d4` (an image content without its image).
- **Selection rules** (slots 45, 50, 51): 0 whole columns, 1 whole rows, else cells. **User data** of a cell, column, row or
  grid is a plain pointer until one of the object slots (133, 134, 136) is used; from then on it is a counted object.

**Still on the original constructor:** `cGZWinIMECandidateList::Activate` (`0x96d368`) reaches it through
`OriginalFunction` (in game that is our hook), and `cGZWinCOMDirector` (`0x92f562`) registers the factory.

**Never hooked** (library code, `std::stable_sort` of line numbers with the grid's order `0x940fa3` as its predicate, for the
sorts `0x94934c` and `0x949703`): the entry `0x9408a2` with its buffer `0x6c2911` (`_Optimistic_temporary_buffer`) and
`0x6c37ee` (`get_temporary_buffer`); the recursion `0x94054b`; insertion sort `0x9403f3`, by chunks `0x9403b1`; the buffered
merge sort `0x93fa84` with its merges by chunks `0x94070e` (to the buffer) and `0x93fc0f` (back); the in-place merge
`0x93f974` with `0x93f870`, `0x93fa23`, and its two ends `0x940510`, `0x94052c`. Only these call each other (and copies in
other classes' sorts); none is the game's own. Also `std::find` `0x9407f7`, the maps' `try_emplace` `0x93ff7f` / `0x940007`
and the reverse iterator `0x940f34`.
`0x946583` (a rectangle's corners put in order) is inlined in ours.

## `cGZWinFileBrowser` (lanes 261223j and 261223u, 2026-12-23)

The control of an "open file" dialog: a list of drives that drops down, the files of the current directory in a grid, a line
for the name and one with the filters. A real class of `0x418` B on its own interface (+0, iid `0x3aa52e64`, `0xe592a0`, 128
slots, `ui/cIGZWinFileBrowser.h`) and `cGZWin` (+4, `0xe594a4`); `original_calls: []`. Only the legacy scripts' handler and
writer know the interface. Hooked are the factory `0x92f76f`, the constructor `0x962283` and what slice 1 had; every other
function is in effect through our tables and trapped.

- **Files.** `src/gz/cGZWinFileBrowser.h`; `.size.cpp` (life cycle, messages, drawing), `...Look` (fonts, colours, columns,
  lines, images), `...Parts` (the controls), `...Lists` (directories, filters, files, drives, the selection), `...Images` (the
  pictures it draws for itself), `...Helpers`; `GZBufferShapes.h` / `.cpp` (circles and ellipses on a buffer). The labels are
  in `standalone/owned_statics/cGZWinFileBrowser.cpp`.
- **Course.** `Activate` (`0x966924`) makes the icons, lists the drives, sets the look and calls slot 112 (`CreateParts`), which
  makes the controls that `mPartShown` asks for: the registry's class, else our own. Then `Refresh` (`0x969376`): the owner is told
  (`0x7abe7205`), `FillFiles` (`0x968959`) and `FillDrivePath` (`0x96860e`). The parts' ids count from `0xbaa55d50` in the order
  of `Part`.
- **Messages** (`0x96529c`): a click on the drive opens the list of drives, one in it chooses a row; a double click on a file opens
  it (`0x7abe7204`), on a folder goes there; moving in the list or typing a name reports a selection (`0x7abe7203`). OK and
  Cancel are passed on to the owner.
- **Filters** come in groups, one for each entry of the line with the filters. With `mTypesFilter` (slot 108) the name line
  takes a filter instead of a name.
- **Order of the files** (`CompareFiles`, `0x9658d0`): the up folder, folders, files, others; each by name or extension, up or down.
- **Columns** of the list of files: 0 icon, 1 name, 2 extension, 5 a gap; slot 43 puts them in another order.
- **Pictures.** Seven list icons (18 x 17: up folder, folder, file, hard, network, CD and removable drive) are cut from the
  control manager's image `0xa8963eea`, else drawn line by line (`0x96428b`). The up folder's and the new folder's buttons
  (`0x9639d8`) are strips of four tiles, the first greyed; the drop-down arrow (`0x963877`) is four tiles alike.
- **Shapes.** `0x92cdb0` draws the outline of a circle, of any thickness (it scales no image). Its 8.1 KB are eight copies
  of the clipping, one an octant; ours fills rows between the outer and the inner circle. Its only caller draws the CD
  icon's disc, thickness 1. `0x9ce250` fills an ellipse: `0x9ce840` turns it into spans, `0x9ce080` fills them.
- **Texts.** `FitText` (`0x965acf`) cuts a text to a width with an ellipsis; `SplitPathParts` (`0x1c3847`) takes a path's
  last parts; `ListDrives` (`0x1c5736`) asks Windows.
- **Original bugs kept:** `SetFlags` sets nothing when one of the flags is set already (`0x967d59`); the default font is not
  counted (`0x967a62`); a path without a slash at its end loses its last character (`0x1c38df`, `0x1c3973`); a button's strip
  gets a fifth tile, outside it (`0x9639d8`).
- **Left out** (`DEVIATION`): reads past the list for rows that are not in it, a new folder's name used as a format, and uses of
  a name line or a control manager that is not there. The list of our changes is in the header of
  `tests/gz_win_file_browser_class.cpp`.
- **Library code, never hooked:** `0x962203` (`std::sort` of the files with a `FileOrder`), `0x1c09f7` (`std::operator+`).
- **Tests.** `gz_win_file_browser_class.cpp` runs both sides' own objects through their own tables over the world of
  `gz_win_file_browser_world.h` (fakes of the controls and a made-up file system); `gz_win_file_browser.cpp` and
  `gz_win_file_browser_shapes.cpp` are slice 1's.

## The HTML window's reader (lane 261223n, 2026-12-23)
`cHTMLDocument` (0x24c bytes, `src/gz/cHTMLDocument.h`) is a page of `cGZWinHTML`: `cIHTMLDocument` (28 slots, iid
`0xe0eca23a`) at +0, `cIGZMessageTarget2` at +4, the image source of its elements at +8. Ours so far, all closed below
(`original_calls: []`):
- **Tags** (`src/gz/HTMLTags.h`): the numbers 0 to 162 (a closing tag is its opening tag's plus one), the table by name
  (`0x981512`) and the nine sets that follow the HTML 4 DTD's entities (`0x97e81d`). `DD` stands before `DT` in the table.
- **Text helpers** (`src/gz/HTMLText.h`): characters, white space, `SplitTag`, and the values of attributes (numbers with
  `strtoul`'s base 0, lengths, the 16 colours, alignments).
- **The reader**: `ReadText` `0x984272`, `NextToken` `0x981218`, `ParseAttributes` `0x9838eb`, `SkipTo` `0x98732c`,
  `SkipSpace` `0x9872ef`, `TakeAttribute` `0x97f047`; and `Shutdown` `0x98713f`.

**Two original bugs in `ParseAttributes`:** an empty quoted value (`ALT=""`) runs on to the next quote, swallowing the
attribute after it, and a value that ends in a character of several bytes keeps only that character's first byte.

The parser proper is in "The HTML window's page" below.

**The STL under these functions (never hooked):** the tag table's `unordered_set` and the attributes' `unordered_map`:
`0x97ddb4`, `0x97de54` (emplace), `0x97def4` (find), `0x97b024` (`_Find_last`), `0x97cc85` (insert a node), `0x97caca`
(bucket count), `0x987855`, `0x9879a0`, `0x987c51`, `0x987c68` (rehash), `0x97d791`, `0x97d81c`, `0x97e02d` (nodes and pairs),
`0x97ca4a`, `0x97b19c`, `0x987d4c`, `0x987d7c`, `0x97dcdc`, `0x97cb02` (erase), `0x987dff` (clear); the sets' and the images' trees:
`0x97e577`, `0x987e31`, `0x1443bb`; `0x987dc6` (`std::string::append` of a part).

**Fixture:** `tests/gz_html_fixture.h` builds the statics where the image keeps them and makes pages with the image's own
constructor (`0x97e0b2`); `Describe` writes down everything a page holds. The constructor leaves `mPosition` unset.

## The HTML window's elements (lane 261223zd, 2026-12-23)
What the parser makes a page of, and how it is laid out and drawn (`original_calls: []`). RTTI names, except
`cHTMLLayout`, which is ours.
- **Entities:** `cHTMLDocument::GetEntity` `0x97f2d5` fills `mEntities` when it is first asked: 100 names (the Latin-1
  ones of HTML 4, `quot`, `amp`, `lt`, `gt`), each one character of code page 28591. An unknown name gives "?".
- **Texts:** `cHTMLTextSegment` (0x70 bytes, `0x988715`, vtables `0xe5cf8c`, `0xe5cfbc`) decodes the references of its text,
  brings the white space into shape (`htmltext::NormalizeSpace` `0x988f38`; PRE keeps it) and measures every character
  once (+0x58). It stands in the page as one `Piece` (+0x64) for each line it reaches.
- **Images:** `cHTMLIMG` (0x40 bytes, `0x988566`, vtables `0xe5cde0`, `0xe5ce14`, `0xe5ce2c`). `cHTMLDocument` is the
  `cHTMLImageSource` it waits for (+0x3c) and cancels (slot 0) when it goes first. `StretchBlit` `0x92c6b0` draws it.
- **Lines:** `cHTMLLayout` (0x6c bytes, inside `cGZWinHTML`) collects `cHTMLInlineElement`s (+0x4c) until a line is full
  (`MeasureLine` `0x97d17e`), then places them (`Flush` `0x97d4c7`). Images at the edges push it in: `PushLeft`
  `0x97d11a`, `PushRight` `0x97d153`; `EndLine` `0x97d2d0` takes away the edges that a line has passed.
- **Fonts and bullets:** `GetFont` `0x97f146` tries the faces of a style in turn, then lets the font system choose.
  `MakeBullet` `0x97ed75` draws a disc, once for each size and colour (list `0x10f4f20`, released at exit by `0x98742c`).
- **Setters:** `cHTMLTABLE::SetBorder` `0x9893f0`, `SetWidth` `0x98964f`, `SetColor` `0x989522`; `cHTMLTD::SetBackgroundColor`
  `0x98939e` is one body for TD and TR (both have the colour at +0x3c).

**Original bugs kept (`ORIGINAL-BUG` in the source):** a numeric reference keeps its low byte only (`&#8364;`, `0x988895`);
the `;` that ends a reference is looked for anywhere after the `&` (`0x9887d5`); a text's `Place` steps back from the start
of the whole text (`0x98b516`); an image too wide for the line does not end it (`0x989dc0`);
`GetFont` finds only the first comma of a list of faces and asks for all that follows it as one face (`0x97f1db`: the
arguments of `find` are the wrong way round).

**STL here (never hooked):** `0x97cdf0` and `0x987dc6` (`push_back` of a vector of 16-byte records, folded over several;
`std::string::append` of a part), `0x9897db`, `0x978a95` (`std::list::erase`), `0x97ce22`, `0x97ce56`, `0x97429c`, `0x97dbfd`,
`0x97df27`, `0x97cf32`. `0x930140` and `0x93325a` (union of two rectangles) are the game's own and inlined in ours
(`HTMLRect::Include`).

**Fixture:** `tests/gz_html_elements_fx.h`: a font whose widths follow from the characters, a font system, buffers, and
elements of either side's constructor.

## The HTML window's page (lane 261223zt, 2026-12-23)
`cHTMLDocument` is complete: a real class with its three vtables (`0xe5c3e8`, `0xe5c45c`, `0xe5c470`), and with it every
element of a page (`src/gz/HTMLElements.h`, `HTMLTableElements.h`) and the rest of `cHTMLLayout`. `original_calls: []`.
- **Hooks:** `ParseBlock` `0x983d2b` and `ParseInline` `0x985103`, which cut the parser's rings of calls. All else is
  `in_effect: "callers"`, for only `cGZWinHTML` (below) makes pages.
- **Sources:** `cHTMLDocument.size.cpp` (life, settings, reader), `...Page` (head, body, what the handlers share),
  `...Blocks`, `...Inlines`, `...Tables` (a handler for each tag), `...Images` (requests, answers, messages), `...Parts`
  (the tags that are skipped).
- **How it reads:** `Parse` `0x985c33` takes a DOCTYPE, an `<HTML>` or a plain text. A handler starts at its opening tag,
  reads up to what it does not know and leaves that for its caller (`mTokenPushedBack`). Styles and alignments are stacks.
- **Images:** `RequestImage` `0x986bed` keeps one entry for each URL with those who wait for it; `ImageArrived` `0x986d2a`
  writes what did not come as a file to a temporary one, as the loader reads only files. The page posts itself
  `kLayoutMessage` or `kRepaintMessage`.
- **Tables:** `cHTMLTABLE::Layout` `0x98aa7b` lays every cell out at its natural width, then spreads the columns up to
  eight times, until the content fits.

**Original bugs kept (`ORIGINAL-BUG`):** a second page without a DOCTYPE is read as plain text when the first left a tag
(`0x985c47`); the body of the page before leaks (`0x984cf3`); a DOCTYPE never sets the version (`0x985aee`, `0x985b61`);
`font-size` of a SPAN is never read (`0x985ee8`) and its `#rrggbb` is not made native (`0x985de0`); a `</COLGROUP>` empties
its table (`0x98639b`); only the first closed OPTION counts (`0x9857ee`); an HR's WIDTH in pixels is a percentage
(`0x97e314`); a table's percentage loses the frame twice (`0x98ac4d`); a cell's second line forgets the padding
(`0x98af89`). **Fixed (`DEVIATION`):** anchors that dangle in `mAnchors` (`0x9837df`, `0x9869d2`), a FONT SIZE before the
table (`0x9848b3`), an image on a page without a WWW system (`0x986d01`), a MAP's name that leaks (`0x97e5da`).

**Fixture:** `tests/gz_html_document_fx.h` (web, message server, loader, graphics and window that behave) and
`tests/gz_html_writer.h` (random pages). `tests/gz_html_document_page.cpp` runs whole sessions on both sides.

**STL here (never hooked):** `0x97d651` and the like, `0x9874da` and on, `0x9896c0` and on, `0x98b613` and on (vectors, lists
and maps of the page and the elements).

## The standard dialog: `cTSWinPictureDialog` and `cTSWinObjectDialogWrapper` (lane 261223w, 2026-12-23)
`cTSWinPictureDialog` (0x1a8 bytes, class id `0x2797d85a`, factory `0x5c62be`) is the game's standard dialog window: a title,
a message beside an optional picture, an optional line of text to type and a row of buttons, sized to what it holds. Faces:
`cGZWin` +0 (`0xdd9734`), `cITSWinPictureDialog` +0xf8 (`0xdd9a08`, 18 slots), `cIGZWinMsgBox` +0xfc (`0xdd9a54`): it is
also the message box the window toolkit asks for. `cTSWinObjectDialogWrapper` (0x1b0, class id `0x1797f002`, factory
`0x5c627b`) adds `cITSWinObjectDialogWrapper` at +0x1a8 (`0xdd9de4`, 7 slots) and tells an object dialog which button was
pressed. Both are whole, `original_calls: []`; sources in `src/ui/` under those names. Only the two factories and
`ui_text::LongestWordWidth` (`0x7432c8`, also called by `0x688bd1`) are hooked; the rest is in effect through the factories.
- **Layout:** `LayoutAndPlace` (slot 173, `0x5c5e1a`) sizes and places it, `Layout` (`0x5c5790`) measures the title
  (`0x5c701b`) and the button row (`0x5c6e51`). What of the message does not fit beside the picture goes on in a second
  text control (+0x108) across the dialog.
- **Placement (+0x188, slot 177):** 0 centred in the main window; 1 a corner on the anchor's same corner; 2 centred, then
  moved above or below the anchor.
- **Closing:** `PressButton` (slot 179, `0x5c5228`) reports only the first press since the last layout (+0x1a0): as an input
  event when the parent is the main window, else as a message to the parent. Keys (map at +0x128) and the timeout
  (+0x150 delay, +0x154 button, callback `0x5c70b3`) press buttons the same way.
- **Message box styles** (`0x5c529a`, jump table `0x5c5722`): 0 OK; 1 OK, Cancel; 2 Retry, Cancel; 3 Yes, No; 4 Yes, No,
  Cancel; 5 Abort, Retry, Ignore; 6 and 7 two labels from string table `0xf0` (group `0x7f96c284`, entries 2 and 3, or 2
  and 9) and Cancel; above 7 none. The other labels are table `0x8e`, group `0x7fa7dc7c`.
- **Statics:** `0x10de524` is the sound key "ui_secondary_button" (written by the static initialiser `0x13da0f`).
- **Not understood, kept as they are:** the image looked up into +0x14c (nothing draws it), +0x158 (always 0), the float at
  +0x19c (stored by slot 178, no reader found) and the empty slot 176.
- **Constructor leaves fields unset:** the anchor, and without a control manager +0x19c and +0x1a0; the wrapper's object
  dialog (+0x1ac). Ours clears them (`DEVIATION(init)`); all are written before they are read.
- **ORIGINAL-BUG:** `SetTitle` (`0x5c6c08`) allows for a missing control manager when it looks up two fonts it does not use,
  then asks that manager for the title's control.
- **Next:** `cTSObjectDialog` (vtable `0xde18a4`, 16 slots) is what the wrapper calls through slot 3 (`0x6152f0`). It is a
  class of its own, not a helper of these two.
- **Folded slots (overridden, never hooked):** `0x5c6af5` (SetArea; also `cTSWinSceneGraphPIP`'s), `0x147a70`, `0x1b9a50`,
  `0x5b8509`, `0x5b9965`, `0x437fc0`, `0x140fe0`, `0x377e0`, `0x300a0`, `0x147a30`, `0x46390`.
- **Fixture:** `tests/ui_win_picture_dialog_fx.h` (on `drawfx_core.h`): window and control managers that build fake controls,
  UI commands, timer, images and an object dialog.

## The HTML window (lane 261224ze, 2026-12-24)
`cGZWinHTML` (0x60c bytes, `src/gz/cGZWinHTML.h`) is complete: `cGZWin` at +0 (vtable `0xe5ba8c`), `cIGZWinHTML` at +0xf8
(35 slots, iid `0x4a11fd4a`, `0xe5bd44`) and `cIGZMessageTarget2` at +0xfc (`0xe5bdd4`). `original_calls: []`.
- **Who makes one:** only the credits panel (`cTSWinProcOptionsPanelCredits::OnGenMessage5` `0x653742`), with `new`. No COM
  factory has the class. So every window has our tables and nothing of it needs a hook: all is `in_effect: "callers"`.
- **Of `cGZWin`, on the way:** `IsDescendantOf` (slot 26) is hooked at `0x931c18`, where the slot's 2 bytes (`0x931c10`) jump;
  `SetStyle` (slot 81, `0x4799d0`) is folded with other classes' and tested through the table.
- **A page's way:** `LoadURL` `0x97ab94` asks the WWW system, whose answer (`0x979273`, perhaps on another thread) becomes
  `mWaitingPage` or `mErrorPage`, exchanged atomically (`RZAtomicExchange` `0x1bdbbe`); the window posts itself
  `kPageReadyMessage` or `kPageFailedMessage`; `ShowWaitingPage` `0x97a037` then parses the page and shows it. `LoadHTML`
  `0x97a5cd`, which the credits use, does all of it at once.
- **The owner** (the window's user data) hears of keys, links, the state, failures and new layouts (`cIGZWinHTML::k...Message`)
  and can take a key or a link away from the window.
- **Layout:** `mLayout.mView` is the part of the page that is seen. `InvalidateLayout` `0x97a3ae` leaves the work to the next
  `Draw` `0x9799ff`; `ChooseScrollbars` `0x97aefc` follows every layout.
- **Flags:** `cIGZWinHTML::PageFlag`; the constructor sets all but the horizontal scroll bar, the credits clear them all.

**Original bugs kept (`ORIGINAL-BUG`):** a window that was never activated releases nothing (`0x97add6`); the fixed face of
`SetFonts` is never used (`0x97a1f6`); the page about a failure always says code 0 (`0x979388`); `ScrollToAnchor` moves on by
one view at most (`0x97a4c0`); the horizontal scroll bar's range and value go to the vertical one (`0x97aa4d`); the first turn of
the wheel does nothing when the keys do not scroll (`0x9799c1`); End makes the view as wide as it is high (`0x9795a7`);
`LoadURL` tells the owner that there was no page before (`0x97ac87`). **Fixed (`DEVIATION`):** a failure without an HTTP
transaction (`0x979331`), and the horizontal scroll bar alone (`0x97aa4d`).

**Fixture:** `tests/gz_win_html_world.h` (what is around the window, on top of the page's world); `tests/gz_win_html.cpp` runs a
window in use on both sides. `0x1ab36d` is the STL's (`std::copy` of words).

## The menu path's class factories and `cTSWinGenTransp` (lane 261225b, 2026-12-25)

`src/rz/MenuFactorySweep.*` holds the COM factories of classes whose own headers declare none: free functions the hook table
names, so that `tools/gen_com_factories.py` can wire them to our directors. Each makes the object with no reference taken
and answers the face the original does, which is not always the object's start:

| Class (COM id) | Factory | Answers |
|---|---|---|
| `cTSTreeTableEntry` (`0x1b5a2044`) | `0x432880` | the object |
| `cGZWinGen` (`0x4386d516`) | `0x937f90` | `cIGZWinGen`, `+0xf8` |
| `cGZWinText` (`0x00000592`) | `0x92f81e` | the object |
| `cGZWinBtn` (`0x22ecfc47`) | `0x935599` | `cGZWin`, `+4` |
| `cGZWinScrollbar2` (`0x4b42da5d`) | `0x959b50` | the object |
| `cGZDBSerialRecordAsIGZFile` (`0x0a32c0da`) | `0x9b3100` | the object, holding no record |
| `cGZDBSegmentPackedFile` (`0x086d4a89`) | `0x9b30d0` | `cGZPersistDBSegment`, `+4` |
| `cGZDBSegmentDirectoryFiles` (`0xa079ce1b`) | `0x9b3090` | the object |
| `nGZCommandParser::cBaseParser` (`0xeaaad987`) | `0xb027e0` | the `cIGZUnknown` virtual base, `+0x1b0` |
| `cRZFile` (`0xeb0abb55`) | `0x1c1834` | the object |
| `cTSPersistContext` (`0x105231d4`) | `0x1fa840` | the object |
| `cTSWinGenTransp` (`0x49495e7f`) | `0x62a36b` (`Create`) | `cIGZWinGen`, `+0xf8` |
| `cTSUINotificationService` (`0x4bc50824`) | `0x6c249b` (`Create`) | the service face, `+8` |
| `cGZWinKeyAcceleratorResFactory` (`0x42e411c2`) | `0x9b3190` (`Create`) | the object |

`cTSWinGenTransp` (`src/ui/cTSWinGenTransp.*`) is `cGZWinGen` with one override and no fields: slot 171 (`0x62a427`) answers
"transparent" except where a visible child that takes the mouse is hit, so clicks beside the children go to what lies behind.

`cGZWinKeyAcceleratorResFactory` (`src/ui/cGZWinKeyAcceleratorResFactory.*`) makes, reads and writes the key accelerator
tables (`cRZWinKeyAcceleratorRes`, record type `0xa2e3d533`). **Kept (`ORIGINAL-BUG`):** `CreateResource` leaves the new
resource behind when it does not answer the interface asked for (`0x9bd3c0`).

`0x5a9480` is the STL's (`std::vector<short, GZServiceAllocator>::_Tidy`), never hooked.

**Fixture:** `tests/factory_fixture.h` runs a factory on both sides from the new object, word by word, to its last `Release`,
and an adjustor thunk against our face's slot; it stands in for the callback timer's global set and `RZMemory`.

## The animated bitmap window (lane 261225r, 2026-12-25)
`src/ui/cTSWinAnimatedBMP.{h,size.cpp}` (COM class `0x4d9ccdb1`, 0x1e8 bytes, vtables `0xde32cc`, +0xf8 `0xde3584`, +0x11c
`0xde35b8`): a `cGZWinBMP` that plays its image, with a sound at the start, one during it and one at the end. A real class with
only its factory (`0x62963d`) hooked.

- **Parameters** (`0x629970`) are read once, when they are first needed and the image is there: from the window's own
  properties, then from a child of captions of the nearest window up that has one, which wins.
- **Modes:** a strip of frames side by side, or a fade of the image's opacity in two frames.
- **Steps:** time runs in steps of one frame. Holding the first or last frame adds steps, so there are more steps than frames;
  a there-and-back animation turns around at each end, so its holds are halved.
- **The owner** is told when it starts, turns around and is done (`kMsg*` in `cITSWinAnimatedBMP.h`).
- **Original bugs kept:** a rate above 1000 frames a second makes the frame time 0, a division by zero (`0x629de8`);
  the message for turning around (`kMsgNextFrame`) goes out at almost every tick from the second leg on (`0x629826`: the
  frame shown last is always in the first leg).
- **Helpers:** `src/ui/UISounds.*` (`0x743ed4`, `0x744860`), `src/ui/UIPropertyReaders.*` (`0x743590`, `0x744ae3`, `0x744b39`).
- **Tests:** `tests/ui_win_animated_bmp.cpp`, `ui_win_animated_bmp_helpers.cpp`.

## The picture-in-picture view (lane 261225r, 2026-12-25)
`src/ui/cTSWinSceneGraphPIP.{h,size.cpp}` (COM class `0x6980d81a`, 0x114 bytes, vtables `0xde4474`, +0xf8 `0xde472c`): a window that
shows a second view of a scene, which `cTSWinProcPIP` drives. A real class with only its factory (`0x62a86b`, answers `+0xf8`)
hooked. `docs/subsystems/scenegraph/ts-win-pip.md` has the older map of its functions; this section wins where they differ.

- **Fields:** the scene, the camera made by the constructor, flags, the field of view (0.4), the near clip (0.1) and the far
  clip (500.0).
- **Camera** (`0x62abda`): the caller's view, moved to `distance` behind the caller's point; the target is not asked.
- **Draw** (`0x62a8b4`): the effects, the lot imposters and the neighbourhood's fading props are told of this camera, the scene
  is rendered into the window's part of the target, and they are told of the main view's camera again.
- **Tests:** `tests/ui_win_scenegraph_pip.cpp`.

## The text ticker, the debug display and the custom window (lane 261226j, 2026-12-26)
The last window classes of `cGZWinCOMDirector` and `cGZUIScriptCOMDirector`. Real classes, `original_calls: []`; hooked are only
the factories and `cGZWinDebugDisplay`'s constructor (its other caller `0x5bd979`, `cTSWinProcSceneGraph`, is ours by now), the
rest is in effect through our tables and trapped. Status under `GZWinDirectorClasses`.

**`cGZWinTextTicker`** (`src/ui/cGZWinTextTicker.{h,size.cpp}`, 0x160 bytes, factory `0x92f6c0`): a line of text running from right
to left. Its interface is `src/ui/cIGZWinTextTicker.h`.
- **Messages** (`TickerMessage`, 0x4c bytes) wait in one list and run in another. The next one starts when the line has written the
  last character of the current one; with none waiting the last message is written again.
- **A step** (`0x9603a8`) comes at most every `mFrequency` milliseconds, from `Draw`: the buffer is moved left by `mSpeed`
  pixels, and one character is written at the right edge, again at each step until it is wholly in.
- **A click** on a message calls its callback or posts its notification, whichever it was added with.
- **Original bug kept:** the advance is measured with the ticker's font, not the message's (`0x960644`).
- **Undefined behaviour ours leaves out:** a step without a message to write (`0x9604ba` reads the list's end), and the current
  message leaving with none waiting (`0x960ac2` picks it again and then frees it).

**`cGZWinDebugDisplay`** (`src/gz/cGZWinDebugDisplay.{h,size.cpp}`, 0x14c bytes, factory `0x92f627`): the window of the service
`cGZRealtimeDebugDisplay`, shown and hidden by its messages. It keeps a child window for each entry, one below the other, and
grows and shrinks with them, upwards or downwards (`SetGrowsUp`).
- **`cGZWinRTDEntry`** draws a text, read anew at each draw. **`cGZWinRTDGraphEntry`** draws an entry's numbers as one bar of
  coloured lengths, redrawn when a number has moved by more than 1 (`cGZRTDValueEntry::KeepChangedValues`, `0x970924`). Entries
  of kind 2 (`AddEntry2`) get no window.
- **Statics** (namespace `debug_display`): sizes and colours, guesses until the first text window is activated.
- **Keys:** Escape hides the display, R puts a white frame around every entry.
- **Original bug kept:** a graph's window never gives back its entry and its buffer (`0x93507b`).
- **Undefined behaviour ours leaves out:** the colour of a 17th number (`0x934762`), and values kept past the end of an empty
  vector (`0x970924`).

**`cGZWinCustom`** (`src/ui/cGZWinCustom.{h,size.cpp}`, 0xfc bytes, factory `0x85b28c`): a rectangle in the background colour that hands
its messages to its parent, in the parent's coordinates, and its keys to the focus fallback.

**Tests:** `tests/gz_win_text_ticker.cpp`, `gz_win_director_classes.cpp` (also all seven factories of the lane), on the fixture
`gz_win_director_fx.h`.

## Windows that let what is behind them show, and the text label (lane 261226l, 2026-12-26)

- `cTSWinGenTransl` (`0x144` B, vtables `0xde3a44` and `0xde3d00` at `+0xf8`, factory `0x62a328`): a `cGZWinGen` that never
  gets a buffer of its own. An opaque background image is given a transparent colour first, everything but green.
- `cTSWinFlatRectTransp` (`0x110` B, `0xde3d88` and `0xde4040` at `+0xf8`, factory `0x62a53e`): the mouse goes through it
  where none of its visible children is.
- `ui_image::CoverageOf` (`0x742f8d`): whether an image is opaque, cut out or translucent. **Original bug, kept:** in the
  16-bit formats no pixel counts as transparent, so a cut-out image there is translucent.
- `cTSWinTextLabel` (`0x1ec` B, factory `0x62a689`): a button hit only on its caption (`ContainsScreenPoint`, `0x62a6c4`).
- The factories return the class's own interface, at `+0xf8` for the first two, not the window at `+0`.
- Tests: `tests/ui_ts_win_transl.cpp`; `tests/ui_com_factories_261226l.cpp` has the label and the factories of `cAlbumEntry`,
  `cScreenGrabber` and `cTSWinProcClothingDialog`.

## The lot view and the head window (lane 261226s, 2026-12-26)
Two whole classes of the game's director, `original_calls: []`. Only the two factories are hooked; the rest is in effect through
our tables and trapped.

**`cTSWinProcSceneGraph`** (`src/ui/cTSWinProcSceneGraph.{h,size.cpp}`, 0x2c bytes, class id `0x380bff24`, factory `0x5bdf32`, which
answers the +8 face): the procedure of the window a lot is seen in. `cTSWinProcMain` makes it.
- **The window arrives** (`0x5bdfd7`): the scene's window (`0x5bdc08`), the debug display's in the main window (`0x5bd979`), the
  control panel (`0x5bdd6b`), the Sim chooser just behind it (`0x5bdcc8`) and the version (`0x5bda91`, only with the testing
  cheats). Create-a-Sim has a panel and a chooser of its own and shows no version. Whether a part could be made goes unread.
- **A new screen size** (message `0x0dab45a0` of `cTSUIBridge`, `0x5bde34`): the last three are made anew.
- **A new area** (`0x5be178`): the scene fills the view, the panel lies along its bottom, the version in the top right corner.

**`cTSWinPersonHead`** (`src/ui/cTSWinPersonHead.{h,cpp,size.cpp}`, 0x1e0 bytes, factory `0x5c2686`, which answers the +0x16c face): a
`cTSWinSceneDBShape` that shows a Sim's head.
- **Whose head:** `SetPersonOutfit` (`0x5c2ba8`) takes the skins the person wears on the lot, with glasses and hat.
  `SetPersonHead` (`0x5c2de9`) takes the stored outfit of the character whose clothes the person wears (person data `0x77` and
  `0x78`), or the one of `SetOutfitData`. Clothes without a head go over the person's own outfit: the first in that character's
  package that suits its age and gender.
- **`AttachHead`** (`0x5c3362`) puts the skeleton in the scene, poses it by species and age, and moves the box around the "head"
  node to the middle of the view.
- **Following the cursor** (`0x5c3b16`): head and eyes turn to the cursor or to `SetLookAtPoint`'s point, smoothed. A pet's
  axes are the other way round.
- **The round window** (`0x5c26cf`): the depth is cleared to the near plane, then `cViewportBrush` (`0x5c2524`) opens a disc of 64
  sides in it by writing depth alone.

**Tests:** `tests/ui_winproc_scenegraph.cpp`, `tests/ui_win_person_head.cpp`; the head's `SetArea` is in
`tests/ui_win_scene_db_shape.cpp`.

## The game's button and bitmap window, hit only where their image is (lane 261226x, 2026-12-26)

- `cTSWinBMP` (`0x128` B, vtables `0xde2f68` and `0xde3220` at `+0xf8`, factory `0x6291e1`): a `cGZWinBMP` that copies its
  image to the target buffer (`Blt`) instead of drawing it. Its factory returns the window at `+0`.
- `cTSWinBtn` (`0x240` B, `0xde2bb0`, `0xde2bd4` at `+4`, `0xde2cac` at `+8`, factory `0x628905`, which returns the `+4`
  face): a `cGZWinBtn` whose image can also grow and shrink as the mouse comes and goes. The controls for that are
  `cITSWinBtn` (iid `0x2c3b973e`), which nothing in the game asks for, so the scaling never runs.
- **What is hit** (slot 171, `IsBufferPixelTransparent`) is a `cGZRegion` (`src/gz/cGZRegion.h`): runs of pixels by row. An
  opaque image is given a transparent colour first, everything but green, and its other pixels are solid. In a bitmap
  window with an image that has alpha, the pixels from alpha 8 of 255 on are.
- **Original bugs, kept:** a point in a region's last run is not found (`0x9ce367`), so the last run of an image is never
  hit; a bitmap window's solid part keeps what an earlier image had when the new one has alpha (`0x6292d3`); a button
  torn down with its tooltip up leaves the tooltip (`0x62909b`); a scaled image has all four states written into a buffer
  the size of one (`0x628d97`).
- `SetTriangleGradient` (`0x92f060`, `src/gz/TriangleGradient.h`): the draw context's gradient from a triangle's three
  corner colours. Only `cTSWinZoomConePyramid::Draw` uses it.
- Tests: `tests/ui_ts_win_btn_bmp.cpp`, `ui_ts_win_btn_bmp_region.cpp`, `gz_draw_triangle_gradient.cpp`.
