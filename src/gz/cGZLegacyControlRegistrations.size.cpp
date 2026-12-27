// cGZLegacyControl's window-class registrations (lane ME, foundations F6 part 1): src/gz/cGZLegacyControlRegistrations.h.
// Built for size, as the game's. Each registration fills the shared script vocabulary (the class's script name, type
// name and property names, each with an id) and, for a window class that has a handler, the types and handlers tables.
// The names are image strings, read by RVA; the original calls them in the order the first constructor runs them.
#include "gz/cGZLegacyControlRegistrations.h"

#include "gz/cGZLegacyControl.h"
#include "gz/cGZLegacyHandlers.h"

namespace {

// One vocabulary entry: the script name and its id.
struct LegacyName {
    const char *text;
    uint32_t id;
};

// One registration: its `count` vocabulary entries, the tables' entries added after the first `leading` of them (none
// without a handler: the common names), the class id (types table key), the type id (the handlers table's key and the
// types table's value) and the class's handler.
struct LegacyRegistration {
    const LegacyName *names;
    uint32_t count;
    uint32_t leading;
    uint32_t classId;
    uint32_t typeId;
    LegacyHandler handler = nullptr;
};

void AddNames(cIGZScriptVocab *vocab, const LegacyName *names, uint32_t from, uint32_t to)
{
    for (uint32_t i = from; i < to; ++i) {
        LegacyText text;
        text.mText.FromChar(names[i].text);
        vocab->AddId(*text.mText.AsInterface(), names[i].id);
    }
}

// The tables are the game's std::maps (MSVC 14.40, the same layout as ours), filled in place: a node ours allocates is
// freed by the game's destructor through the same process heap. An existing key keeps its value (try_emplace).
void Register(const LegacyRegistration &registration)
{
    cIGZScriptVocab *const vocab = ts2_rva_10e6890;
    AddNames(vocab, registration.names, 0, registration.leading);
    if (registration.handler) {
        ts2_rva_10e6894.try_emplace(registration.typeId, registration.handler);
        ts2_rva_10e689c.try_emplace(registration.classId, registration.typeId);
    }
    AddNames(vocab, registration.names, registration.leading, registration.count);
}

// clsid (original 0x85e431)
constexpr LegacyName kCommonNames[] = {
    {"clsid", 0xffffffff},
    {"iid", 0xfffffffe},
    {"yes", 0x1},
    {"true", 0x1},
    {"no", 0x0},
    {"false", 0x0},
    {"on", 0x1},
    {"off", 0x0},
    {"GZWin", 0xe2ba00ee},
    {"id", 0x100},
    {"area", 0x101},
    {"pos", 0x102},
    {"size", 0x103},
    {"fillcolor", 0x104},
    {"caption", 0x105},
    {"captionres", 0x106},
    {"transparent", 0x107},
    {"font", 0xf000},
    {"bkgcolor", 0xf001},
    {"forecolor", 0xf002},
    {"notify", 0xf003},
    {"gutters", 0xf004},
    {"style", 0xf005},
    {"left", 0xf006},
    {"right", 0xf007},
    {"center", 0xf008},
    {"flat", 0xf009},
    {"normal", 0xf00a},
    {"sunken", 0xf00b},
    {"raised", 0xf00c},
    {"fill", 0xf00d},
    {"nofill", 0xf00e},
    {"colorfontnormal", 0xf00f},
    {"colorfontdisabled", 0xf010},
    {"colorfonthilited", 0xf011},
    {"colorfontnormalbkg", 0xf012},
    {"colorfontdisabledbkg", 0xf013},
    {"colorfonthilitedbkg", 0xf014},
    {"align", 0xf015},
    {"image", 0xf016},
    {"imagetype", 0xf017},
    {"imagerect", 0xf018},
    {"outline", 0xf019},
    {"comments", 0x108},
    {"commentslmd", 0x109},
    {"commentsrmd", 0x10a},
    {"commentslmu", 0x10b},
    {"commentsrmu", 0x10c},
    {"commentsmm", 0x10d},
    {"commentsku", 0x10e},
    {"commentskd", 0x10f},
    {"winflag_visible", 0xf01a},
    {"winflag_enabled", 0xf01b},
    {"winflag_moveable", 0xf01c},
    {"winflag_sizeable", 0xf01d},
    {"winflag_sortable", 0xf01e},
    {"winflag_pbuff", 0xf01f},
    {"winflag_pbufftrans", 0xf020},
    {"winflag_pbufferase", 0xf021},
    {"winflag_pbuffvid", 0xf022},
    {"winflag_alphablend", 0xf026},
    {"winflag_premulalpha", 0xf027},
    {"winflag_mousetrans", 0xf023},
    {"winflag_ignoremouse", 0xf024},
    {"winflag_acceptfocus", 0xf025},
    {"winflag_delayedplot", 0xf028},
    {"winflag_container", 0xf029},
    {"winflag_fadeeffects", 0xf02a},
    {"winflag_relativeright", 0xf02b},
    {"winflag_relativewidth", 0xf02c},
    {"winflag_relativebottom", 0xf02d},
    {"winflag_relativeheight", 0xf02e},
    {"wparam", 0x110},
};
constexpr LegacyRegistration kCommonNamesReg = {kCommonNames, 73, 73, 0, 0};

// GZWinFlatRect (original 0x86024e)
constexpr LegacyName kFlatRect[] = {
    {"GZWinFlatRect", 0xc2afa76e},
    {"IGZWinFlatRect", 0xc2afa76f},
    {"colorleft", 0x200},
    {"colortop", 0x201},
    {"colorright", 0x202},
    {"colorbottom", 0x203},
    {"top", 0x204},
    {"bottom", 0x205},
    {"all", 0x206},
    {"lrb", 0x207},
    {"trb", 0x208},
};
constexpr LegacyRegistration kFlatRectReg = {kFlatRect, 11, 2, 0xc2afa76e, 0xc2afa76f, &ApplyFlatRectProperties};

// GZWinText (original 0x86249d)
constexpr LegacyName kText[] = {
    {"GZWinText", 0x592},
    {"IGZWinText", 0x212cdc1f},
    {"wrapped", 0x300},
    {"opaque", 0x301},
    {"defcolor", 0x302},
    {"dbgdrawarea", 0x303},
    {"autofit", 0x304},
    {"lefttop", 0x0},
    {"leftcenter", 0x1},
    {"leftbottom", 0x2},
    {"centertop", 0x3},
    {"center", 0x4},
    {"centerbottom", 0x5},
    {"righttop", 0x6},
    {"rightcenter", 0x7},
    {"rightbottom", 0x8},
    {"textoffsets", 0x305},
};
constexpr LegacyRegistration kTextReg = {kText, 17, 2, 0x592, 0x212cdc1f, &ApplyTextProperties};

// GZWinTextEdit (original 0x86288d)
constexpr LegacyName kTextEdit[] = {
    {"GZWinTextEdit", 0x231a1c58},
    {"IGZWinTextEdit", 0x231a1c57},
    {"editable", 0x400},
    {"hscrollbar", 0x401},
    {"vscrollbar", 0x402},
    {"caretvisible", 0x403},
    {"allowinsert", 0x404},
    {"allowundo", 0x405},
    {"singleline", 0x406},
    {"caretcolor", 0x407},
    {"highlightcolor", 0x408},
    {"maxtext", 0x409},
    {"maxglyphs", 0x40a},
    {"initvalue", 0x40b},
    {"outlinecolor", 0x40c},
    {"overwrite", 0x40d},
    {"insertindex", 0x40e},
    {"insertpos", 0x40f},
    {"caretperiod", 0x410},
    {"maxundo", 0x411},
    {"hscrollimage", 0x414},
    {"hscrollimageRect", 0x415},
    {"vscrollimage", 0x412},
    {"vscrollimageRect", 0x413},
    {"notifyonreturn", 0x416},
    {"notifyonchange", 0x417},
    {"notifyonlostfocus", 0x418},
    {"enableclipboard", 0x419},
    {"passwordmode", 0x41a},
    {"prompt", 0x41b},
    {"promptres", 0x41c},
};
constexpr LegacyRegistration kTextEditReg = {kTextEdit, 31, 2, 0x231a1c58, 0x231a1c57, &ApplyTextEditProperties};

// GZWinListBox (original 0x861263)
constexpr LegacyName kListBox[] = {
    {"GZWinListBox", 0x598},
    {"IGZWinListBox", 0x4132242b},
    {"scrollbargutters", 0x500},
    {"initselection", 0x501},
    {"sort", 0x503},
    {"drop", 0x504},
    {"setlinevisible", 0x505},
    {"setlineontop", 0x506},
    {"listelement", 0x502},
};
constexpr LegacyRegistration kListBoxReg = {kListBox, 9, 2, 0x598, 0x4132242b, &ApplyListBoxProperties};

// GZWinCombo (original 0x85e28d)
constexpr LegacyName kCombo[] = {
    {"GZWinCombo", 0x59b},
    {"IGZWinCombo", 0x412ce496},
    {"combodownarrowimage", 0x800},
    {"combodownarrowrect", 0x801},
    {"combodowncolor", 0x802},
    {"buttongutter", 0x803},
};
constexpr LegacyRegistration kComboReg = {kCombo, 6, 2, 0x59b, 0x412ce496, &ApplyComboProperties};

// GZWinBtn (original 0x85dba9)
constexpr LegacyName kButton[] = {
    {"GZWinBtn", 0x22ecfc47},
    {"IGZWinBtn", 0x8810},
    {"toggle", 0xa00},
    {"triggerondown", 0xa01},
    {"showcaption", 0xa02},
    {"autosize", 0xa03},
    {"wrapcaption", 0xa04},
    {"shiftcaption", 0xa05},
    {"tips", 0xa06},
    {"tipsdelay", 0xa07},
    {"tipstimeout", 0xa08},
    {"label", 0xa09},
    {"standard", 0xa0a},
    {"standardfixed", 0xa0b},
    {"togglebtn", 0xa0c},
    {"togglebtnfixed", 0xa0d},
    {"checkbox", 0xa0e},
    {"radiobtn", 0xa0f},
    {"tiptext", 0xa10},
    {"tipoffsets", 0xa11},
    {"tipres", 0xa12},
    {"noimage", 0xa13},
    {"standardhilite", 0xa14},
    {"standardhilitefixed", 0xa15},
    {"radiocheckall", 0xa16},
    {"radio", 0xa17},
    {"tipflag", 0xa18},
    {"btnclicksnd", 0xa19},
    {"btnupsnd", 0xa1a},
    {"radiocheck", 0xa1b},
};
constexpr LegacyRegistration kButtonReg = {kButton, 30, 2, 0x22ecfc47, 0x8810, &ApplyButtonProperties};

// GZWinBMP (original 0x85da3d)
constexpr LegacyName kBitmap[] = {
    {"GZWinBMP", 0x82fe68c4},
    {"IGZWinBMP", 0xc12cea13},
    {"alpha", 0xb00},
    {"transparentbkg", 0xb01},
    {"edgeimage", 0xb02},
};
constexpr LegacyRegistration kBitmapReg = {kBitmap, 5, 2, 0x82fe68c4, 0xc12cea13, &ApplyBitmapProperties};

// GZWinSlider (original 0x861fd1)
constexpr LegacyName kSlider[] = {
    {"GZWinSlider", 0x21325208},
    {"IGZWinSlider", 0x21325207},
    {"minmaxvalue", 0xc00},
    {"direction", 0xc01},
    {"horizontal", 0xc02},
    {"vertical", 0xc03},
};
constexpr LegacyRegistration kSliderReg = {kSlider, 6, 2, 0x21325208, 0x21325207, &ApplySliderProperties};

// GZWinScrollbar (original 0x861e67)
constexpr LegacyName kScrollbar[] = {
    {"GZWinScrollbar", 0x61325a2e},
    {"IGZWinScrollbar", 0x61325a2d},
    {"pagesize", 0xd00},
    {"linesize", 0xd01},
    {"linepagecount", 0xd02},
};
constexpr LegacyRegistration kScrollbarReg = {kScrollbar, 5, 2, 0x61325a2e, 0x61325a2d, &ApplyScrollbarProperties};

// GZWinLineInput (original 0x860f01)
constexpr LegacyName kLineInput[] = {
    {"GZWinLineInput", 0x21335c5a},
    {"IGZWinLineInput", 0x21335c59},
    {"filled", 0xe00},
    {"outline3d", 0xe01},
    {"outline3dex", 0xe02},
    {"colorlt", 0xe03},
    {"colorrb", 0xe04},
    {"colorltinside", 0xe05},
    {"colorrbinside", 0xe06},
    {"fillcolorhilite", 0xe07},
    {"fillalphahilite", 0xe08},
    {"caretpos", 0xe09},
    {"charlimit", 0xe0a},
    {"selection", 0xe0b},
};
constexpr LegacyRegistration kLineInputReg = {kLineInput, 14, 2, 0x21335c5a, 0x21335c59, &ApplyLineInputProperties};

// GZWinOptGrp (original 0x8614af)
constexpr LegacyName kOptionGroup[] = {
    {"GZWinOptGrp", 0xa1336cc1},
    {"IGZWinOptGrp", 0xa1336cc0},
    {"maincaption", 0xf00},
    {"itemcaption", 0xf01},
    {"drawfill", 0xf02},
    {"labelfont", 0xf03},
    {"buttonfont", 0xf04},
    {"labelfontcolornormal", 0xf05},
    {"labelfontcolordisabled", 0xf06},
    {"buttonfontcolornormal", 0xf07},
    {"buttonfontcolorhilited", 0xf08},
    {"buttonfontcolordisabled", 0xf09},
    {"captiontextresid", 0xf0a},
    {"backimage", 0xf0b},
    {"autofilltype", 0xf0c},
    {"option", 0xf0d},
    {"automatic", 0xf0e},
    {"manual", 0xf0f},
    {"autofillsize", 0xf10},
    {"optionmoveto", 0xf11},
    {"optionsetsize", 0xf12},
};
constexpr LegacyRegistration kOptionGroupReg = {kOptionGroup, 21, 2, 0xa1336cc1, 0xa1336cc0, &ApplyOptionGroupProperties};

// GZWinSpinner (original 0x862173)
constexpr LegacyName kSpinner[] = {
    {"GZWinSpinner", 0x612ce0c4},
    {"IGZWinSpinner", 0x612ce0c3},
    {"digits", 0x1000},
    {"autonumber", 0x1001},
    {"autonumbercomma", 0x1002},
    {"autonumbercurrency", 0x1003},
    {"minmax", 0x1004},
    {"stepsize", 0x1005},
    {"coloroutline", 0x1006},
    {"coloroutlinel", 0x1007},
    {"coloroutlinet", 0x1008},
    {"coloroutliner", 0x1009},
    {"coloroutlineb", 0x100a},
};
constexpr LegacyRegistration kSpinnerReg = {kSpinner, 13, 2, 0x612ce0c4, 0x612ce0c3, &ApplySpinnerProperties};

// GZWinOutline (original 0x861999)
constexpr LegacyName kOutline[] = {
    {"GZWinOutline", 0x4303e5b6},
    {"IGZWinOutline", 0xe303e5ae},
    {"colordark", 0x1100},
    {"colorlight", 0x1101},
    {"node", 0x1102},
};
constexpr LegacyRegistration kOutlineReg = {kOutline, 5, 2, 0x4303e5b6, 0xe303e5ae, &ApplyOutlineProperties};

// GZWinTextTicker (original 0x862fa9)
constexpr LegacyName kTextTicker[] = {
    {"GZWinTextTicker", 0xe32f0b31},
    {"IGZWinTextTicker", 0x32f0b3c},
    {"speed", 0x1200},
    {"frequency", 0x1201},
    {"message", 0x1202},
};
constexpr LegacyRegistration kTextTickerReg = {kTextTicker, 5, 2, 0xe32f0b31, 0x32f0b3c, &ApplyTextTickerProperties};

// GZWinFileBrowser (original 0x85f31a)
constexpr LegacyName kFileBrowser[] = {
    {"GZWinFileBrowser", 0x1aa52ea4},
    {"IGZWinFileBrowser", 0x3aa52e64},
    {"defaultpath", 0x1301},
    {"backdir", 0x1302},
    {"dir", 0x1303},
    {"file", 0x1304},
    {"defaultselectiontype", 0x1305},
    {"defaultselectionname", 0x1306},
    {"defaultselectionextension", 0x1307},
    {"bynameascending", 0x1308},
    {"bynamedescending", 0x1309},
    {"byextensionascending", 0x130a},
    {"byextensiondescending", 0x130b},
    {"filesortprimary", 0x130c},
    {"filesortsecondary", 0x130d},
    {"topascending", 0x130e},
    {"topdescending", 0x130f},
    {"bottomascending", 0x1310},
    {"bottomdescending", 0x1311},
    {"directorysort", 0x1312},
    {"icon", 0x1313},
    {"name", 0x1314},
    {"extension", 0x1315},
    {"empty", 0x1316},
    {"unused", 0x1317},
    {"default", 0x1318},
    {"column1data", 0x1319},
    {"column2data", 0x131a},
    {"column3data", 0x131b},
    {"filenamefont", 0x131c},
    {"filenameforegroundcolor", 0x131d},
    {"filenamebackgroundcolor", 0x131e},
    {"filenameforegroundcolordisabled", 0x131f},
    {"filenamebackgroundcolordisabled", 0x1320},
    {"filenameforegroundcolorhilited", 0x1321},
    {"filenamebackgroundcolorhilited", 0x1322},
    {"filenamealignment", 0x1323},
    {"fileextensionfont", 0x1324},
    {"fileextensionforegroundcolor", 0x1325},
    {"fileextensionbackgroundcolor", 0x1326},
    {"fileextensionforegroundcolordisabled", 0x1327},
    {"fileextensionbackgroundcolordisabled", 0x1328},
    {"fileextensionforegroundcolorhilited", 0x1329},
    {"fileextensionbackgroundcolorhilited", 0x132a},
    {"fileextensionalignment", 0x132b},
    {"drivenamefont", 0x132c},
    {"drivenameforegroundcolor", 0x132d},
    {"drivenamebackgroundcolor", 0x132e},
    {"drivenameforegroundcolordisabled", 0x132f},
    {"drivenamebackgroundcolordisabled", 0x1330},
    {"drivenameforegroundcolorhilited", 0x1331},
    {"drivenamebackgroundcolorhilited", 0x1332},
    {"drivenamealignment", 0x1333},
    {"iconcolumnwidth", 0x1334},
    {"extensioncolumnwidth", 0x1335},
    {"rowheight", 0x1336},
    {"linegridenabled", 0x1337},
    {"linegridcolor", 0x1338},
    {"columngridenabled", 0x1339},
    {"columngridcolor", 0x133a},
    {"highlightcolorforeground", 0x133b},
    {"highlightcolorbackground", 0x133c},
    {"backdirtext", 0x133d},
    {"drivelistsize", 0x133e},
    {"backgroundcolor", 0x133f},
    {"backgroundimage", 0x1340},
    {"backgroundtransparent", 0x1341},
    {"filter", 0x1342},
};
constexpr LegacyRegistration kFileBrowserReg = {kFileBrowser, 68, 2, 0x1aa52ea4, 0x3aa52e64, &ApplyFileBrowserProperties};

// GZWinTreeView (original 0x863115)
constexpr LegacyName kTreeView[] = {
    {"GZWinTreeView", 0x3ae8bae1},
    {"IGZWinTreeView", 0x3ae8bad2},
    {"displayroot", 0x1401},
    {"displaynodeicons", 0x1402},
    {"displaytreelines", 0x1403},
    {"multiselect", 0x1404},
    {"icongutter", 0x1405},
    {"minmaxboxsize", 0x1406},
    {"roottext", 0x1407},
    {"rooticon", 0x1408},
    {"rooticonselected", 0x1409},
    {"rooticonexpanded", 0x140a},
    {"rooticonexpandedselected", 0x140b},
    {"rootcolorforeground", 0x140c},
    {"rootcolorbackground", 0x140d},
    {"rootcolorforegroundhilited", 0x140e},
    {"rootcolorbackgroundhilited", 0x140f},
    {"rootfont", 0x1410},
    {"rootexpanded", 0x1411},
    {"rootselected", 0x1412},
};
constexpr LegacyRegistration kTreeViewReg = {kTreeView, 20, 2, 0x3ae8bae1, 0x3ae8bad2, &ApplyTreeViewProperties};

// GZWinFolders (original 0x860508)
constexpr LegacyName kFolders[] = {
    {"GZWinFolders", 0x78e8055},
    {"IGZWinFolders", 0xa13351b8},
};
constexpr LegacyRegistration kFoldersReg = {kFolders, 2, 2, 0x78e8055, 0xa13351b8, &ApplyFoldersProperties};

// GZWinGrid (original 0x8605b7)
constexpr LegacyName kGrid[] = {
    {"GZWinGrid", 0xdaa6b9bf},
    {"IGZWinGrid", 0xdaa6b9be},
    {"fontcolor", 0x1601},
    {"textalign", 0x1602},
    {"textwrapping", 0x1603},
    {"olinecolor", 0x1604},
    {"selrule", 0x1605},
    {"maxselcount", 0x1606},
    {"dcolwidth", 0x1607},
    {"drowheight", 0x1608},
    {"enablehdr", 0x1609},
    {"colhdrsz", 0x160a},
    {"rowhdrsz", 0x160b},
    {"fnone", 0x160c},
    {"fedit", 0x160d},
    {"fhscroll", 0x160e},
    {"fvscroll", 0x160f},
    {"fcolheading", 0x1610},
    {"frowheading", 0x1611},
    {"fcolgrid", 0x1612},
    {"frowgrid", 0x1613},
    {"finsmode", 0x1614},
    {"fopqbkgnd", 0x1615},
    {"fdoutline", 0x1616},
    {"fdgridoutline", 0x1617},
    {"fcellwrap", 0x1618},
    {"fallownosel", 0x1619},
    {"ffixcolcnt", 0x161a},
    {"ffixrowcnt", 0x161b},
    {"fdpastlastcol", 0x161c},
    {"fdpastlastrow", 0x161d},
    {"fcelloverlap", 0x161e},
    {"fdrpdnmenu", 0x161f},
    {"fhlcelldata", 0x1620},
    {"fdefault", 0x1621},
    {"fall", 0x1622},
    {"colgridclr", 0x1623},
    {"rowgridclr", 0x1624},
    {"wingridcell", 0x1625},
    {"wingridrow", 0x1627},
    {"wingridcol", 0x1626},
};
constexpr LegacyRegistration kGridReg = {kGrid, 41, 2, 0xdaa6b9bf, 0xdaa6b9be, &ApplyGridProperties};

// GZWinCustom (original 0x85f26b)
constexpr LegacyName kCustom[] = {
    {"GZWinCustom", 0x478d1e6f},
    {"IGZWinCustom", 0x678d1e84},
};
constexpr LegacyRegistration kCustomReg = {kCustom, 2, 2, 0x478d1e6f, 0x678d1e84, &ApplyCustomProperties};

// GZWinScrollbar2 (original 0x861b05)
constexpr LegacyName kScrollbar2[] = {
    {"GZWinScrollbar2", 0x4b42da5d},
    {"IGZWinScrollbar2", 0x4b42da53},
    {"orientation", 0x1700},
    {"value", 0x1701},
    {"minvalue", 0x1702},
    {"maxvalue", 0x1703},
    {"visiblerange", 0x1704},
    {"pageoverlap", 0x1705},
    {"increment", 0x1706},
    {"arrowsimage", 0x1707},
    {"containerimage", 0x1708},
    {"thumbimage", 0x1709},
    {"horizontal", 0xc02},
    {"vertical", 0xc03},
};
constexpr LegacyRegistration kScrollbar2Reg = {kScrollbar2, 14, 2, 0x4b42da5d, 0x4b42da53, &ApplyScrollbar2Properties};

// SC3WinGen (original 0x8635c7)
constexpr LegacyName kGen[] = {
    {"SC3WinGen", 0x4386d516},
    {"GZWinGen", 0x4386d516},
    {"IGZWinGen", 0x5386d516},
    {"userdata", 0x10000},
    {"blttype", 0x10001},
    {"tiled", 0x0},
    {"edge", 0x2},
    {"divider", 0x10002},
    {"bluebar", 0x10003},
    {"moveable", 0x10004},
    {"sizeable", 0x10005},
    {"defaultkeys", 0x10006},
    {"closevisible", 0x10007},
    {"gobackvisible", 0x10008},
    {"minmaxvisible", 0x10009},
    {"closedisabled", 0x1000a},
    {"gobackdisabled", 0x1000b},
    {"minmaxdisabled", 0x1000c},
    {"titlebar", 0x1000d},
    {"paint", 0x1000e},
    {"sidebar", 0x1000f},
};
constexpr LegacyRegistration kGenReg = {kGen, 21, 3, 0x4386d516, 0x5386d516, &ApplyGenProperties};

} // namespace

bool __cdecl ApplyCustomProperties(ifaces::cIGZWin *, cGZScriptAttributes *, bool) { return false; }

// 0x85e431 (clsid)
void __cdecl RegisterCommonNames() { Register(kCommonNamesReg); }

// 0x86024e (GZWinFlatRect)
void __cdecl RegisterFlatRect() { Register(kFlatRectReg); }

// 0x86249d (GZWinText)
void __cdecl RegisterText() { Register(kTextReg); }

// 0x86288d (GZWinTextEdit)
void __cdecl RegisterTextEdit() { Register(kTextEditReg); }

// 0x861263 (GZWinListBox)
void __cdecl RegisterListBox() { Register(kListBoxReg); }

// 0x85e28d (GZWinCombo)
void __cdecl RegisterCombo() { Register(kComboReg); }

// 0x85dba9 (GZWinBtn)
void __cdecl RegisterButton() { Register(kButtonReg); }

// 0x85da3d (GZWinBMP)
void __cdecl RegisterBitmap() { Register(kBitmapReg); }

// 0x861fd1 (GZWinSlider)
void __cdecl RegisterSlider() { Register(kSliderReg); }

// 0x861e67 (GZWinScrollbar)
void __cdecl RegisterScrollbar() { Register(kScrollbarReg); }

// 0x860f01 (GZWinLineInput)
void __cdecl RegisterLineInput() { Register(kLineInputReg); }

// 0x8614af (GZWinOptGrp)
void __cdecl RegisterOptionGroup() { Register(kOptionGroupReg); }

// 0x862173 (GZWinSpinner)
void __cdecl RegisterSpinner() { Register(kSpinnerReg); }

// 0x861999 (GZWinOutline)
void __cdecl RegisterOutline() { Register(kOutlineReg); }

// 0x862fa9 (GZWinTextTicker)
void __cdecl RegisterTextTicker() { Register(kTextTickerReg); }

// 0x85f31a (GZWinFileBrowser)
void __cdecl RegisterFileBrowser() { Register(kFileBrowserReg); }

// 0x863115 (GZWinTreeView)
void __cdecl RegisterTreeView() { Register(kTreeViewReg); }

// 0x860508 (GZWinFolders)
void __cdecl RegisterFolders() { Register(kFoldersReg); }

// 0x8605b7 (GZWinGrid)
void __cdecl RegisterGrid() { Register(kGridReg); }

// 0x85f26b (GZWinCustom)
void __cdecl RegisterCustom() { Register(kCustomReg); }

// 0x861b05 (GZWinScrollbar2)
void __cdecl RegisterScrollbar2() { Register(kScrollbar2Reg); }

// 0x8635c7 (SC3WinGen)
void __cdecl RegisterGen() { Register(kGenReg); }
