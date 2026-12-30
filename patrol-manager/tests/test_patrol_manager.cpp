// The tests of the Patrol manager: the park map (src/game/ui/ui_2dmap.cpp: its panel, its messages and its drawing) and the
// mod's list of staff and zones (src/game/ui/PatrolManager.cpp), with the mod off and on. The windows, the staff, the files
// and the drawing are fakes here.
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "Advisor.h"
#include "AdvisorScoring.h"
#include "CellBase.h"
#include "Debug.h"
#include "DrawRenderClasses.h"
#include "DrawState.h"
#include "FS_Online.h"
#include "FS_UserInfo.h"
#include "Game.h"
#include "InterfaceFont.h"
#include "InterfaceWindow.h"
#include "LLCellSystem.h"
#include "Light.h"
#include "Main.h"
#include "MainWindowCallback.h"
#include "MapWho.h"
#include "PatrolManager.h"
#include "TPCamera.h"
#include "TPCoaster.h"
#include "TPEngine.h"
#include "TPGlobals.h"
#include "TPMain.h"
#include "TPSettings.h"
#include "TPString.h"
#include "TbDynamicStringTemplate.h"
#include "TbITable.h"
#include "TbPixFmt.h"
#include "TbTList.h"
#include "TbVTag.h"
#include "Text.h"
#include "ThingReceivers.h"
#include "UI_Base.h"
#include "World.h"
#include "mods.h"
#include "platform/arena.h"
#include "platform/macdoze.h"
#include "tb_mapzoom.h"
#include "tb_resource_display.h"
#include "tb_texturecache.h"
#include "ui_DrawObject.h"
#include "ui_controls.h"
#include "ui_main.h"
#include "ui_tooltip.h"

namespace tpw::mods {
void SwitchOn_patrol_manager(Hooks& hooks);   // patrol_manager.cpp; the launcher's catalog declares it too
}

namespace {

int gFailures = 0;

void Check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++gFailures;
}

constexpr int32_t kBase = 0x6f000, kToggle = kBase, kTitle = kBase + 1, kPrevKind = kBase + 2, kNextKind = kBase + 3;
constexpr int32_t kZoneText = kBase + 4, kPageText = kBase + 5, kPrevZone = kBase + 7, kNextZone = kBase + 8;
constexpr int32_t kPrevPage = kBase + 9, kRow = kBase + 10, kNextPage = kBase + 18, kNewZone = kBase + 20;
constexpr int32_t kRedraw = kBase + 21, kAssign = kBase + 22, kFree = kBase + 23, kDelete = kBase + 24, kCloseList = kBase + 25;
constexpr int32_t kPane = kBase + 30, kMapTitle = 0x991, kMapArea = 0x992;
constexpr int32_t kMove = 0x10003, kRelease = 0x10004, kPress = 0x10005, kClick = 0x10006;
constexpr int32_t kDown = 0x1000a, kUp = 0x1000b, kEscape = 0x1b, kTab = 9;
constexpr int32_t kMechanic = 4, kCleaner = 5, kEntertainer = 7, kScientist = 8;
const std::string kFile = "users/Hal/patrol-zones.txt", kNewFile = kFile + ".new";
const std::string kUnsaved = "The zone numbers could not be saved. Your staff keep their areas.";

// What reached the game's own code: the map, the camera and the game.
std::vector<std::string> gEvents;
void Event(const std::string& what) { gEvents.push_back(what); }
std::string Events() {
    std::string all;
    for (const std::string& event : gEvents) all += (all.empty() ? "" : " ") + event;
    gEvents.clear();
    return all;
}

std::map<const InterfaceWindow*, std::string> gTexts;
struct Post { InterfaceWindow* window; int32_t message, a, b; };
std::vector<Post> gPosts;
int gLive;               // how many windows there are, the game's own not counted

std::map<const InterfaceWindow*, int32_t> gStates;       // a button's own state: 1 for the selected row
std::map<const void*, std::u16string> gNames;            // the staff
std::map<std::string, std::string> gFiles;               // the disk
bool gShortWrite, gRefuseMove, gRefuseOpen;
int gWrites;
struct Box { int32_t x0, y0, x1, y1; };
std::vector<Box> gOutlines;                              // the frames the map drew last with the original's function
constexpr int32_t kPicture = 512, kSpare = 8;            // the picture's size, and pixels beside each row that are not the picture's
constexpr uint32_t kNothing = 0x224466;
constexpr uint32_t kYellow = 0xffff00, kRed = 0xff4444, kViolet = 0xcc66ff, kLightBlue = 0x44eeee, kOrange = 0xff9933, kWhite = 0xffffff, kBlue = 0x4488ff;
uint16_t gPixels[kPicture][kPicture + kSpare];           // the map's picture in its real format, 4 bits a colour; its rows go up the screen
const char* const* gJobs;                                // the game's table of staff names
std::map<const void*, std::pair<float, float>> gPlaces;  // where the staff are, in cells
int gUpdates;
bool gLegal = true;
int32_t gMapSize = 128;
uint32_t gTicks = 100000;
void* gStatusPanel;                                      // the thing whose panel was opened last
alignas(16) uint8_t gFont[1024];
alignas(16) uint8_t gArtwork[1024];

std::string Narrow(const char16_t* text) {
    std::string all;
    for (; text != nullptr && *text != 0; ++text) all += static_cast<char>(*text);
    return all;
}

int32_t Tell(InterfaceWindow* window, int32_t message, int32_t a, int32_t b) {
    return window->mCallback == nullptr ? window->CallDefaultWindowHandler(message, a, b) : window->mCallback(window, message, a, b);
}

// The window's end as ~InterfaceWindow makes it: it hears of it first, then its children.
void Remove(InterfaceWindow* window) {
    window->mDestroying = 1;
    Tell(window, 0x14, 0, 0);
    for (InterfaceWindow* child = window->mChild; child != nullptr; child = child->mNext) {
        if (child->mDestroying == 0) Remove(child);
    }
    InterfaceWindow** link = &window->mParent->mChild;
    while (*link != window) link = &(*link)->mNext;
    *link = window->mNext;
    --gLive;
}

}  // namespace

// ---- one block for the windows and the map, so that the map's 32-bit words can name a window
namespace tpw {
alignas(16) uint8_t gBlock[1 << 25];
std::size_t gUsed = 16;
uint8_t* gArenaBase = gBlock;
void* ArenaAllocZeroed(std::size_t size) {
    void* const place = gBlock + gUsed;
    gUsed += (size + 15) & ~std::size_t{15};
    if (gUsed > sizeof(gBlock)) std::abort();
    std::memset(place, 0, size);
    return place;
}
void* ArenaAlloc(std::size_t size) { return ArenaAllocZeroed(size); }
uint32_t ArenaOffset(const void* address) { return static_cast<uint32_t>(static_cast<const uint8_t*>(address) - gArenaBase); }
bool InArena(const void*) { return true; }
void ArenaFree(void*) {}
}  // namespace tpw

#define TPW_TEXT_(x) #x
#define TPW_TEXT(x) TPW_TEXT_(x)
#define TPW_NAMED(name) __asm__(TPW_TEXT(__USER_LABEL_PREFIX__) name)
extern "C" {
void FakeTextSpriteCtor(void* self, void* data) TPW_NAMED("_ZN25InterfaceTextObjectSpriteC1EPv");
void FakeTextSpriteCtor(void*, void*) {}
}
// Globals whose constructors are not linked here: plain storage under their names.
extern "C" {
extern uint8_t gGameStore[] TPW_NAMED("gGame");
extern uint8_t gDisplayStore[] TPW_NAMED("gei_Display");
extern uint8_t gMapZoomStore[] TPW_NAMED("gei_MapZoom");
extern uint8_t gTextStore[] TPW_NAMED("gText");
extern uint8_t gSettingsStore[] TPW_NAMED("gPlayerSettings");
extern uint8_t gGlobalsStore[] TPW_NAMED("gTPGlobals");
extern uint8_t gMapStore[] TPW_NAMED("gUI2DMap");
alignas(16) uint8_t gGameStore[sizeof(CGame)];
alignas(16) uint8_t gDisplayStore[sizeof(CDisplay) + 0x10];
alignas(16) uint8_t gMapZoomStore[sizeof(CMapZoom)];
alignas(16) uint8_t gTextStore[sizeof(CText)];
alignas(16) uint8_t gSettingsStore[sizeof(CPlayerSettings)];
alignas(16) uint8_t gGlobalsStore[sizeof(TPGlobals)];
alignas(16) uint8_t gMapStore[sizeof(CUI2DMap)];
}

// ---- the strings
template <class Char>
void Take(TbDynamicStringTemplate<Char>& out, std::basic_string<Char> text) {
    Char* const data = static_cast<Char*>(std::malloc((text.size() + 1) * sizeof(Char)));
    std::memcpy(data, text.c_str(), (text.size() + 1) * sizeof(Char));
    std::free(out.mData);
    out.mData = data;
    out.mLength = static_cast<int32_t>(text.size());
}
template <class Char>
std::basic_string<Char> Whole(const TbStringBase<Char>& text) {
    return text.mData == nullptr ? std::basic_string<Char>() : std::basic_string<Char>(text.mData);
}
template <class Char> TbDynamicStringTemplate<Char>::TbDynamicStringTemplate() { Take(*this, std::basic_string<Char>()); }
template <class Char> TbDynamicStringTemplate<Char>::TbDynamicStringTemplate(const Char* text) { Take(*this, std::basic_string<Char>(text)); }
template <class Char> TbDynamicStringTemplate<Char>::TbDynamicStringTemplate(const TbDynamicStringTemplate& other) : TbStringBase<Char>() { Take(*this, Whole<Char>(other)); }
template <class Char> TbDynamicStringTemplate<Char>::~TbDynamicStringTemplate() { std::free(mData); }
template <class Char> void TbDynamicStringTemplate<Char>::Format(const Char*, ...) {}
template <class Char> void TbDynamicStringTemplate<Char>::ResizeTo(uint32_t) {}
template <class Char> void TbDynamicStringTemplate<Char>::AllocBuffer(uint32_t) {}
template <class Char> TbDynamicStringTemplate<Char>& TbDynamicStringTemplate<Char>::operator=(const TbStringBase<Char>& other) { Take(*this, Whole<Char>(other)); return *this; }
template <class Char> TbDynamicStringTemplate<Char>& TbDynamicStringTemplate<Char>::operator=(const TbDynamicStringTemplate& other) { Take(*this, Whole<Char>(other)); return *this; }
template <class Char> TbDynamicStringTemplate<Char>& TbDynamicStringTemplate<Char>::operator=(const Char* text) { Take(*this, std::basic_string<Char>(text)); return *this; }
template <class Char> TbDynamicStringTemplate<Char>& TbDynamicStringTemplate<Char>::operator=(const Char& ch) { Take(*this, std::basic_string<Char>(1, ch)); return *this; }
template <class Char> TbDynamicStringTemplate<Char>& TbDynamicStringTemplate<Char>::operator+=(const TbStringBase<Char>& text) { Take(*this, Whole<Char>(*this) + Whole<Char>(text)); return *this; }
template <class Char> TbDynamicStringTemplate<Char>& TbDynamicStringTemplate<Char>::operator+=(const Char& ch) { Take(*this, Whole<Char>(*this) + ch); return *this; }
template <class Char> TbDynamicStringTemplate<Char>& TbDynamicStringTemplate<Char>::operator+=(const Char* text) { Take(*this, Whole<Char>(*this) + text); return *this; }
template class TbDynamicStringTemplate<char>;
template class TbDynamicStringTemplate<char16_t>;
int32_t UniStringToString(TbDynamicStringTemplate<char>& out, const TbDynamicStringTemplate<char16_t>& in) {
    out = Narrow(in.mData).c_str();
    return 1;
}

// ---- the disk
namespace NS_MacDoze {
namespace {
struct Open { std::string name; bool writing; };
Open gOpen;
}  // namespace
InternalHandle* CreateFile(const char* name, uint32_t access, uint32_t, void*, uint32_t, uint32_t, InternalHandle*) {
    const bool writing = (access & 0x40000000u) != 0;
    if ((writing && gRefuseOpen) || (!writing && gFiles.count(name) == 0)) return reinterpret_cast<InternalHandle*>(static_cast<intptr_t>(-1));
    gOpen = {name, writing};
    if (writing) {
        gFiles[name].clear();
        ++gWrites;
    }
    return reinterpret_cast<InternalHandle*>(&gOpen);
}
int32_t CloseHandle(InternalHandle*) { return 1; }
int32_t ReadFile(InternalHandle*, void* buffer, uint32_t count, uint32_t* done, void*) {
    const std::string& text = gFiles[gOpen.name];
    *done = static_cast<uint32_t>(text.copy(static_cast<char*>(buffer), count));
    return *done == count ? 1 : 0;   // as platform/file_handles.cpp: a file with fewer bytes than were asked for is a failure
}
uint32_t GetFileSize(InternalHandle*, uint32_t*) { return static_cast<uint32_t>(gFiles[gOpen.name].size()); }
int32_t WriteFile(InternalHandle*, const void* buffer, uint32_t count, uint32_t* done, void*) {
    *done = gShortWrite ? count / 2 : count;
    gFiles[gOpen.name].append(static_cast<const char*>(buffer), *done);
    return 1;
}
int32_t FlushFileBuffers(InternalHandle*) { return 1; }
int32_t DeleteFile(const char* name) { return static_cast<int32_t>(gFiles.erase(name)); }
int32_t MoveFile(const char* from, const char* to) {
    if (gRefuseMove || gFiles.count(from) == 0 || gFiles.count(to) != 0) return 0;
    gFiles[to] = gFiles[from];
    gFiles.erase(from);
    return 1;
}
}  // namespace NS_MacDoze

// ---- the park and its staff
CWorld* gWorld;
CFSUserInfo* gUserInfo;
CThingArrayEntry gThingArray[kThingArraySize];
CGameType::CGameType() { mType = kGameTypeNormal; }
TbDynamicStringTemplate<char16_t> CFSUserInfo::ReturnUsersPathWithTheme() { return TbDynamicStringTemplate<char16_t>(u"users/Hal"); }
const char16_t* CStaff::GetName() const { return gNames[this].c_str(); }
constexpr uint16_t kNoCorner = 1, kNoFarCorner = 0x4000;   // staff.cpp's two values for "no area": the whole map's corners
int32_t CStaff::HasPatrolArea() const { return mPatrolRegionBL.mIndex != kNoCorner || mPatrolRegionTR.mIndex != kNoFarCorner ? 1 : 0; }
void CStaff::CancelPatrolArea() {
    mPatrolRegionBL.mIndex = kNoCorner;
    mPatrolRegionTR.mIndex = kNoFarCorner;
}
void CStaff::SetPatrolArea(tag_IDX_TYPE<IDXTYPEUniqueNameMapId, uint16_t> from, tag_IDX_TYPE<IDXTYPEUniqueNameMapId, uint16_t> to) {
    mPatrolRegionBL = from;
    mPatrolRegionTR = to;
}
bool LLCC_IsPatrolAreaLegal(int32_t, int32_t, int32_t, int32_t) { return gLegal; }
uint8_t CObject::GetExcitementLevel(bool) const { return 0; }
int32_t CObject::GetCustomerSatisfaction() const { return 0; }
bool CObject::IsClosed() const { return false; }
void CObject::GetUIName(char16_t*, uint32_t) {}
void GetHFieldMaxVertexIndices(uint32_t* across, uint32_t* down) { *across = *down = static_cast<uint32_t>(gMapSize); }

// ---- the map's other functions
CMapWho* gei_MapWho;
CTextureCache* gei_TCache;
int32_t gHeightfieldWidth = 128, gHeightfieldHeight = 128;
float gCameraTarget[3] = {640.0f, 0.0f, 640.0f};
int32_t gScreenWidth = 1024, gScreenHeight = 768;
char16_t gUIMainConvertBuffer[0x4000];
CUI2DMapColourEntry gUI2DMapColours[23];
using SpriteList = TbTList<CUI2DMapSprite*, CUI2DMapSprite*>;
SpriteList* gSprites;
void CUI2DMap::StoreMapGridDetails() {}
void CUI2DMap::InitSprites() {   // a sprite with a frame for each member of staff, shown when the map shows that job
    gSprites = new SpriteList;
    *reinterpret_cast<SpriteList**>(mBytes + 0x20080) = gSprites;
    for (int32_t id = 1; id < kThingArraySize; ++id) {
        auto* const thing = static_cast<uint8_t*>(gThingArray[id].mThing);
        if (thing == nullptr) continue;
        auto* const sprite = static_cast<CUI2DMapSprite*>(tpw::ArenaAllocZeroed(sizeof(CUI2DMapSprite)));
        std::memcpy(static_cast<void*>(&sprite->mThing), &gThingArray[id].mThing, sizeof(void*));
        const auto place = gPlaces.count(gThingArray[id].mThing) != 0 ? gPlaces[gThingArray[id].mThing] : std::pair<float, float>(-100.0f, -100.0f);
        sprite->mX = place.first;
        sprite->mY = place.second;
        sprite->mKind = 2;
        sprite->mMode = 2;
        sprite->mMatch = thing[2] == kMechanic ? 1 : thing[2] == kCleaner ? 2 : thing[2] == kEntertainer ? 3 : 4;
        auto* const node = new SpriteList::CNode(sprite);
        node->mNext = gSprites->mHead;
        gSprites->mHead = node;
    }
}
void CUI2DMap::LoadMap(int32_t) {}
void CUI2DMap::UpdateMap() {
    ++gUpdates;
    gOutlines.clear();
    for (auto& row : gPixels)
        for (uint16_t& pixel : row) pixel = 0x246f;   // kNothing
    UpdateAllDrawRelated();
}
void CUI2DMap::UpdateMapZoom() {}
void CUI2DMap::CloseSprites() { Event("sprites closed"); }
void CUI2DMap::DrawCoasterTracks() {}
void CUI2DMap::MoveCentre(EUI2DMapMoveDirection direction, float) { Event("move " + std::to_string(static_cast<int32_t>(direction))); }
void CUI2DMap::Zoom(EUI2DMapZoom, float) { Event("zoom"); }
void* CUI2DMap::GetMapGridCell(int32_t x, int32_t y) { return x < 0 || y < 0 || x >= 128 || y >= 128 ? nullptr : mBytes + 0x60 + (y * 128 + x) * 8; }
void CUI2DMapSprite::UpdateVisibilityAndColour(int32_t, int32_t, int32_t) {}
int32_t CMapZoom::Init(void*, int32_t, int32_t, int32_t) { return 1; }
void CMapZoom::DisableFiltering() {}
void TbRenderArea::FreeMemory() {}
TbRenderArea::TbRenderArea() {}
void SetCameraPOI(float* x, float* y, float*, float*, float*) {
    Event("camera " + std::to_string(static_cast<int32_t>(*x / 10)) + "," + std::to_string(static_cast<int32_t>(*y / 10)));
}
int32_t TbITable::FormatString(char16_t*, uint32_t, uint32_t, ...) const { return 0; }
const unsigned char* TbITable::GetConstString(uint32_t id) const {
    return gJobs == nullptr || id >= 10 ? nullptr : reinterpret_cast<const unsigned char*>(gJobs[id]);
}
char16_t* UIMain_ConvertMulti(const unsigned char* text) {
    static char16_t buffer[0x200];
    if (text == nullptr) return nullptr;
    std::size_t length = 0;
    for (; text[length] != 0; ++length) buffer[length] = text[length];
    buffer[length] = 0;
    return buffer;
}
int32_t TbIntegerVTag::Format(CStaticBuffer&, TbVarFormat&) { return 0; }
void GAME_ASSERTMSG(int32_t, const char*, ...) {}
namespace {
// A pixel of the map's picture as the player sees it, red in the high byte.
uint32_t Seen(int32_t x, int32_t y) {
    const uint32_t value = gPixels[y][x];
    return ((value >> 12) * 17) << 16 | ((value >> 8 & 15) * 17) << 8 | (value >> 4 & 15) * 17;
}
// The original's drawing functions: they write a colour as its own CColour::GetFormattedValue makes it for the picture's format.
void Paint(int32_t left, int32_t top, int32_t right, int32_t bottom, const void* colour) {
    static const TbPixFormat format(0xf000, 0x0f00, 0x00f0, 0x000f, 16, 0);
    const uint32_t value = static_cast<const bfl::draw::CColour*>(colour)->GetFormattedValue(format);
    for (int32_t y = std::max(top, 0); y < std::min(bottom, kPicture); ++y)
        for (int32_t x = std::max(left, 0); x < std::min(right, kPicture); ++x) gPixels[y][x] = static_cast<uint16_t>(value);
}
struct Ops : CUI2DMapDrawOps {
    void Slot10(const void*, const void*, int32_t, int32_t, int32_t, int32_t, const void*) override {}
    void Slot14(const void*, const void*, int32_t, int32_t, int32_t, int32_t, const void*) override {}
    void Slot24(const void*, const void*, int32_t, const int32_t* rect, const void* colour) override {
        gOutlines.push_back({rect[0], rect[1], rect[2], rect[3]});
        Paint(rect[0], rect[1], rect[2], rect[1] + 1, colour);
        Paint(rect[0], rect[3] - 1, rect[2], rect[3], colour);
        Paint(rect[0], rect[1], rect[0] + 1, rect[3], colour);
        Paint(rect[2] - 1, rect[1], rect[2], rect[3], colour);
    }
    void Slot28(const void*, const void*, int32_t, const int32_t* rect, const void* colour) override {
        Paint(rect[0], rect[1], rect[2], rect[3], colour);
    }
} gOps;
}  // namespace
namespace bfl::draw {
CDraw::CDraw() { mRenderContext = nullptr; }
CDraw::~CDraw() {}
void CDraw::SetCurrent(TbRenderArea*) {
    mRenderContext = static_cast<CUI2DMapDrawOps*>(&gOps);
    static const uint32_t masks[4] = {0xf000, 0x0f00, 0x00f0, 0x000f};
    std::memcpy(mViewPort.mF00, masks, sizeof(masks));
    mViewPort.mDepth = 16;
    mViewPort.mPalettised = 0;
    mViewPort.mData = reinterpret_cast<uint8_t*>(gPixels);
    mViewPort.mWidth = mViewPort.mPictureHeight = kPicture;
    mViewPort.mStride = sizeof(gPixels[0]);
    mClipRect = {0, 0, kPicture, kPicture};
}
}  // namespace bfl::draw
CUI2DMapDrawOps* UI2DMapDrawOps(void* context) { return static_cast<CUI2DMapDrawOps*>(context); }

// ---- the rest of the map panel's callees
InterfaceWindow* gGameWindow;
InterfaceWindow* gUIRootWindow;
InterfaceWindow* gPanelWindow;
int16_t gUIPointerX, gUIPointerY;
int16_t gUIUnitWidth = 0x800, gUIUnitHeight = 0x600;
int16_t gUIRealScreenWidth = 1024;
int32_t gUIDoubleClickTime = 500;
float UI_InterfaceSize() { return 1.0f; }
int32_t MainMenuUp() { return 0; }
void CGame::Pause(ePauseFlag, bool) {}
void CGame::Unpause() { Event("unpause"); }
void UI_PauseTimerSystem() {}
void UI_UnPauseTimerSystem() {}
void ADV_Kill(int32_t) {}
void CDisplay::SetFogColor(uint32_t) {}
int32_t CMapWho::GetRenderOptions() { return 0; }
void CMapWho::SetRenderOptions(int32_t) {}
void CTextureCache::Flush(int32_t) {}
bool UIMain_CheckPanel() { return true; }
void UIMain_SetPanel(InterfaceWindow* window) { gPanelWindow = window; }
void UIMain_DecideKbCapture() {}
void UIMain_AdvisorMessage(AdvisorMessage) {}
void UIMain_CancelAdvisorMessage(AdvisorMessage) {}
void MoveHelpText(int16_t, int16_t) {}
void UIMain_GotoStatusPanelForThing(void* thing) { gStatusPanel = thing; }
uint32_t IveGotTicks() { return gTicks; }
int32_t InterfaceFont::GetWidth(const char16_t*, int16_t first, int16_t last) { return 8 * (last - first + 1); }   // 16 units a letter

// ---- the windows: a tree with places, texts and messages
InterfaceWindow::InterfaceWindow(InterfaceWindow* parent, int32_t attributes, int32_t id, int16_t left, int16_t top, int16_t right,
                                 int16_t bottom) {
    std::memset(static_cast<void*>(&mDestroying), 0, 1);
    mParent = parent;
    mChild = nullptr;
    mNext = nullptr;
    mCallback = nullptr;
    mAttributes = static_cast<uint32_t>(attributes) | 4;
    mId = id;
    mZ = 1;
    mRect.mLeft = left;
    mRect.mTop = top;
    mRect.mRight = right;
    mRect.mBottom = bottom;
    if (parent == nullptr) return;
    mZ = static_cast<int16_t>(parent->mZ + 2);
    InterfaceWindow** link = &parent->mChild;
    while (*link != nullptr) link = &(*link)->mNext;
    *link = this;
    ++gLive;
}
InterfaceWindow::~InterfaceWindow() {}
void InterfaceWindow::DrawFunction() {}
void InterfaceWindow::CalcClientArea() {}
int32_t InterfaceWindow::WhatAmI() { return 1; }
void InterfaceWindow::ClientDraw() {}
int16_t InterfaceWindow::Enable(int16_t on) {
    mAttributes = on != 0 ? mAttributes | 4 : mAttributes & ~4u;
    return 0;
}
int32_t InterfaceWindow::operator-(InterfaceWindow&) { return 0; }
int32_t InterfaceWindow::SetValue(int32_t) { return 1; }
int32_t InterfaceWindow::GetValue() { return 0; }
int32_t InterfaceWindow::SetText(char16_t* text) {
    gTexts[this] = Narrow(text);
    return 1;
}
char16_t* InterfaceWindow::GetText() { return nullptr; }
int32_t InterfaceWindow::GetHelpText() { return 0; }
uint32_t InterfaceWindow::GetAttr() { return mAttributes; }
int32_t InterfaceWindow::Show(int16_t on) {
    mAttributes = on != 0 ? mAttributes | 1 : mAttributes & ~1u;
    return 1;
}
int32_t InterfaceWindow::CaptureDevice() { return 1; }
int32_t InterfaceWindow::UnCaptureDevice() { return 1; }
void InterfaceWindow::setCursor(int16_t) {}
InterfaceWindow* InterfaceWindow::CreateObject(int32_t, int32_t attributes, int32_t id, int16_t left, int16_t top, int16_t right,
                                               int16_t bottom) {
    return new InterfaceWindow(this, attributes, id, left, top, right, bottom);
}
InterfaceWindow* InterfaceWindow::GetWindow(int32_t id) {
    for (InterfaceWindow* child = mChild; child != nullptr; child = child->mNext) {
        if (child->mId == id) return child;
    }
    return nullptr;
}
void InterfaceWindow::setZ(int16_t z) { mZ = z; }
void InterfaceWindow::SetCallbackFunction(InterfaceWindowCallback callback) { mCallback = callback; }
void InterfaceWindow::SetDrawObject(InterfaceDrawObject*) {}
void InterfaceWindow::SetClientDrawObject(InterfaceDrawObject*) {}
void InterfaceWindow::SetFont(InterfaceFont*) {}
void InterfaceWindow::SetFontJust(int32_t, int32_t) {}
void InterfaceWindow::SetFontWrap(int32_t, int32_t) {}
void InterfaceWindow::SetFontColour(int32_t, int32_t, int32_t, int32_t) {}
void InterfaceWindow::SetClientDrawText(char16_t* text) { gTexts[this] = Narrow(text); }
int32_t InterfaceWindow::CallDefaultWindowHandler(int32_t message, int32_t a, int32_t b) {
    if (message == 4) Remove(this);
    else if (message == 5) UI_PostMessage(this, 4, a, b);
    return 0;
}
void MAKECOLUMNBUTTON(InterfaceWindow* window, char16_t* text, int32_t, int32_t, int32_t, int32_t, int32_t) { window->SetClientDrawText(text); }
void InterfaceButton::SetTextDownColour(UI_RGBA) {}
int32_t InterfaceButton::SetState(int8_t state, int8_t) {
    gStates[this] = state;
    return 1;
}
InterfaceDrawObject* DrawObjectLibrary::FindDrawObject(char*) { return reinterpret_cast<InterfaceDrawObject*>(gArtwork); }
InterfaceFont* GetFontTableEntry(uint32_t) { return reinterpret_cast<InterfaceFont*>(gFont); }
int32_t UI_SendMessage(InterfaceWindow* window, int32_t message, int32_t a, int32_t b) {
    if (window == nullptr || window->mDestroying != 0) return -1;
    return Tell(window, message, a, b);
}
int32_t UI_PostMessage(InterfaceWindow* window, int32_t message, int32_t a, int32_t b) {
    if (window != nullptr && window->mDestroying == 0) gPosts.push_back({window, message, a, b});
    return 1;
}
void InterfaceWindow::CaptureKb(int32_t) {}
namespace entry_callee {
void WindowEnable(InterfaceWindow*, int16_t) {}
}  // namespace entry_callee
InterfaceWindow* InterfaceWindow::GetParent() { return mParent; }
InterfaceWindow* InterfaceWindow::Build(int16_t*, InterfaceWindowCallback callback) {   // the map's panel with the windows of its script
    auto* const panel = new InterfaceWindow(this, 1, 0x980, 0, 0, 2048, 1536);
    panel->mCallback = callback;
    for (const int32_t id : {0x990, 0x991, 0x995, 0x982, 0x987, 0x989, 0x993, 0x994, 0x983, 0x98b, 0x996, 0x98a, 0x984, 0x981, 0x988, 0x992}) {
        new InterfaceWindow(panel, 1, id, 0, 0, 1, 1);
    }
    return panel;
}
int32_t InterfaceCheckButtons::SetCurrent(int32_t) { return 1; }
void InterfaceButton::SetAutoRepeat(int32_t, int32_t) {}

namespace {

void Switch(bool on) {
    tpw::mods::Hooks hooks;
    if (on) tpw::mods::SwitchOn_patrol_manager(hooks);
    gModPatrolManager = hooks.patrolManager;
}

// ---- the park

template <class T> T& MapField(size_t offset) { return *reinterpret_cast<T*>(gMapStore + offset); }

CStaff* Hire(int32_t row, int32_t kind, const std::u16string& name, int32_t x0 = 0, int32_t y0 = 0, int32_t x1 = 0, int32_t y1 = 0) {
    auto* const staff = static_cast<CStaff*>(tpw::ArenaAllocZeroed(sizeof(CStaff)));
    reinterpret_cast<uint8_t*>(staff)[2] = static_cast<uint8_t>(kind);
    staff->CancelPatrolArea();
    if (x0 != 0) {
        staff->mPatrolRegionBL.mIndex = static_cast<uint16_t>(x0 + y0 * 0x80 + 1);
        staff->mPatrolRegionTR.mIndex = static_cast<uint16_t>(x1 + y1 * 0x80 + 1);
    }
    gNames[staff] = name;
    gThingArray[row].mThing = staff;
    return staff;
}

std::string Area(const CStaff* staff) {
    if (staff->HasPatrolArea() == 0) return "free";
    const int32_t from = staff->mPatrolRegionBL.mIndex - 1, to = staff->mPatrolRegionTR.mIndex - 1;
    return std::to_string(from & 0x7f) + "," + std::to_string(from >> 7) + " " + std::to_string(to & 0x7f) + "," + std::to_string(to >> 7);
}

void Fresh() {   // a park with nobody in it, and no zone file
    std::memset(static_cast<void*>(gThingArray), 0, sizeof(gThingArray));
    gNames.clear();
    gPlaces.clear();
    gFiles.clear();
    gShortWrite = gRefuseMove = gRefuseOpen = false;
    gLegal = true;
    gWrites = 0;
    gMapSize = 128;
    gWorld->mTurn = 1000;
    gUserInfo->mGameUser = 0;
    TheGameType().mType = kGameTypeNormal;
    std::memset(gMapStore, 0, sizeof(gMapStore));
    MapField<float>(0x5c) = 1.0f;
    MapField<int32_t>(0x1c) = 2;   // the map shows the cleaners
}

// ---- the player

InterfaceWindow* Map() { return gUIRootWindow->GetWindow(0x980); }
InterfaceWindow* Pane() { return Map() == nullptr ? nullptr : Map()->GetWindow(kPane); }
InterfaceWindow* In(int32_t id) { return Pane() == nullptr ? nullptr : Pane()->GetWindow(id); }
bool Seen(const InterfaceWindow* window) { return window != nullptr && (window->mAttributes & 1) != 0; }
std::string Text(int32_t id) { return gTexts[In(id)]; }
std::string Notice() { return gTexts[Map()->GetWindow(kMapTitle)]; }
bool ListOpen() { return Seen(Pane()); }

void Deliver() {   // the posted messages, as the game's loop hands them out
    while (!gPosts.empty()) {
        const Post post = gPosts.front();
        gPosts.erase(gPosts.begin());
        if (post.window->mDestroying == 0) Tell(post.window, post.message, post.a, post.b);
    }
}

void OpenMap() {
    reinterpret_cast<CUI2DMap*>(gMapStore)->CreateMapPanel();
    gEvents.clear();
}
void CloseMap() {
    if (Map() != nullptr) UI_SendMessage(Map(), 4, 0, 0);
    gEvents.clear();
}
void Push(int32_t id) {   // a button of the list; a hidden one cannot be pushed
    if (ListOpen() && Seen(In(id))) UI_PostMessage(Pane(), 0x100, id, 0);
    Deliver();
}
void OpenList() {
    if (Seen(Map()->GetWindow(kToggle))) UI_PostMessage(Map(), 0x100, kToggle, 0);
    Deliver();
}
void Key(int32_t code, int32_t modifiers = 0) {
    Tell(Map(), kDown, code, modifiers << 16);
    if (Map() != nullptr) Tell(Map(), kUp, code, modifiers << 16);
    Deliver();
}

int32_t At(int32_t x, int32_t y) {   // the pointer over the middle of a cell, at zoom 1 with the middle of the map in the middle
    const float across = 480.0f / static_cast<float>(gMapSize), down = 425.0f / static_cast<float>(gMapSize);
    const float centreX = MapField<float>(0x54), centreY = MapField<float>(0x58);
    const auto ux = static_cast<int32_t>(2.0f * (512.0f + (static_cast<float>(x) + 0.5f - centreX) * across));
    const auto uy = static_cast<int32_t>(1536.0f - 2.0f * (384.0f + (static_cast<float>(y) + 0.5f - centreY) * down));
    return ux << 16 | uy;
}
int32_t Mouse(int32_t message, int32_t a, int32_t b) { return Tell(Map()->GetWindow(kMapArea), message, a, b); }
void Drag(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    Mouse(kMove, At(x0, y0), 0);
    Mouse(kPress, 0, At(x0, y0));
    Mouse(kMove, At((x0 + x1) / 2, (y0 + y1) / 2), 0);
    Mouse(kMove, At(x1, y1), 0);
    Mouse(kRelease, 0, At(x1, y1));   // no click follows: the default handler makes it, and only when it got the press
    Deliver();
}
void Click(int32_t x, int32_t y) {
    Mouse(kMove, At(x, y), 0);
    Mouse(kPress, 0, At(x, y));
    Mouse(kRelease, 0, At(x, y));
    Mouse(kClick, 0, At(x, y));
    Deliver();
}
int Drawn(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {   // the original's frames round these cells
    int count = 0;
    for (const Box& box : gOutlines) {
        count += box.x0 == 15 + 3 * x0 && box.y0 == 42 + 3 * y0 && box.x1 == 15 + 3 * (x1 + 1) && box.y1 == 42 + 3 * (y1 + 1);
    }
    return count;
}
// The colour of the zone drawn round these cells, `inner` pixels inside its edge: that of three quarters of the line, for others may
// cross it. kNothing when there is no such line.
uint32_t Zone(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t inner = 0) {
    const int32_t left = 15 + 3 * x0 + inner, low = 42 + 3 * y0 + inner, right = 15 + 3 * (x1 + 1) - 1 - inner, high = 42 + 3 * (y1 + 1) - 1 - inner;
    std::map<uint32_t, int32_t> seen;
    for (int32_t x = left; x <= right; ++x) ++seen[Seen(x, low)], ++seen[Seen(x, high)];
    for (int32_t y = low; y <= high; ++y) ++seen[Seen(left, y)], ++seen[Seen(right, y)];
    for (const auto& colour : seen)
        if (4 * colour.second >= 3 * 2 * (right - left + high - low + 2)) return colour.first;
    return kNothing;
}
bool Shown(int32_t x0, int32_t y0, int32_t x1, int32_t y1) { return Zone(x0, y0, x1, y1) != kNothing; }
bool Clean() {   // nothing is drawn on the map's picture
    for (int32_t y = 0; y < kPicture; ++y)
        for (int32_t x = 0; x < kPicture; ++x)
            if (Seen(x, y) != kNothing) return false;
    return true;
}
bool Spilled() {   // something was drawn beside the picture
    for (const auto& row : gPixels)
        for (int32_t x = kPicture; x < kPicture + kSpare; ++x)
            if (row[x] != 0x246f) return true;
    return false;
}
int ZoneCount() {   // once round with Zone >
    const std::string first = Text(kZoneText);
    if (first == "No patrol zones") return 0;
    int count = 0;
    do {
        Push(kNextZone);
        ++count;
    } while (Text(kZoneText) != first && count < 1000);
    return count;
}
// The number whose black box has its upper left corner there, read as the player sees it: from the top of the screen down. '#' is a
// dot of the colour, '.' a black one, '?' anything else or a dot that is not of one colour.
std::string Shape(int32_t left, int32_t top, int32_t dot, int32_t digit, uint32_t rgb) {
    std::string shape;
    for (int32_t row = 1; row < 6; ++row) {
        if (row > 1) shape += '/';
        for (int32_t column = 1 + 4 * digit; column < 4 + 4 * digit; ++column) {
            const uint32_t first = Seen(left + column * dot, top - row * dot - 1);
            char seen = first == rgb ? '#' : first == 0 ? '.' : '?';
            for (int32_t i = 0; i < dot * dot; ++i)
                if (Seen(left + column * dot + i % dot, top - row * dot - 1 - i / dot) != first) seen = '?';
            shape += seen;
        }
    }
    return shape;
}
int SelectedRow() {
    int row = -1;
    for (int32_t i = 0; i < 8; ++i)
        if (Seen(In(kRow + i)) && gStates[In(kRow + i)] == 1) row = row == -1 ? i : 100;
    return row;
}
std::string Zones(const std::string& lines, int turn = 1000) { return "TPW patrol zones 1\n" + std::to_string(turn) + "\n" + lines; }

// ---- the tests

void TestOff() {
    Switch(false);
    Fresh();
    gFiles[kFile] = Zones("7 5 10 10 20 20\n");
    CStaff* const jo = Hire(10, kCleaner, u"Jo", 30, 30, 40, 40);
    OpenMap();
    Check(Map() != nullptr && Map()->GetWindow(kToggle) == nullptr && Pane() == nullptr, "off: the map has no windows of the mod's");
    Check(gOutlines.size() == 1 && Drawn(30, 30, 40, 40) == 1, "off: the frame round a worker's patrol area is drawn");
    Tell(Map(), 0x100, kToggle, 0);
    for (const int32_t key : {kTab, static_cast<int32_t>('A'), static_cast<int32_t>('N')}) Key(key);
    Check(Map() != nullptr && Pane() == nullptr && Area(jo) == "30,30 40,40", "off: Tab, A, N and the button's message do nothing");
    Mouse(kPress, 1, At(50, 50));
    Check(MapField<int32_t>(0x200a8) == 1, "off: the right button drags the map");
    Mouse(kRelease, 1, At(50, 50));
    Click(50, 52);
    Check(Events() == "camera 50,52 sprites closed unpause" && Map() == nullptr, "off: a click moves the camera and closes the map");
    OpenMap();
    Key(kEscape);
    Check(Map() == nullptr, "off: Escape closes the map");
    Check(gWrites == 0 && gFiles.size() == 1 && gFiles[kFile] == Zones("7 5 10 10 20 20\n"), "off: the zone file is not touched");
}

void TestListClosed() {
    Switch(true);
    Fresh();
    CStaff* const jo = Hire(10, kCleaner, u"Jo", 30, 30, 40, 40);
    OpenMap();
    Check(Seen(Map()->GetWindow(kToggle)) && gTexts[Map()->GetWindow(kToggle)] == "Patrol manager" && Pane() == nullptr,
          "on: the map has the button, and no list yet");
    Check(gOutlines.size() == 1 && Drawn(30, 30, 40, 40) == 1, "on: before the list is opened the map draws the original's frames");
    for (const int32_t key : {kTab, static_cast<int32_t>('A'), static_cast<int32_t>('N')}) Key(key);
    Check(Pane() == nullptr && Area(jo) == "30,30 40,40" && Notice().empty(), "on: before the list is opened its keys do nothing");
    Click(50, 52);
    Check(Events() == "camera 50,52 sprites closed unpause" && Map() == nullptr, "on: before the list is opened a click is the original's");
    Check(gWrites == 0 && gFiles.empty(), "on: a map without the list writes no file");
}

void TestOpen() {
    Fresh();
    CStaff* const jo = Hire(10, kCleaner, u"Jo", 30, 30, 40, 40);
    Hire(11, kCleaner, u"Al", 30, 30, 40, 40);
    Hire(12, kCleaner, u"Bo", 35, 35, 45, 45);
    CStaff* const cy = Hire(13, kCleaner, u"Cy");
    Hire(14, kMechanic, u"Max", 30, 30, 40, 40);
    Hire(15, kScientist, u"Rae");
    Hire(16, 1, u"A visitor");
    OpenMap();
    OpenList();
    Check(ListOpen() && !Seen(Map()->GetWindow(kToggle)), "the button opens the list and hides");
    Check(Text(kTitle) == "CLEANERS" && Text(kPageText) == "1-4 / 4", "it lists the cleaners the map shows, all four");
    Check(Text(kRow) == "Jo   #1" && Text(kRow + 1) == "Al   #1" && Text(kRow + 2) == "Bo   #2" && Text(kRow + 3) == "Cy   free",
          "staff with the same patrol area are in one zone, the others in their own or free");
    Check(!Seen(In(kRow + 4)) && !Seen(In(kRow + 7)), "rows with nobody are hidden");
    Check(Text(kZoneText) == "ZONE #1   2 staff" && SelectedRow() == 0, "the first zone and the first worker are selected");
    Check(Shown(30, 30, 40, 40) && Shown(35, 35, 45, 45) && gOutlines.empty(), "the map draws this job's zones, not the original's frames");
    Check(Zone(30, 30, 40, 40) == kYellow && Zone(30, 30, 40, 40, 1) == kYellow && Zone(35, 35, 45, 45) == kRed && Zone(35, 35, 45, 45, 1) == kNothing,
          "the selected zone has two yellow lines, the other one of its own colour");
    Check(Area(jo) == "30,30 40,40" && Area(cy) == "free", "opening the list changes nobody's area");

    // the layout
    const InterfaceWindow* const pane = Pane();
    const int32_t wide = pane->mRect.mRight - pane->mRect.mLeft, high = pane->mRect.mBottom - pane->mRect.mTop;
    bool inside = pane->mRect.mLeft >= 0 && pane->mRect.mTop >= 0 && pane->mRect.mBottom < 1079, apart = true;
    int windows = 0;
    for (const InterfaceWindow* one = pane->mChild; one != nullptr; one = one->mNext) {
        ++windows;
        inside = inside && one->mRect.mLeft >= 20 && one->mRect.mTop >= 20 && one->mRect.mRight <= wide - 20 && one->mRect.mBottom <= high - 20 &&
                 one->mRect.mLeft < one->mRect.mRight && one->mRect.mTop < one->mRect.mBottom && (one->mAttributes & 0x400) != 0;
        for (const InterfaceWindow* other = one->mNext; other != nullptr; other = other->mNext) {
            apart = apart && (one->mRect.mRight <= other->mRect.mLeft || other->mRect.mRight <= one->mRect.mLeft ||
                              one->mRect.mBottom <= other->mRect.mTop || other->mRect.mBottom <= one->mRect.mTop);
        }
    }
    Check(inside && apart && windows == 24, "every button and text of the list is inside it, none over another");

    // the jobs
    Push(kNextKind);
    Check(Text(kTitle) == "MECHANICS" && Text(kRow) == "Max   #3" && Text(kZoneText) == "ZONE #3   1 staff", "the mechanics have their own zones");
    Push(kNextKind);
    Check(Text(kTitle) == "GUARDS" && Text(kPageText) == "0-0 / 0" && Text(kZoneText) == "No patrol zones" && !Seen(In(kRow)), "a job with nobody");
    Push(kAssign);
    Push(kFree);
    Push(kDelete);
    Push(kRedraw);
    Check(Notice() == "Choose a zone to redraw.", "its buttons have nothing to work on");
    Push(kNextKind);
    Check(Text(kTitle) == "ENTERTAINERS", "the entertainers");
    Push(kNextKind);
    Check(Text(kTitle) == "CLEANERS", "after the last job comes the first: no scientists, who do not patrol");
    Push(kPrevKind);
    Check(Text(kTitle) == "ENTERTAINERS", "and back");
    MapField<int32_t>(0x1c) = 0;
    Tell(Map(), 0x101, 0x98e, 1);
    Check(Text(kTitle) == "MECHANICS" && MapField<int32_t>(0x1c) == 1, "the map's own choice of staff changes the list, and the map too");
    Tell(Map(), 0x101, 0x997, 1);
    Check(Text(kTitle) == "MECHANICS", "its other choice does not");

    Push(kCloseList);
    Check(!ListOpen() && Seen(Map()->GetWindow(kToggle)) && Notice().empty(), "Close list closes it, and the button is back");
    Check(Drawn(30, 30, 40, 40) == 1 && gOutlines.size() == 1, "the original's frames are back");
    Key('N');
    Check(Notice().empty(), "and the keys are not the list's any more");
    Click(50, 52);
    Check(Map() == nullptr && Events() == "camera 50,52 sprites closed unpause", "and its click");
    for (const auto& start : std::map<int32_t, std::string>{{0, "CLEANERS"}, {1, "MECHANICS"}, {2, "CLEANERS"}, {3, "ENTERTAINERS"}, {4, "GUARDS"}}) {
        MapField<int32_t>(0x1c) = start.first;
        OpenMap();
        OpenList();
        Check(Text(kTitle) == start.second, "with the map's staff choice " + std::to_string(start.first) + " the list opens on " + start.second);
        CloseMap();
    }
}

void TestNumbers() {   // how the numbers look on the screen
    Fresh();
    Hire(10, kCleaner, u"Jo", 10, 10, 20, 20);
    Hire(11, kCleaner, u"Al", 30, 30, 50, 50);
    Hire(12, kCleaner, u"Bo", 60, 60, 67, 67);
    Hire(13, kCleaner, u"Cy", 80, 80, 82, 82);
    Hire(14, kCleaner, u"Di", 90, 20, 100, 30);
    Hire(15, kCleaner, u"Ed", 100, 100, 110, 110);
    OpenMap();
    OpenList();
    const auto x = [](int32_t cell) { return 15 + 3 * cell; };
    const auto y = [](int32_t cell) { return 42 + 3 * cell; };
    Check(Shape(x(10) + 2, y(21) - 2, 3, 0, kYellow) == ".#./##./.#./.#./###", "the selected zone's 1 is yellow and the right way up: " +
          Shape(x(10) + 2, y(21) - 2, 3, 0, kYellow));
    Check(Shape(x(30) + 2, y(51) - 2, 3, 0, kRed) == "###/..#/###/#../###", "zone 2 has a red 2, not a 5: " + Shape(x(30) + 2, y(51) - 2, 3, 0, kRed));
    Check(Shape(x(60) + 2, y(68) - 2, 2, 0, kViolet) == "###/..#/###/..#/###", "a small zone has a smaller number: " + Shape(x(60) + 2, y(68) - 2, 2, 0, kViolet));
    Check(Shape(x(80), y(83) + 14, 2, 0, kLightBlue) == "#.#/#.#/###/..#/..#", "a tiny one has it on top: " + Shape(x(80), y(83) + 14, 2, 0, kLightBlue));
    Check(Seen(x(81), y(82)) == kNothing, "and stays free itself");
    Check(Shape(x(90) + 2, y(31) - 2, 3, 0, kOrange) == "###/#../###/..#/###", "zone 5 has an orange 5: " + Shape(x(90) + 2, y(31) - 2, 3, 0, kOrange));
    Check(Zone(10, 10, 20, 20) == kYellow && Zone(30, 30, 50, 50) == kRed && Zone(60, 60, 67, 67) == kViolet && Zone(80, 80, 82, 82) == kLightBlue &&
              Zone(90, 20, 100, 30) == kOrange && Zone(100, 100, 110, 110) == kWhite, "the frames have the same colours");
    Push(kNextZone);
    Check(Zone(10, 10, 20, 20) == kBlue && Zone(30, 30, 50, 50) == kYellow, "zone 1 is blue when another one is selected");
    CloseMap();
    gFiles[kFile] = Zones("9270 5 1 126 1 126\n1234 5 126 126 126 126\n");
    for (int32_t row = 10; row < 16; ++row) gThingArray[row].mThing = nullptr;
    OpenMap();
    OpenList();
    const int32_t left = x(1), top = y(127) + 14;
    Check(Shape(left, top, 2, 0, kYellow) + " " + Shape(left, top, 2, 1, kYellow) + " " + Shape(left, top, 2, 2, kYellow) + " " + Shape(left, top, 2, 3, kYellow) ==
              "###/#.#/###/..#/### ###/..#/###/#../### ###/..#/..#/..#/..# ###/#.#/#.#/#.#/###", "four digits read from the left");
    Check(!Spilled(), "nothing is drawn beside the picture");
    CloseMap();
}

void TestDots() {   // a number stands clear of the staff's dots, which the game lays over the map
    Fresh();
    CStaff* const jo = Hire(10, kCleaner, u"Jo", 10, 10, 20, 20);
    CStaff* const al = Hire(11, kCleaner, u"Al", 10, 10, 20, 20);
    CStaff* const bo = Hire(12, kMechanic, u"Bo");
    const auto number = [&] {   // how far the 1 is from its corner, to the right and down
        OpenMap();
        OpenList();
        std::string found = "none";
        for (int32_t down = 0; down < 12; ++down)
            for (int32_t across = 0; across < 16; ++across)
                if (Shape(47 + across, 103 - down, 3, 0, kYellow) == ".#./##./.#./.#./###") found = std::to_string(across) + "," + std::to_string(down);
        CloseMap();
        return found;
    };
    const auto stand = [](const CStaff* staff, float x, float y) { gPlaces[staff] = {x, y}; };   // pixel 15 + 3x, 42 + 3y
    Check(number() == "0,0", "with no dot near it the number is in the corner");
    stand(bo, 12.0f, 18.0f);
    Check(number() == "0,0", "staff the map does not show have no dot");
    stand(jo, 12.0f, 18.0f);
    Check(number() == "9,0", "a dot on it moves it aside: " + number());
    stand(jo, 11.0f, 20.0f);
    stand(al, 18.0f, 20.0f);
    Check(number() == "0,8", "with the upper side taken it goes to the lower one: " + number());
    stand(al, 15.0f, 15.0f);
    stand(jo, 15.0f, 17.0f);
    Check(number() == "0,0", "with no place free it stays in the corner: " + number());
}

void TestDraw() {
    Fresh();
    CStaff* const jo = Hire(10, kCleaner, u"Jo");
    CStaff* const al = Hire(11, kCleaner, u"Al");
    OpenMap();
    OpenList();
    Check(Text(kZoneText) == "No patrol zones" && Notice() == "Choose staff and a numbered patrol zone.", "no zones at first");
    Push(kAssign);
    Check(Notice() == "Create or choose a zone first." && Area(jo) == "free", "Assign asks for a zone");
    Key('N');
    Check(Notice() == "Drag on the map. Right-click cancels.", "N asks for a drag");
    Drag(50, 50, 60, 58);
    Check(Text(kZoneText) == "ZONE #1   0 staff" && Notice() == "Zone #1 ready. Select staff, then Assign." && Shown(50, 50, 60, 58),
          "the drag makes a zone of the cells it went over");
    Check(Area(jo) == "free" && Area(al) == "free" && Map() != nullptr && Events().empty(), "it has nobody yet, and the map did not move or close");
    Key('A');
    Check(Area(jo) == "50,50 60,58" && Area(al) == "free" && Text(kRow) == "Jo   #1", "A sends the selected worker there");
    Check(Notice() == "Cleaner assigned to zone #1", "and says so");
    Push(kRedraw);
    Drag(50, 50, 60, 58);
    Check(Notice() == "Zone #1 redrawn. Its 1 cleaner keeps to it.", "a zone of one");
    Key(kTab);
    Push(kAssign);
    Check(SelectedRow() == 1 && Area(al) == "50,50 60,58" && Text(kZoneText) == "ZONE #1   2 staff", "Tab, then Assign: the second worker too");

    Push(kRedraw);
    Drag(70, 72, 62, 61);   // from the lower right to the upper left
    Check(Area(jo) == "62,61 70,72" && Area(al) == "62,61 70,72" && Text(kZoneText) == "ZONE #1   2 staff", "Redraw moves the zone and its staff");
    Check(Notice() == "Zone #1 redrawn. Its 2 cleaners keep to it.", "and says that they are still in it: " + Notice());
    gLegal = false;
    Push(kRedraw);
    Drag(20, 20, 30, 30);
    Check(Area(jo) == "62,61 70,72" && Notice() == "No accessible park land in that area.", "but not to where the original allows no patrol");
    Push(kNewZone);
    Drag(20, 20, 30, 30);
    Check(Text(kZoneText) == "ZONE #1   2 staff" && !Shown(20, 20, 30, 30), "nor is a new zone made there");
    gLegal = true;

    // giving up
    Key('N');
    Check(Text(kZoneText) == "New zone", "a new zone is being drawn");
    Mouse(kPress, 0, At(20, 20));
    Mouse(kMove, At(30, 30), 0);
    Check(Shown(20, 20, 30, 30), "the box shows while the button is down");
    Mouse(kPress, 1, At(30, 30));
    Check(Notice() == "Drawing cancelled." && MapField<int32_t>(0x200a8) == 0, "the right button gives up, and does not drag the map");
    Mouse(kRelease, 0, At(30, 30));
    Mouse(kRelease, 1, At(30, 30));
    Check(Text(kZoneText) == "ZONE #1   2 staff" && !Shown(20, 20, 30, 30), "no zone is made then");
    Key('N');
    Key(kEscape);
    Check(Map() != nullptr && Notice() == "Drawing cancelled.", "Escape gives up too, and the map stays open");
    Drag(20, 20, 30, 30);
    Check(Text(kZoneText) == "ZONE #1   2 staff", "a drag then makes nothing");
    Mouse(kPress, 1, At(50, 50));
    Check(MapField<int32_t>(0x200a8) == 1, "with nothing to give up the right button drags the map as ever");
    Mouse(kRelease, 1, At(50, 50));

    // the edges and a small map
    Key('N');
    Mouse(kPress, 0, At(0, 0));
    Mouse(kRelease, 0, 0x07ff0000);
    Check(Shown(1, 1, 126, 126) && Text(kZoneText) == "ZONE #2   0 staff", "a drag past the edges ends at the border");
    const int updates = gUpdates;
    Mouse(kMove, At(50, 50), 0);
    Mouse(kMove, At(51, 51), 0);
    Check(gUpdates == updates, "a move without a drag draws nothing again");
    Push(kDelete);
    Check(Notice() == "Zone removed; its staff roam freely." && Area(jo) == "62,61 70,72" && Text(kZoneText) == "ZONE #1   2 staff", "Delete takes a zone");
    Push(kFree);
    Check(Area(al) == "free" && Area(jo) == "62,61 70,72" && Text(kZoneText) == "ZONE #1   1 staff" && Notice() == "Cleaner now roams freely.",
          "Free roam frees the selected worker only");
    Push(kDelete);
    Check(Area(jo) == "free" && Text(kZoneText) == "No patrol zones" && Clean(), "deleting a zone frees its staff");
    Key(kEscape);
    Check(Map() == nullptr, "Escape closes the map");
    gMapSize = 64;
    gCameraTarget[0] = gCameraTarget[2] = 320.0f;
    OpenMap();
    OpenList();
    Key('N');
    Mouse(kPress, 0, At(10, 10));
    Mouse(kRelease, 0, At(63, 63));
    Key('A');
    Check(Area(jo) == "10,10 62,62", "on a smaller map the border is that map's");
    CloseMap();
    gCameraTarget[0] = gCameraTarget[2] = 640.0f;
}

void TestGiveUp() {   // a new zone that is not made leaves the selection as it was
    Fresh();
    Hire(10, kCleaner, u"Jo", 30, 30, 40, 40);
    Hire(11, kCleaner, u"Al", 60, 60, 70, 70);
    Hire(12, kMechanic, u"Max", 80, 80, 90, 90);
    OpenMap();
    OpenList();
    Push(kNextZone);
    const auto back = [] { return Text(kZoneText) == "ZONE #2   1 staff" && Zone(60, 60, 70, 70) == kYellow; };
    Push(kNewZone);
    Check(Text(kZoneText) == "New zone" && Zone(60, 60, 70, 70) == kRed, "no zone is selected while a new one is drawn");
    Mouse(kPress, 1, At(50, 50));
    Check(back(), "the right button selects the zone again that was selected before: " + Text(kZoneText));
    Mouse(kRelease, 1, At(50, 50));
    Key('N');
    Key(kEscape);
    Check(back(), "so does Escape: " + Text(kZoneText));
    Push(kNewZone);
    Push(kNewZone);
    Key(kEscape);
    Check(back(), "after New zone twice too: " + Text(kZoneText));
    gLegal = false;
    Push(kNewZone);
    Drag(20, 20, 25, 25);
    gLegal = true;
    Check(back(), "and a place that is not allowed: " + Text(kZoneText));
    Push(kNewZone);
    Push(kNextKind);
    Check(Text(kZoneText) == "ZONE #3   1 staff", "another job shows its own first zone: " + Text(kZoneText));
    Key(kEscape);
}

void TestJobNames() {   // the game's own words for the staff, which its editions and languages have different
    static const char* const kUs[] = {"Janitor", "Janitors", "Mechanic", "Mechanics", "Entertainer", "Entertainers", "Guard", "Guards", "Researcher", "Researchers"};
    static const char* const kOther[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J"};
    const auto names = [] {
        Fresh();
        Hire(10, kCleaner, u"Jo", 30, 30, 40, 40);
        OpenMap();
        OpenList();
        Push(kFree);
        std::string all = Notice() + " " + Text(kTitle);
        for (int i = 0; i < 3; ++i) {
            Push(kNextKind);
            all += " " + Text(kTitle);
        }
        CloseMap();
        return all;
    };
    const std::string own = "Cleaner now roams freely. CLEANERS MECHANICS GUARDS ENTERTAINERS";
    gText.mResourcePointers[1] = gText.mResourcePointers[17] = gArtwork;
    gText.mLanguageId = 0x409;
    gJobs = kUs;
    Check(names() == "Janitor now roams freely. JANITORS MECHANICS GUARDS ENTERTAINERS", "the US edition's names of the staff: " + names());
    gText.mLanguageId = 0x407;
    gJobs = kOther;
    Check(names() == own, "in another language the list stays in English");
    gText.mLanguageId = 0x809;
    gJobs = nullptr;
    Check(names() == own, "with no name in the table it has its own");
    gText.mResourcePointers[1] = gText.mResourcePointers[17] = nullptr;
    Check(names() == own, "and with no table");
}

void TestSelect() {
    Fresh();
    Hire(10, kCleaner, u"Jo", 30, 30, 50, 50);
    Hire(11, kCleaner, u"Al", 40, 40, 60, 60);
    Hire(12, kCleaner, u"Bo", 45, 45, 70, 70);
    OpenMap();
    OpenList();
    Click(47, 47);
    const std::string first = Text(kZoneText);
    Click(47, 47);
    const std::string second = Text(kZoneText);
    Click(47, 47);
    Check(first == "ZONE #2   1 staff" && second == "ZONE #3   1 staff" && Text(kZoneText) == "ZONE #1   1 staff",
          "clicks on overlapping zones go from one to the next");
    Click(70, 70);
    Check(Text(kZoneText) == "ZONE #3   1 staff", "a click on a zone's last cell selects it");
    Click(71, 71);
    Check(Text(kZoneText) == "ZONE #3   1 staff" && Map() != nullptr && Events().empty(), "a click beside the zones does nothing, the map stays");
    Push(kNextZone);
    Check(Text(kZoneText) == "ZONE #1   1 staff", "Zone > goes round");
    Push(kPrevZone);
    Check(Text(kZoneText) == "ZONE #3   1 staff", "< Zone too");
    Push(kRow + 1);
    Check(SelectedRow() == 1 && Map() != nullptr, "a click on a row selects the worker");
    gTicks += 600;
    Push(kRow + 1);
    Check(Map() != nullptr, "a slow second click does not count as a double click");
    gTicks += 300;
    gStatusPanel = nullptr;
    Push(kRow + 1);
    Check(Map() == nullptr && gStatusPanel == gThingArray[11].mThing, "a quick one closes the map and opens the worker's own panel");
    gTicks += 10000;
}

void TestPages() {
    Fresh();
    for (int32_t i = 0; i < 500; ++i) Hire(100 + i, kCleaner, u"Cleaner");
    OpenMap();
    OpenList();
    Check(Text(kPageText) == "1-8 / 500", "500 staff: the first page");
    for (int i = 0; i < 8; ++i) Key(kTab);
    Check(Text(kPageText).rfind("9-16", 0) == 0 && SelectedRow() == 0, "Tab goes on to the next page");
    Key(kTab, 1);
    Check(Text(kPageText) == "1-8 / 500" && SelectedRow() == 7, "Shift+Tab goes back");
    for (int i = 0; i < 8; ++i) Key(kTab, 2);
    Check(Text(kPageText).rfind("497-500", 0) == 0 && SelectedRow() == 3, "from the first worker to the last");
    Check(16 * Text(kPageText).size() <= 236, "a long page text leaves the total out: " + Text(kPageText));
    Push(kNextPage);
    Check(Text(kPageText).rfind("497-500", 0) == 0, "there is no page after the last");
    for (int i = 0; i < 80; ++i) Push(kPrevPage);
    Check(Text(kPageText) == "1-8 / 500", "nor one before the first");
    CloseMap();
}

void TestKeys() {
    Fresh();
    CStaff* const jo = Hire(10, kCleaner, u"Jo");
    Hire(11, kCleaner, u"Al", 30, 30, 40, 40);
    OpenMap();
    OpenList();
    Key('A', 4);
    Key('A', 8);
    Check(Area(jo) == "free", "Ctrl+A and its like are left alone");
    Key(0x61);     // the number pad's 1, as HandleTyping sends it
    Key(0x6e00);   // and its point
    Check(Area(jo) == "free" && Notice() == "Choose staff and a numbered patrol zone.", "the number pad's keys are not A and N");
    Tell(Map(), kUp, 'A', 0);
    Tell(Map(), kUp, kTab, 0);
    Check(Area(jo) == "free" && SelectedRow() == 0, "the end of a key press does nothing");
    Key('A');
    Check(Area(jo) == "30,30 40,40", "A assigns");
    gEvents.clear();
    Key(0x2500);
    Check(Events() == "move 0", "the arrow keys still move the map");
    Key(kEscape);
    Check(Map() == nullptr, "with nothing being drawn Escape closes the map");
}

void TestStale() {   // people who leave while the list is open
    Fresh();
    Hire(10, kCleaner, u"Jo", 30, 30, 40, 40);
    CStaff* const al = Hire(11, kCleaner, u"Al", 30, 30, 40, 40);
    OpenMap();
    OpenList();
    gThingArray[10].mThing = nullptr;
    Push(kFree);
    Check(Area(al) == "30,30 40,40", "the row of a worker who has left is not used");
    Check(Text(kPageText) == "1-1 / 1" && Text(kRow).rfind("Al", 0) == 0, "and is gone from the list");
    Hire(11, 1, u"A visitor");
    Push(kNextZone);
    Check(Text(kPageText) == "0-0 / 0" && Text(kZoneText) == "ZONE #1   0 staff", "nor is one whose place in the park's table is another's now");
    Push(kDelete);
    Check(Area(static_cast<CStaff*>(gThingArray[11].mThing)) == "free", "deleting the zone touches neither");
    CloseMap();
    Check(!PatrolManagerShown(), "the list goes with the map");
    OpenMap();
    Check(Pane() == nullptr && gOutlines.empty(), "the next map starts without the list");
    CloseMap();
}

void TestFile() {
    Fresh();
    CStaff* const jo = Hire(10, kCleaner, u"Jo");
    OpenMap();
    OpenList();
    Key('N');
    Drag(50, 50, 60, 58);
    Key('N');
    Drag(20, 20, 30, 30);
    Check(gFiles.size() == 1 && gFiles[kFile] == Zones("1 5 50 50 60 58\n2 5 20 20 30 30\n"), "new zones are kept in a file of the mod's own");
    const int writes = gWrites;
    Push(kPrevZone);
    Key('A');
    CloseMap();
    Check(Area(jo) == "50,50 60,58" && gWrites == writes, "it is written only when a zone changes");
    gWorld->mTurn = 1200;
    OpenMap();
    OpenList();
    Check(Text(kRow) == "Jo   #1" && Shown(20, 20, 30, 30) && Text(kZoneText) == "ZONE #1   1 staff", "the next time all zones and numbers are back");
    CloseMap();

    gWorld->mTurn = 900;   // an older save of the park, or a new park
    OpenMap();
    OpenList();
    Check(Text(kRow) == "Jo   #1" && !Shown(20, 20, 30, 30), "a park that has run less long has only the zones its staff are in");
    Push(kNextZone);
    Push(kCloseList);
    OpenList();
    CloseMap();
    const std::string older = Zones("1 5 50 50 60 58\n2 5 20 20 30 30\n");
    Check(gFiles.size() == 1 && gFiles[kFile] == older && gWrites == writes, "and looking at them does not touch the older park's file");
    const char* const kKept = "users/Hal/patrol-zones-1000.txt";
    OpenMap();
    OpenList();
    gRefuseMove = true;
    Key('N');
    Drag(70, 70, 80, 80);
    Check(Notice() == kUnsaved && gFiles.size() == 1 && gFiles[kFile] == older, "nor does a change there when the older file cannot be put aside");
    gRefuseMove = false;
    gFiles[kKept] = "taken";
    Key('N');
    Drag(80, 80, 90, 90);
    Check(Notice() == kUnsaved && gFiles.size() == 2 && gFiles[kFile] == older && gFiles[kKept] == "taken", "or when that name is taken");
    gFiles.erase(kKept);
    Push(kFree);
    Check(Notice() == "The other zone file is kept as patrol-zones-1000.txt." && gFiles.size() == 2 && gFiles[kKept] == older &&
              gFiles[kFile] == Zones("1 5 50 50 60 58\n2 5 70 70 80 80\n3 5 80 80 90 90\n", 900),
          "the player's next change keeps the older file by another name and saves this park's zones");
    Key('N');
    Drag(90, 90, 100, 100);
    Check(gFiles.size() == 2 && gFiles[kKept] == older && Notice().find("kept") == std::string::npos, "once");
    CloseMap();

    const auto openFiles = [&](const std::map<std::string, std::string>& files) {
        CloseMap();
        gFiles = files;
        gWorld->mTurn = 1000;
        OpenMap();
        OpenList();
        bool inside = true;   // nothing is drawn on or past the map's border
        for (int32_t y = 0; y < kPicture; ++y)
            for (int32_t x = 0; x < kPicture; ++x)
                if ((x < 18 || y < 45 || x >= 15 + 3 * 127 || y >= 42 + 3 * 127) && Seen(x, y) != kNothing) inside = false;
        return inside ? ZoneCount() : 1000;
    };
    const auto open = [&](const std::string& text) { return openFiles({{kFile, text}}); };
    jo->CancelPatrolArea();
    Check(open(Zones("9 5 20 20 30 30\n")) == 1 && Text(kZoneText) == "ZONE #9   0 staff", "a good file");
    Check(open("") == 0 && open("Something else\n1000\n9 5 20 20 30 30\n") == 0 && open("TPW patrol zones 1") == 0, "an empty or foreign file is not used");
    Check(open(Zones("", 1001) + "9 5 20 20 30 30\n") == 0, "nor one from later in the park's life");
    Check(open("TPW patrol zones 1\n9999999999 5 20 20 30 30\n") == 0, "nor one with an impossible time");
    open(Zones("1 3 20 20 30 30\n2 8 20 20 30 30\n"));
    Key('N');
    Drag(60, 60, 70, 70);
    Check(Text(kZoneText) == "ZONE #1   0 staff" && gFiles[kFile] == Zones("1 5 60 60 70 70\n"), "zones of a job that does not patrol are dropped for good");
    Check(open(Zones("0 5 20 20 30 30\n10000 5 20 20 30 30\n1 3 20 20 30 30\n2 8 20 20 30 30\n3 5 0 20 30 30\n4 5 20 0 30 30\n"
                     "5 5 20 20 127 30\n6 5 20 20 30 127\n7 5 31 20 30 30\n8 5 20 31 30 30\n")) == 0,
          "zones with an impossible number, job or place are left out");
    Check(open(Zones("9 5 20 20 30 30\n9 5 40 40 50 50\n")) == 1 && Shown(20, 20, 30, 30), "two zones cannot have one number");
    Check(open(Zones("9 5 20 20 30 30\n-1 5 1 1 2 2\n")) == 1 && open(Zones("9 5 20 20 30 30\n8 5 20 99999999999999999999 30 30\n")) == 1,
          "after something that is no number the rest is not read");
    Check(open(Zones("9 5 20 20 30")) == 0, "a zone cut short is left out");
    std::string many;
    for (int i = 1; i <= 300; ++i) many += std::to_string(i) + " 5 20 20 30 30\n";
    Check(open(Zones(many)) == 200, "no more than 200 zones are read");
    Key('N');
    Check(Notice() == "No more zones: delete one first.", "and no more than 200 made");
    while (many.size() <= 16384) many += many;
    Check(open(Zones(many)) == 0, "a file that is too large is not read at all");
    Check(open(Zones("9999 5 20 20 30 30\n1 5 40 40 50 50\n")) == 2, "the highest number there is");
    Key('N');
    Drag(60, 60, 70, 70);
    Check(Text(kZoneText) == "ZONE #2   0 staff", "after it the first free number is used");

    // a game that stopped while the new file took the old one's place
    const std::string whole = Zones("9 5 20 20 30 30\n");
    Check(openFiles({{kNewFile, whole}}) == 1 && Text(kZoneText) == "ZONE #9   0 staff" && gFiles.size() == 1 && gFiles[kNewFile] == whole,
          "with only the new file there its zones are read");
    Key('N');
    Drag(60, 60, 70, 70);
    Check(gFiles.size() == 1 && gFiles[kFile] == Zones("9 5 20 20 30 30\n10 5 60 60 70 70\n"), "and the next change makes it the zone file");
    Check(openFiles({{kNewFile, whole.substr(0, whole.size() - 1)}}) == 0 && openFiles({{kNewFile, ""}}) == 0, "a new file that was cut short is not used");
    Check(openFiles({{kFile, whole}, {kNewFile, Zones("8 5 40 40 50 50\n1 5 60 60 70 70\n")}}) == 1 && Text(kZoneText) == "ZONE #9   0 staff",
          "nor one beside the zone file");
    open(Zones("9999 5 20 20 30 30\n1 5 40 40 50 50\n"));
    Key('N');
    Drag(60, 60, 70, 70);

    // a disk that fails
    const std::string good = gFiles[kFile];
    gShortWrite = true;
    Push(kDelete);
    Check(Notice() == kUnsaved && gFiles.size() == 1 && gFiles[kFile] == good,
          "a write that fails says so and leaves the old file as it was");
    gShortWrite = false;
    gRefuseOpen = true;
    Push(kDelete);
    Check(Notice() == kUnsaved && gFiles[kFile] == good, "as does a disk that takes no file");
    gRefuseOpen = false;
    gRefuseMove = true;
    Key('N');
    Drag(60, 60, 70, 70);
    const std::string last = gFiles[kNewFile];
    Check(Notice() == kUnsaved && gFiles.size() == 1 && last.find(" 5 60 60 70 70\n") != std::string::npos,
          "and one that does not let it take the old one's place: the zones are whole in the new file");
    Key('A');
    Check(Area(jo) == "60,60 70,70", "the staff's areas do not need the file");
    Push(kFree);
    Check(Notice() == kUnsaved && gFiles.size() == 1 && gFiles[kNewFile] == last, "the only file there is is not written over");
    gRefuseMove = false;
    CloseMap();
    OpenMap();
    OpenList();
    Check(Shown(60, 60, 70, 70) && gFiles.size() == 1 && gFiles[kNewFile] == last, "and the next time its zones are back");
    CloseMap();

    // the staff's own areas get numbers, which are kept once the player changes something
    Fresh();
    Hire(10, kCleaner, u"Jo", 30, 30, 40, 40);
    OpenMap();
    OpenList();
    CloseMap();
    Check(gFiles.empty(), "looking at the list writes no file");
    OpenMap();
    OpenList();
    Push(kFree);
    Check(gFiles.size() == 1 && gFiles[kFile] == Zones("1 5 30 30 40 40\n"), "a zone its last worker leaves is kept");
    CloseMap();
    Hire(10, kCleaner, u"Cy");

    // no file
    TheGameType().mType = kGameTypeOnline;
    gFiles.clear();
    gFiles[kFile] = Zones("9 5 20 20 30 30\n");
    OpenMap();
    OpenList();
    Check(!Shown(20, 20, 30, 30), "in an online park the file is not read");
    Key('N');
    Drag(40, 40, 50, 50);
    CloseMap();
    Check(gFiles.size() == 1 && gFiles[kFile] == Zones("9 5 20 20 30 30\n"), "nor written");
    TheGameType().mType = kGameTypeNormal;
    gUserInfo->mGameUser = -1;
    gFiles.clear();
    OpenMap();
    OpenList();
    Key('N');
    Drag(40, 40, 50, 50);
    CloseMap();
    Check(gFiles.empty(), "without a player there is no file");
}

void TestNames() {
    Fresh();
    Hire(10, kCleaner, u"Bartholomew Featherstonehaugh Jr", 30, 30, 40, 40);
    OpenMap();
    OpenList();
    const std::string row = Text(kRow);
    Check(row.size() * 16 <= 490 && row.rfind("Bartholomew Feathers", 0) == 0 && row.substr(row.size() - 6) == ".   #1", "a long name is cut to its row: " + row);
    Check(Area(static_cast<CStaff*>(gThingArray[10].mThing)) == "30,30 40,40", "and the worker's area is as it was");
    CloseMap();
}

void TestNoNames() {   // the game gives the staff its own cheats make no name
    static const char* const kUs[] = {"Janitor", "Janitors", "Mechanic", "Mechanics", "Entertainer", "Entertainers", "Guard", "Guards", "Researcher", "Researchers"};
    static const char* const kLong[] = {"Assistant to the head cleaner of the park", "Cleaners", "B", "B", "C", "C", "D", "D", "E", "E"};
    const auto rows = [] {
        std::string all;
        for (int i = 0; i < 8; ++i)
            if (Seen(In(kRow + i))) all += "[" + Text(kRow + i) + "]";
        return all;
    };
    Fresh();
    Hire(12, kCleaner, u"Jo");
    Hire(15, kCleaner, u"", 30, 30, 40, 40);
    Hire(16, kCleaner, u"");
    Hire(1207, kCleaner, u"");
    Hire(20, 6, u"");
    OpenMap();
    OpenList();
    Check(rows() == "[Jo   free][Cleaner 15   #1][Cleaner 16   free][Cleaner 1207   free]", "staff without a name have their job and a number: " + rows());
    Push(kNextKind);
    Push(kNextKind);
    Check(rows() == "[Guard 20   free]", "in each of the lists: " + rows());
    CloseMap();
    gThingArray[15].mThing = nullptr;
    Hire(9, kCleaner, u"");
    OpenMap();
    OpenList();
    Check(rows() == "[Cleaner 9   free][Jo   free][Cleaner 16   free][Cleaner 1207   free]", "the number stays when the list changes: " + rows());
    Push(kRow + 2);
    Push(kFree);
    Check(rows() == "[Cleaner 9   free][Jo   free][Cleaner 16   free][Cleaner 1207   free]" && SelectedRow() == 2, "and while it is open");
    CloseMap();
    gText.mResourcePointers[1] = gText.mResourcePointers[17] = gArtwork;
    gText.mLanguageId = 0x409;
    gJobs = kUs;
    OpenMap();
    OpenList();
    Check(Text(kRow) == "Janitor 9   free", "the job is the game's own word: " + Text(kRow));
    CloseMap();
    gJobs = kLong;
    OpenMap();
    OpenList();
    const std::string row = Text(kRow + 3);
    Check(row.size() * 16 <= 490 && row.rfind("Assistant", 0) == 0 && row.size() > 13 && row.substr(row.size() - 13) == ". 1207   free", "a long one is cut, not the number: " + row);
    CloseMap();
    gJobs = nullptr;
    gText.mResourcePointers[1] = gText.mResourcePointers[17] = nullptr;
}

}  // namespace

int main() {
    gWorld = static_cast<CWorld*>(std::calloc(1, sizeof(CWorld)));
    gUserInfo = static_cast<CFSUserInfo*>(std::calloc(1, sizeof(CFSUserInfo)));
    new (static_cast<void*>(&gTPGlobals.mWideSeparator)) TbDynamicStringTemplate<char16_t>(u"/");
    gUIRootWindow = new InterfaceWindow(nullptr, 1, 1, 0, 0, 2048, 1536);
    gGameWindow = new InterfaceWindow(gUIRootWindow, 1, 2, 0, 0, 2048, 1536);
    TestOff();
    TestListClosed();
    TestOpen();
    TestNumbers();
    TestDots();
    TestDraw();
    TestGiveUp();
    TestJobNames();
    TestSelect();
    TestPages();
    TestKeys();
    TestStale();
    TestFile();
    TestNames();
    TestNoNames();
    Switch(false);
    if (gFailures == 0) std::printf("all passed\n");
    else std::printf("%d failed\n", gFailures);
    return gFailures == 0 ? 0 : 1;
}
