// The tests of the Admission price guide: the port's ticket panel (src/game/ui/ui_entryPricePanel.cpp) and the guide
// (src/game/ui/AdmissionGuide.cpp), with the mod off and on, and the guide's prices against the game's own visitor
// (CPerson::FeelingAboutEntryFee, src/game/people/PersonQueue.cpp). The windows, the drawing and the park are fakes here.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "AdmissionGuide.h"
#include "Debug.h"
#include "FS_Online.h"
#include "FillLenderList.h"
#include "InterfaceFont.h"
#include "InterfaceWindow.h"
#include "MainBalance.h"
#include "ThingReceivers.h"
#include "UI_Base.h"
#include "World.h"
#include "analyser.h"
#include "mods.h"
#include "platform/arena.h"
#include "ui_DrawObject.h"
#include "ui_controls.h"
#include "ui_main.h"

namespace tpw::mods {
void SwitchOn_admission_guide(Hooks& hooks);   // admission_guide.cpp; the launcher's catalog declares it too
}

void CreateEntryPricePanel();
int32_t EntryPricePanelMsg(InterfaceWindow* window, int32_t message, int32_t a, int32_t b);

namespace {

int gFailures = 0;

void Check(bool ok, const std::string& what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++gFailures;
}

constexpr int32_t kFrameId = 0x6e100;
constexpr int32_t kNameId = kFrameId + 1;
constexpr int32_t kValueId = kFrameId + 101;
constexpr int32_t kNoteId = kFrameId + 106;

int32_t gPoints;         // the park's attraction points
int gPointsAsked;        // how often they were added up
int gRandomDrawn;        // how many random numbers were drawn
uint32_t gNextRandom;
int gLookups;            // how many windows were looked for
int gCalls;              // how many calls the original's code made (the off run is compared with the on run)
int gWrites;             // how many texts were put into windows
std::string gFrameArt;   // the draw object the guide's frame asked for
std::map<const InterfaceWindow*, std::u16string> gTexts;
std::vector<int32_t> gDefaults;   // the messages that reached the panel's default handler
alignas(16) uint8_t gBank[0x400];
alignas(16) uint8_t gAnalyser[64];
alignas(16) uint8_t gPerson[0x400];
alignas(16) uint8_t gThing[64];
alignas(16) uint8_t gFont[1024];
alignas(16) uint8_t gArtwork[1024];

}  // namespace

namespace tpw {
uint8_t* gArenaBase = gThing;
void* ArenaAlloc(std::size_t size) { return std::calloc(1, size); }
bool InArena(const void*) { return true; }
void ArenaFree(void* block) { std::free(block); }
}  // namespace tpw

// ---- the park
CWorld* gWorld;
CWorld* gGameWorld;
CMainBalance::~CMainBalance() {}
const BalanceDescription* CMainBalance::GetBalanceDescription(int32_t) { return nullptr; }
BalanceValue* CMainBalance::GetBalanceValuesStart() { return mValues; }
void CBalanceTable::Init() {}
CMainBalance gMainBalance;
CThingArrayEntry gThingArray[kThingArraySize];
CBankAccount* CWorld::GetBankAccount() { return reinterpret_cast<CBankAccount*>(gBank); }
CParkAnalyser* CWorld::GetParkAnalyser() { return reinterpret_cast<CParkAnalyser*>(gAnalyser); }
uint32_t CWorld::GetRand() {
    ++gRandomDrawn;
    return gNextRandom;
}
int32_t CWorld::IsParkClosed() const { return 0; }
void CWorld::SetParkOpenOrClosed(int32_t, int32_t) {}
void CBankAccount::SetAdmissionFee(uint32_t) {}
int32_t CParkAnalyser::GetTotalParkAttractionPoints() {
    ++gPointsAsked;
    return gPoints;
}
void CParkAnalyser::OfferOpinionOn(int32_t, uint8_t) {}
void CTRACE(uint32_t, const char*, ...) {}
void GAME_ASSERTMSG(int32_t, const char*, ...) {}
CGameType::CGameType() { mType = kGameTypeNormal; }

// ---- the windows: a tree with places and texts
InterfaceWindow* gParkScreenWindow;
InterfaceWindow* gGameWindow;
InterfaceWindow::InterfaceWindow(InterfaceWindow* parent, int32_t attributes, int32_t id, int16_t left, int16_t top, int16_t right,
                                 int16_t bottom) {
    mParent = parent;
    mChild = nullptr;
    mNext = nullptr;
    mAttributes = attributes;
    mId = id;
    mRect.mLeft = left;
    mRect.mTop = top;
    mRect.mRight = right;
    mRect.mBottom = bottom;
    if (parent == nullptr) return;
    mZ = static_cast<int16_t>(parent->mZ + 2);
    InterfaceWindow** link = &parent->mChild;
    while (*link != nullptr) link = &(*link)->mNext;
    *link = this;
}
InterfaceWindow::~InterfaceWindow() {}
void InterfaceWindow::DrawFunction() {}
void InterfaceWindow::CalcClientArea() {}
int32_t InterfaceWindow::WhatAmI() { return 1; }
void InterfaceWindow::ClientDraw() {}
int16_t InterfaceWindow::Enable(int16_t) { return 0; }
int32_t InterfaceWindow::operator-(InterfaceWindow&) { return 0; }
int32_t InterfaceWindow::SetValue(int32_t) { return 1; }
int32_t InterfaceWindow::GetValue() { return 0; }
int32_t InterfaceWindow::SetText(char16_t*) { return 1; }
char16_t* InterfaceWindow::GetText() { return nullptr; }
int32_t InterfaceWindow::GetHelpText() { return 0; }
InterfaceWindow* InterfaceWindow::CreateObject(int32_t, int32_t attributes, int32_t id, int16_t left, int16_t top, int16_t right,
                                               int16_t bottom) {
    return new InterfaceWindow(this, attributes, id, left, top, right, bottom);
}
// The panel of gEntryPriceScript, with the windows the code asks for at their places in it.
InterfaceWindow* InterfaceWindow::Build(int16_t*, InterfaceWindowCallback) {
    InterfaceWindow* panel = CreateObject(1, 1, 0x4f3a9, 328, 130, 1720, 901);
    panel->CreateObject(1, 1, 0x4f3af, 400, 150, 1500, 220);
    panel->CreateObject(1, 1, 0x4f3b0, 773, 380, 1197, 440);
    panel->CreateObject(1, 1, 0x4f3ae, 773, 446, 1197, 619);
    panel->CreateObject(1, 1, 0x4f3b1, 1350, 678, 1555, 847);
    panel->CreateObject(1, 1, 0x4f3ac, 1568, 300, 1670, 400);
    return panel;
}
InterfaceWindow* InterfaceWindow::GetWindow(int32_t id) {
    ++gLookups;
    for (InterfaceWindow* child = mChild; child != nullptr; child = child->mNext) {
        if (child->mId == id) return child;
    }
    return nullptr;
}
void InterfaceWindow::setZ(int16_t z) { mZ = z; }
void InterfaceWindow::SetCallbackFunction(InterfaceWindowCallback) { ++gCalls; }
void InterfaceWindow::SetDrawObject(InterfaceDrawObject* object) { mDrawObject = object; }
void InterfaceWindow::SetClientDrawObject(InterfaceDrawObject* object) {
    ++gCalls;
    mClientDrawObject = object;
}
void InterfaceWindow::SetFont(InterfaceFont*) { ++gCalls; }
void InterfaceWindow::SetFontJust(int32_t, int32_t) { ++gCalls; }
void InterfaceWindow::SetFontWrap(int32_t, int32_t) {}
void InterfaceWindow::SetFontColour(int32_t, int32_t, int32_t, int32_t) { ++gCalls; }
void InterfaceWindow::SetClientDrawText(char16_t* text) {
    ++gWrites;
    gTexts[this] = text;
}
int32_t InterfaceWindow::CallDefaultWindowHandler(int32_t, int32_t, int32_t) { return 1; }
void InterfaceVaryBox::SetMinMaxValues(int32_t*, int32_t*) {}
void InterfaceVaryBox::SetInc(int32_t*) {}
int32_t InterfaceButton::SetState(int8_t, int8_t) { return 1; }
InterfaceDrawObject* DrawObjectLibrary::FindDrawObject(char* name) {
    gFrameArt = name;
    return reinterpret_cast<InterfaceDrawObject*>(gArtwork);
}
InterfaceFont* GetFontTableEntry(uint32_t) { return reinterpret_cast<InterfaceFont*>(gFont); }

#define TPW_TEXT_(x) #x
#define TPW_TEXT(x) TPW_TEXT_(x)
#define TPW_NAMED(name) __asm__(TPW_TEXT(__USER_LABEL_PREFIX__) name)
extern "C" {
void FakeTextSpriteCtor(void* self, void* data) TPW_NAMED("_ZN25InterfaceTextObjectSpriteC1EPv");
void FakeTextSpriteCtor(void*, void*) {}
}

// ---- the panel's other callees
namespace entry_callee {
void WindowEnable(InterfaceWindow*, int16_t) {}
}  // namespace entry_callee
namespace lender_callee {
void* OperatorNew(uint32_t size) { return std::calloc(1, size * 2); }
void CashCtor(void*) {}
void SpriteCtor(void*) {}
void WindowSetValue(InterfaceWindow*, int32_t) {}
}  // namespace lender_callee
bool UIMain_CheckPanel() { return true; }
void SetLastPanel(int32_t, int32_t) {}
void UIMain_SetPanel(InterfaceWindow*) {}
char16_t* UIMain_GetObjectName(CObject*) { return const_cast<char16_t*>(u"Park"); }
void UIMain_SetTitleText(InterfaceWindow*, int32_t, char16_t*) {}
const char16_t* UIMain_GetString(int32_t) { return u"Admission"; }
void UIMain_AdvisorMessage(AdvisorMessage) { ++gCalls; }
void UIMain_CancelAdvisorMessage(AdvisorMessage) {}
int32_t UIMain_DefaultPanelMsg(InterfaceWindow*, int32_t message, int32_t, int32_t) {
    gDefaults.push_back(message);
    return 55;
}
void UI_TITLE_COLOUR(InterfaceWindow*) {}
int32_t UI_SendMessage(InterfaceWindow*, int32_t, int32_t, int32_t) { return 0; }
void ShowEditParkNamePanel() {}
void CreateLoansPanel() {}
void CreateFinancePanel() {}
void CreateStaffCostsPanel() {}

namespace {

CWorld* gTheWorld;

void Switch(bool on) {
    tpw::mods::Hooks hooks;
    if (on) tpw::mods::SwitchOn_admission_guide(hooks);
    gModAdmissionGuide = hooks.admissionGuide;
}

// The game's own balance, as its files set it.
void OwnBalance() {
    gMainBalance.mValues[13].mInteger = 4;
    gMainBalance.mValues[14].mInteger = 20;
    gMainBalance.mValues[15].mFloat = 0.75f;
    gMainBalance.mValues[16].mFloat = 1.25f;
    gMainBalance.mValues[17].mFloat = 2.0f;
}

void Clean() {
    gParkScreenWindow = nullptr;
    gTexts.clear();
    gDefaults.clear();
    gPointsAsked = gRandomDrawn = gCalls = gWrites = 0;
}

InterfaceWindow* Open(int32_t points) {
    Clean();
    gPoints = points;
    CreateEntryPricePanel();
    return gParkScreenWindow;
}

std::string Narrow(const std::u16string& text) { return std::string(text.begin(), text.end()); }

std::string Value(InterfaceWindow* panel, int row) {
    InterfaceWindow* frame = panel->GetWindow(kFrameId);
    InterfaceWindow* window = frame == nullptr ? nullptr : frame->GetWindow(kValueId + row);
    return window == nullptr ? "(none)" : Narrow(gTexts[window]);
}

std::string Values(InterfaceWindow* panel) {
    std::string all;
    for (int row = 0; row < 5; ++row) all += (row == 0 ? "" : " ") + Value(panel, row);
    return all;
}

int32_t Frame(InterfaceWindow* panel) { return EntryPricePanelMsg(panel, 0x1e, 0, 0); }

void TestOff() {
    Switch(false);
    InterfaceWindow* panel = Open(293);
    const int calls = gCalls;
    Check(panel->GetWindow(kFrameId) == nullptr && gWrites == 1, "off: the panel has nothing new");
    ++gTheWorld->mTurn;
    gLookups = 0;
    Check(Frame(panel) == 55 && gDefaults == std::vector<int32_t>{0x1e} && gPointsAsked == 0 && gWrites == 1 && gLookups == 0,
          "off: a frame of the panel goes to the default handler and nothing else");
    Switch(true);
    panel = Open(293);
    Check(gCalls > calls, "on: the panel is built with the guide");
    Check(Frame(panel) == 55 && gDefaults == std::vector<int32_t>{0x1e}, "on: a frame still goes to the default handler");
}

void TestLayout() {
    Switch(true);
    InterfaceWindow* panel = Open(293);
    InterfaceWindow* frame = panel->GetWindow(kFrameId);
    Check(frame != nullptr && gFrameArt == "!f_plain", "on: the guide has the game's own plain frame");
    if (frame == nullptr) return;
    auto apart = [](const InterfaceWindow* a, const InterfaceWindow* b) {
        return a->mRect.mRight <= b->mRect.mLeft || b->mRect.mRight <= a->mRect.mLeft || a->mRect.mBottom <= b->mRect.mTop ||
               b->mRect.mBottom <= a->mRect.mTop;
    };
    auto inside = [](const InterfaceWindow* a, const InterfaceWindow* b) {
        return a->mRect.mLeft >= b->mRect.mLeft && a->mRect.mRight <= b->mRect.mRight && a->mRect.mTop >= b->mRect.mTop &&
               a->mRect.mBottom <= b->mRect.mBottom && a->mRect.mLeft < a->mRect.mRight && a->mRect.mTop < a->mRect.mBottom;
    };
    bool clear = inside(frame, panel);
    for (InterfaceWindow* other = panel->mChild; other != nullptr; other = other->mNext) {
        if (other != frame) clear &= apart(frame, other);
    }
    Check(clear, "on: the frame is inside the panel and covers none of its windows");
    Check(frame->mRect.mLeft == panel->GetWindow(0x4f3ae)->mRect.mLeft, "on: it stands right under the price, their left edges in line");
    bool good = true, texts = true, front = true;
    int count = 0;
    for (InterfaceWindow* a = frame->mChild; a != nullptr; a = a->mNext, ++count) {
        good &= inside(a, frame);
        texts &= !gTexts[a].empty();
        front &= a->mZ > frame->mZ && frame->mZ > panel->mZ;
        for (InterfaceWindow* b = a->mNext; b != nullptr; b = b->mNext) good &= apart(a, b);
    }
    Check(good && count == 11, "on: eleven texts, all inside the frame and none over another");
    Check(texts, "on: every one of them says something from the start");
    Check(front, "on: they are in front of the frame, and the frame in front of the panel");
    // What each text needs in the game's font 4, the widest of its four sizes, in the screen's units.
    auto wide = [&](int32_t id, int need) {
        const InterfaceWindow* window = frame->GetWindow(id);
        return window->mRect.mRight - window->mRect.mLeft >= need;
    };
    Check(wide(kNameId + 2, 204) && wide(kValueId + 3, 218) && wide(kNoteId, 484), "on: the longest texts fit on one line");
    Check(Narrow(gTexts[frame->GetWindow(kNameId)]) == "Ideal:" && Narrow(gTexts[frame->GetWindow(kNameId + 4)]) == "Overpriced:",
          "on: the rows go from Ideal to Overpriced");
}

void TestValues() {
    Switch(true);
    struct Case { int32_t points; const char* values; };
    const Case cases[] = {
        {293, "$68-93 $0-58 $59-97 $98-155 $156+"},
        {240, "$60-80 $0-51 $52-84 $85-135 $136+"},
        {0, "$20 - $0-24 $25-39 $40+"},
        {4, "$20-21 - $0-24 $25-39 $40+"},
        {5, "$20-21 $0-15 $16-26 $27-41 $42+"},
        {39900, "$6670-9995 $0-6000 $6001-9999 $10000 -"},
        {80000, "$10000 $0-10000 - - -"},
        {0x7fffffff, "$10000 $0-10000 - - -"},
        {-1, "$10000 $0-10000 - - -"},
    };
    for (const Case& c : cases) {
        const std::string values = Values(Open(c.points));
        Check(values == c.values, "on: " + std::to_string(c.points) + " points: " + values);
    }
}

void TestRefresh() {
    Switch(true);
    InterfaceWindow* panel = Open(293);
    Check(gPointsAsked == 1, "on: the park is added up once as the panel opens");
    gPoints = 240;
    for (int frame = 0; frame < 20; ++frame) Frame(panel);
    Check(gPointsAsked == 1 && Value(panel, 0) == "$68-93", "on: not again in the same game turn, however many frames it lasts");
    ++gTheWorld->mTurn;
    for (int frame = 0; frame < 20; ++frame) Frame(panel);
    Check(gPointsAsked == 2 && Values(panel) == "$60-80 $0-51 $52-84 $85-135 $136+", "on: the next turn brings the new prices, once");
    const int writes = gWrites;
    ++gTheWorld->mTurn;
    Frame(panel);
    Check(gWrites == writes, "on: prices that did not change are not drawn again");
    ++gTheWorld->mTurn;
    gPoints = 0;
    for (int32_t message : {3, 5, 0x10, 0x14, 0x100, 0x800}) EntryPricePanelMsg(panel, message, 1, 1);
    Check(gPointsAsked == 3 && Value(panel, 0) == "$60-80", "on: the panel's other messages leave the guide alone");
    // The panel is closed and opened again, in the same turn and with the same prices.
    panel = Open(240);
    Check(Values(panel) == "$60-80 $0-51 $52-84 $85-135 $136+", "on: opened again it is filled again");
    Check(gRandomDrawn == 0, "on: the guide draws no random number");
}

// The guide against the game's own visitor: every price from 0 to past the last band, for every roll of the visitor.
void TestAgainstVisitor() {
    CPerson* person = reinterpret_cast<CPerson*>(gPerson);
    int wrong = 0, notMost = 0, idealWrong = 0;
    for (int32_t points = 0; points <= 1500; points += points < 60 ? 1 : 13) {
        gPoints = points;
        const AdmissionBands typical = AdmissionBandsFor(static_cast<uint32_t>(points), 5);
        for (uint32_t price = 0; price <= 2 * typical.refuse; ++price) {
            reinterpret_cast<CBankAccount*>(gBank)->mAdmissionFee = price;
            int votes[4] = {0, 0, 0, 0};
            for (uint32_t roll = 0; roll < 3; ++roll) {
                gNextRandom = roll;
                const AdmissionBands b = AdmissionBandsFor(static_cast<uint32_t>(points), 4 + roll);
                const int guide = (b.ideal <= 20 && price <= 20) ? 3 : price >= b.refuse ? 0 : price >= b.complain ? 1 : price <= b.cheap ? 2 : 3;
                const int32_t game = person->FeelingAboutEntryFee();
                wrong += guide != game;
                ++votes[game];
            }
            const int shown = typical.ideal <= 20 ? (price >= typical.refuse ? 0 : price >= typical.complain ? 1 : 3)
                                                  : price >= typical.refuse ? 0 : price >= typical.complain ? 1 : price <= typical.cheap ? 2 : 3;
            notMost += votes[shown] < 2;
        }
        const std::string ideal = Value(Open(points), 0);
        const std::string low = std::to_string(20 + points / 6), high = std::to_string(20 + points / 4);
        idealWrong += ideal != (low == high ? "$" + low : "$" + low + "-" + high);
    }
    Check(wrong == 0, "the bands are the game's own for every roll and price (" + std::to_string(wrong) + " differ)");
    Check(notMost == 0, "the row a price is in is what most visitors think (" + std::to_string(notMost) + " are not)");
    Check(idealWrong == 0, "Ideal goes from the least to the most a visitor finds right");
}

// Balance values no game file has: the guide still says something and never a price below zero.
void TestOddBalance() {
    Switch(true);
    gMainBalance.mValues[13].mInteger = 0;
    Check(Values(Open(100)) == "$120 $0-90 $91-149 $150-239 $240+", "on: a divisor of 0 is no division, as in the game");
    OwnBalance();
    gMainBalance.mValues[14].mInteger = 0;
    Check(Values(Open(0)) == "$0 - - - $0+", "on: a balance with no offset and an empty park");
    OwnBalance();
    gMainBalance.mValues[17].mFloat = 1.0e30f;
    Check(Values(Open(293)) == "$68-93 $0-58 $59-97 $98-10000 -", "on: a refusal price past any ticket");
    OwnBalance();
}

}  // namespace

int main() {
    gTheWorld = static_cast<CWorld*>(std::calloc(1, sizeof(CWorld)));
    gWorld = gGameWorld = gTheWorld;
    static uint8_t root[sizeof(InterfaceWindow)];
    gGameWindow = new (root) InterfaceWindow(nullptr, 0, 1, 0, 0, 2048, 1536);
    OwnBalance();
    TestOff();
    TestLayout();
    TestValues();
    TestRefresh();
    TestAgainstVisitor();
    TestOddBalance();
    Switch(false);
    Check(!gModAdmissionGuide, "off again: the flag is clear");
    std::printf(gFailures == 0 ? "all passed\n" : "%d failed\n", gFailures);
    return gFailures == 0 ? 0 : 1;
}
