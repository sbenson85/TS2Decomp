#pragma once
// cTSCameraParserState (lane 261125j): the camera configuration's parser state, class 0xcb12bac8, and the commands it
// registers. The camera controller manager makes it (sg/cTSCameraControllerManager.h, through the director: the game's
// COMDirectorData lists the class twice, with the plain factory 0xb44df0 and with nTSSG::cCameraParserState's 0x357fd0, the
// one that wins), hands it its parser, runs the configuration files and applies what they defined.
//
// The camera configuration language (the files the manager's parser runs; the commands register at the parser's top level
// and again inside each camera block):
//   camera <name> [<type>]           a camera definition. With a known <type> (a registered camera type, exact case) it is
//                                    one line; without one it opens a block, which `type` must name before `end`
//                                    ("Missing or invalid camera type specification"). An unknown or class-less type:
//                                    "Unknown camera type".
//     type <type>                    the camera's type (unknown types leave it unset, caught at `end`)
//     zoom <index> "<d0 d1 ...>"     the zoom distances (appended) and the default zoom index (< their number: "Default zoom
//                                    index is higher than the number of zoom indices")
//     clip "<near...>" "<far...>"    near and far clip planes per zoom level (as many as the distances, when there are any)
//     fov "<deg...>"                 field of view per zoom level, in degrees (stored in radians)
//     pitch "<min...>" "<max...>"    minimum and maximum pitch per zoom level (degrees, as given)
//     orientation <index> "<deg...>" the headings the camera turns through, in degrees (stored in radians), and the default
//     smoothing <turn> <move>        the smoothing counts
//     slope <value>                  the pitch slope
//     wheel <value>                  the mouse wheel's zoom scale
//     constrain <a> <b> <c> <d>      the zoom ramp (four values)
//     setparam <name> <value>        a named float parameter (crc32 of the lowercased name)
//   end
// Every number is the parser's expression (EvalFloat / EvalUint), so variables and arithmetic work. A quoted list is split
// as a command line of its own. After the files run, ApplyDefinitions makes (or finds by name) the manager's controller for
// each camera and hands it the definition (cITSCameraGenericController::CopyParams, then one Update).
//
// Layout (0x30 bytes): cRZUnknown at +0, nGZCommandParser::cState at +8 (its tag 0x6d1bb1b4), the vbptr at +0xc, the two
// vectors at +0x10 / +0x1c, the face's vtordisp at +0x28 and the cITSCameraParserState face (a virtual base) at +0x2c. The
// compiler's vtables and thunks are ours; the game's (primary 0xe852c4, face 0xe852e4, vbtable 0xe85308; nTSSG's 0xdba478)
// are compared in the tests. RVAs are 1.18.0.187.
#include "gz/CommandBase.h"
#include "gz/CommandParser.h"
#include "gz/cFileParser.h" // FileString
#include "gz/cState.h"
#include "rz/RZUnknownBase.h"
#include "sg/cITSCameraParserState.h"
#include "sg/cTSCameraGenericController.h"       // ParamMap
#include "sg/cTSCameraSmoothSims1Controller.h"   // cTSCameraFloatVector, cTSCameraSims1Params

#include <cstddef>
#include <cstdint>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // the face's cIGZUnknown slots come from cRZUnknown by dominance
class cTSCameraParserState : public rz::cRZUnknown, public nGZCommandParser::cState, public virtual cITSCameraParserState {
public:
    static constexpr uint32_t kTypeId = 0x6d1bb1b4;     // the cState tag
    static constexpr uint32_t kVTable = 0xe852c4;       // the game's primary vtable (7 slots)
    static constexpr uint32_t kFaceVTable = 0xe852e4;   // the game's face vtable (9 slots)
    static constexpr uint32_t kVbTable = 0xe85308;      // {-0xc, 0x20}
    static constexpr uint32_t kDefaultControllerClass = 0x0af75334; // cTSCameraSmoothSims1Controller
    static constexpr uint32_t kDefaultControllerIid = 0xeaf75329;

    // A camera type: the name a definition may give and the controller class made for it.
    struct Type {
        nGZCommandParser::FileString mName; // +0x00
        uint32_t mClassId;                  // +0x20
    };

    // One camera's definition (0xa4 bytes): what a camera block read. It is the source the controllers' CopyParams read
    // (cTSCameraSims1Params names the same fields as the Sims 1 controller uses them; the generic one reads mParams).
    // Empty lists and zero values leave the controller's own.
    struct Def {
        nGZCommandParser::FileString mName;  // +0x00 the controller's name
        uint32_t mClassId = 0;               // +0x20 the controller class (0: no type yet)
        cTSCameraFloatVector mDistances;     // +0x24 zoom: the distances
        cTSCameraFloatVector mNearClips;     // +0x30 clip
        cTSCameraFloatVector mFarClips;      // +0x3c
        cTSCameraFloatVector mFovs;          // +0x48 fov (radians)
        cTSCameraFloatVector mMinPitches;    // +0x54 pitch (degrees)
        cTSCameraFloatVector mMaxPitches;    // +0x60
        int32_t mZoomIndex = 0;              // +0x6c zoom: the default index
        cTSCameraFloatVector mOrientations;  // +0x70 orientation (radians)
        int32_t mOrientationIndex = 0;       // +0x7c
        int32_t mSmoothing = 0;              // +0x80 smoothing
        int32_t mMoveSmoothing = 0;          // +0x84
        float mSlope = 0;                    // +0x88 slope
        float mWheel = 0;                    // +0x8c wheel
        cTSCameraFloatVector mConstrain;     // +0x90 constrain (four values)
        cTSCameraGenericController::ParamMap mParams; // +0x9c setparam: crc32 of the lowercased name -> the float's bits

        // 0xb438f0 (lane 261126n) is the game's ~Def, the implicit one: the members in reverse order (the map, the eight
        // vectors, the name). Hooked via cTSCameraParserStateAdapters::DestroyDef.
    };

    // 0xb43540 (the constructor: the tag, the vectors empty).
    cTSCameraParserState();
    // 0xb43b70 is the deleting destructor (primary slot 3): the types, the definitions, cRZUnknown's.
    ~cTSCameraParserState() override = default;

    // 0xb44df0: the plain factory (new 0x30; the face, or null).
    static cIGZUnknown *__cdecl Create();

    // Primary slots 0..2 (0xb450c0 and cRZUnknown's): the face for kIid (counted), else cRZUnknown's answer.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;
    // Primary slot 6, 0xb43fb0: the default controller class's object (asked of the director as kDefaultControllerIid).
    virtual void CreateDefaultController(void **out);

    // The face (slots 3..8; the face's thunks 0xb44e55, 0x35811c, 0x357fbb, 0x357fa8, 0x357fa0, 0x358109).
    // 0xb44e60: the base camera types (all Sims 1 cameras but Mouse, Maya and Animated); true.
    bool Init() override;
    // 0xb453d0: every controller of the manager (from the common system service) shut down; true.
    bool Shutdown() override;
    // 0xb43f80: the definitions dropped.
    void ClearDefinitions() override;
    // 0xb43dd0: each definition handed to the manager's controller of its name (made, initialised and added when none).
    void ApplyDefinitions(cITSCameraControllerManager *manager) override;
    // 0xb43bb0: a type's class (set, or a new type at the end).
    void RegisterCameraType(const char *name, uint32_t classId) override;
    // 0xb45110: the parser's state set to this, the camera block and the ten commands registered.
    void RegisterCommands(nGZCommandParser::cIBaseParser *parser) override;

    // The registered type `name` (exact length and bytes), or null.
    const Type *FindType(const char *name) const;
    // The definition the commands write: the last one. Throws cp::cError if called at top level before any `camera`
    // block (fixing the original's empty-vector back() UB, e.g. 0xb44ae0).
    Def &Current()
    {
        if (mDefs.empty()) throw nGZCommandParser::cError("No camera definition open");
        return mDefs.back();
    }

    std::vector<Def> mDefs;   // +0x10
    std::vector<Type> mTypes; // +0x1c
};
#pragma warning(pop)

static_assert(sizeof(cTSCameraParserState::Type) == 0x24, "Type: a name and a class");
static_assert(offsetof(cTSCameraParserState::Def, mClassId) == 0x20 && offsetof(cTSCameraParserState::Def, mDistances) == 0x24 &&
                  offsetof(cTSCameraParserState::Def, mNearClips) == offsetof(cTSCameraSims1Params, mZoomCurveA) &&
                  offsetof(cTSCameraParserState::Def, mFarClips) == offsetof(cTSCameraSims1Params, mZoomCurveB) &&
                  offsetof(cTSCameraParserState::Def, mFovs) == offsetof(cTSCameraSims1Params, mZoomLevels2) &&
                  offsetof(cTSCameraParserState::Def, mMinPitches) == offsetof(cTSCameraSims1Params, mZoomPitchesA) &&
                  offsetof(cTSCameraParserState::Def, mMaxPitches) == offsetof(cTSCameraSims1Params, mZoomPitchesB) &&
                  offsetof(cTSCameraParserState::Def, mZoomIndex) == offsetof(cTSCameraSims1Params, mZoomLevel) &&
                  offsetof(cTSCameraParserState::Def, mOrientations) == offsetof(cTSCameraSims1Params, mHeadings) &&
                  offsetof(cTSCameraParserState::Def, mOrientationIndex) == offsetof(cTSCameraSims1Params, mHeadingIndex) &&
                  offsetof(cTSCameraParserState::Def, mSmoothing) == offsetof(cTSCameraSims1Params, mSmoothing) &&
                  offsetof(cTSCameraParserState::Def, mMoveSmoothing) == offsetof(cTSCameraSims1Params, mMoveSmoothing) &&
                  offsetof(cTSCameraParserState::Def, mSlope) == offsetof(cTSCameraSims1Params, mPitchSlope) &&
                  offsetof(cTSCameraParserState::Def, mWheel) == offsetof(cTSCameraSims1Params, mZoomScale) &&
                  offsetof(cTSCameraParserState::Def, mConstrain) == offsetof(cTSCameraSims1Params, mZoomRamp) &&
                  offsetof(cTSCameraParserState::Def, mParams) == cTSCameraGenericController::kSourceParamsOffset &&
                  sizeof(cTSCameraParserState::Def) == 0xa4,
              "Def: the controllers' CopyParams source");
static_assert(offsetof(cTSCameraParserState, mDefs) == 0x10 && offsetof(cTSCameraParserState, mTypes) == 0x1c &&
                  sizeof(cTSCameraParserState) == 0x30,
              "cTSCameraParserState layout");

namespace nTSSG {

// The scenegraph's camera parser state (0x30 bytes, vbtable 0xdba478): the plain one with The Sims 2's camera types added.
#pragma warning(push)
#pragma warning(disable : 4250)
class cCameraParserState : public cTSCameraParserState {
public:
    static constexpr uint32_t kVbTable = 0xdba478;
    cCameraParserState() = default; // 0x357e40
    // 0x357f80 is the deleting destructor (primary slot 3; its body 0x357e90): nothing of its own, then the base's.
    ~cCameraParserState() override = default;
    // 0x357fd0: the factory the director uses (new 0x30; the face, or null).
    static cIGZUnknown *__cdecl Create();
    // 0x358050 (the face's slot 3 thunk 0x358046's body): the plain Init, then Live, Neighborhood, First, CameraMan,
    // CreateASim and Build as The Sims 2's controller classes; false when the plain Init fails.
    bool Init() override;
};
#pragma warning(pop)
static_assert(sizeof(cCameraParserState) == 0x30, "nTSSG::cCameraParserState layout");

} // namespace nTSSG

// ---- the commands -----------------------------------------------------------------------------------------------------
// Real C++ subclasses of gzcmd::cBlockCommandT / gzcmd::cCommandT. Their own slots are also hooked at their RVAs
// through cTSCameraParserStateAdapters for any remaining game-vtable callers in tests/image.
namespace nTSCameraParser {

// `camera <name> [<type>]` (game vtable 0xe85340, a cBlockCommand, cTSCameraParserState *mState, and one unidentified word, 0x48 bytes).
class cDefCameraCommand : public gzcmd::cBlockCommand {
public:
    static constexpr uint32_t kVTable = 0xe85340;
    cTSCameraParserState *State() const { return mState; }
    // Slot 3, 0xb45040: cBlockCommand's, the state, and a `type` command added to the block.
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override;
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0xb442f0
    const char *GetName() override;                             // slot 5, 0xb44f30: "camera"
    void EndBlock() override;                                   // slot 9, 0xb44fd0
    ~cDefCameraCommand() override = default;                    // slot 12, 0xb43b50 (shared)
    cTSCameraParserState *mState = nullptr;                     // +0x40
    // UNKNOWN: +0x44; never read in cDefCameraCommand (0xb442f0..0xb45040) and never written by the original.
    uint32_t mUnidentified44 = 0;
};
static_assert(sizeof(cDefCameraCommand) == 0x48, "cDefCameraCommand size");

// The plain commands' base (16 bytes): slot 3 0xb45010, shared by the eleven (and only by them).
class cCameraCommand : public gzcmd::cCommand {
public:
    cTSCameraParserState *State() const { return mState; }
    // Slot 3: the parser (cCommand's), then the state (null stays null).
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // 3, 0xb45010
    ~cCameraCommand() override = default;                                          // 9, 0x247a60
    cTSCameraParserState *mState = nullptr;                                        // +0x0c
};
static_assert(sizeof(cCameraCommand) == 0x10, "cCameraCommand size");

#define TS_CAMERA_COMMAND(cls, vtable)                                                                                    \
    class cls : public cCameraCommand {                                                                                   \
    public:                                                                                                               \
        static constexpr uint32_t kVTable = vtable;                                                                       \
        void Execute(nGZCommandParser::cIArguments *args) override;                                                       \
        const char *GetName() override;                                                                                   \
    }

TS_CAMERA_COMMAND(cTypeCommand, 0xe85314);        // type        Execute 0xb44be0, GetName 0xb44fa0
TS_CAMERA_COMMAND(cZoomCommand, 0xe853bc);        // zoom        0xb44ce0, 0xb44fc0
TS_CAMERA_COMMAND(cFOVCommand, 0xe85430);         // fov         0xb44560, 0xb44f40
TS_CAMERA_COMMAND(cClipCommand, 0xe8548c);        // clip        0xb43fd0, 0xb44f10
TS_CAMERA_COMMAND(cPitchCommand, 0xe8552c);       // pitch       0xb447f0, 0xb44f60
TS_CAMERA_COMMAND(cOrientationCommand, 0xe855d0); // orientation 0xb44680, 0xb44f50
TS_CAMERA_COMMAND(cSmoothingCommand, 0xe85634);   // smoothing   0xb44b50, 0xb44f90
TS_CAMERA_COMMAND(cSlopeCommand, 0xe8566c);       // slope       0xb44ae0, 0xb44f80
TS_CAMERA_COMMAND(cWheelCommand, 0xe856a0);       // wheel       0xb44c70, 0xb44fb0
TS_CAMERA_COMMAND(cConstrainCommand, 0xe856d4);   // constrain   0xb441b0, 0xb44f20
TS_CAMERA_COMMAND(cSetParamCommand, 0xe8570c);    // setparam    0xb449d0, 0xb44f70

#undef TS_CAMERA_COMMAND

} // namespace nTSCameraParser

struct cTSCameraParserStateAdapters {
    static void __fastcall DestroyDef(cTSCameraParserState::Def *def, void *) { def->~Def(); }
    static void __fastcall DefSetContext(nTSCameraParser::cDefCameraCommand *self, void *,
                                         nGZCommandParser::cIBaseParser *parser, void *state);
    static void __fastcall DefExecute(nTSCameraParser::cDefCameraCommand *self, void *,
                                      nGZCommandParser::cIArguments *args);
    static const char *__fastcall DefGetName(nTSCameraParser::cDefCameraCommand *self, void *);
    static void __fastcall DefEndBlock(nTSCameraParser::cDefCameraCommand *self, void *);
    static void __fastcall CmdSetContext(nTSCameraParser::cCameraCommand *self, void *,
                                         nGZCommandParser::cIBaseParser *parser, void *state);
    template <class Cmd>
    static void __fastcall CmdExecute(Cmd *self, void *, nGZCommandParser::cIArguments *args)
    {
        [[msvc::forceinline_calls]] self->Cmd::Execute(args);
    }
    template <class Cmd>
    static const char *__fastcall CmdGetName(Cmd *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Cmd::GetName();
    }
};
