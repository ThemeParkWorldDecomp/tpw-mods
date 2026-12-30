# The mods of this repository, for the port's build (tpw-port's platform/mods.cmake includes this file). One
# tpw_add_mod per mod: its folder and the sources of its switch-on function. Then its tests, with tpw_add_mod_test. The
# launcher's Mods box shows the mods in their groups (mod.json's "category": Bonus Content, then Gameplay), each group
# in this file's order. See CONTRIBUTING.md.

# Enable strikes: staff can strike in an open park (the strike_gate hook), and the advisor gives the original's two
# unused strike messages (the strike_messages hook).
tpw_add_mod(enable-strikes SOURCES enable_strikes.cpp)
tpw_add_mod_test(enable-strikes NAME enable_strikes SOURCES tests/test_enable_strikes.cpp
                 GAME game/buildings/StaffHQ.cpp
                 KEEP __ZN8CStaffHQ13UpdateMonthlyEv   # CStaffHQ::UpdateMonthly()
                      _gStaffHQNoStaff)
tpw_add_mod_test(enable-strikes NAME enable_strikes_messages SOURCES tests/test_enable_strikes_messages.cpp
                 GAME game/buildings/StaffHQ.cpp game/people/ParkTime.cpp
                 KEEP __ZN8CStaffHQ20StopStrikeInProgressE9StaffType   # CStaffHQ::StopStrikeInProgress(StaffType)
                      __ZN8CStaffHQ11ModEndOfDayEv                     # CStaffHQ::ModEndOfDay()
                      __ZN9CParkTime6UpdateEv                          # CParkTime::Update()
                      _gStaffHQNoStaff
                      _gParkDate)

# Patrolling staff can cross bridges: a staff member's random walk may step onto, along and off a footbridge (the
# staff_bridge_wander hook).
tpw_add_mod(staff-cross-bridges SOURCES staff_cross_bridges.cpp)
tpw_add_mod_test(staff-cross-bridges NAME staff_cross_bridges SOURCES tests/test_staff_cross_bridges.cpp
                 GAME game/people/Peep.cpp
                 KEEP __ZN5CPeep20SetRandomDestinationEv   # CPeep::SetRandomDestination()
                      _gPeepNoCell)

# Better land buying: a land purchase's sides may cross rivers, lakes and rocks (the land_rough_edges hook), it may be one
# fence square wide (land_thin_strips), land it closes in stays unowned and fenced until bought (land_unbought), and it costs
# the unowned land inside its new fence line, rivers, lakes and rocks free (land_fair_price).
tpw_add_mod(better-land-buying SOURCES better_land_buying.cpp)
tpw_add_mod_test(better-land-buying NAME better_land_buying SOURCES tests/test_better_land_buying.cpp
                 GAME game/park/LLCellSystem.cpp
                 KEEP __Z24LLCC_IsHoardingEditLegaliiiib       # LLCC_IsHoardingEditLegal(int, int, int, int, bool)
                      __Z16LLCC_SoIsItLegalv                   # LLCC_SoIsItLegal()
                      __Z14LLCC_FloodFilliihh                  # LLCC_FloodFill(int, int, unsigned char, unsigned char)
                      __Z26LLCC_CopyCurrentToNewImagev         # LLCC_CopyCurrentToNewImage()
                      __Z22LLCC_AddNewAreaToImageiiii          # LLCC_AddNewAreaToImage(int, int, int, int)
                      __Z31LLCC_CreateCurrentHoardingImagev    # LLCC_CreateCurrentHoardingImage()
                      _gHoardingLeft _gHoardingTop _gHoardingRight _gHoardingBottom _gLLCCWidth _gLLCCHeight _gLLCC4818
                      _gLLCC47CC _gLLCCC204 _gLLCCEdgeCount _gLLCCEdgeMarks _gLLCCHoardingImages)
# Each hook alone, including land_rough_edges in an original world: a rectangle round the gate is refused.
add_test(NAME mod_better_land_buying_gate COMMAND tpw_mod_test_better_land_buying --gate-only)
get_test_property(mod_better_land_buying DISABLED land_buying_test_disabled)
if(land_buying_test_disabled)
  set_tests_properties(mod_better_land_buying_gate PROPERTIES DISABLED ON)
endif()
tpw_add_mod_test(better-land-buying NAME better_land_buying_fence SOURCES tests/test_better_land_buying_fence.cpp
                 GAME game/park/LLCellSystem.cpp game/park/LLCellRide.cpp
                 KEEP __Z19LLCC_ReviseHoardingiiii                    # LLCC_ReviseHoarding(int, int, int, int)
                      __Z17LLCC_LockHoardingb                         # LLCC_LockHoarding(bool)
                      __Z21LLCC_FillInsideOfParkv                     # LLCC_FillInsideOfPark()
                      __Z31LLCC_CreateCurrentHoardingImagev           # LLCC_CreateCurrentHoardingImage()
                      __Z20LLCC_BuildHoardingDBiiiicb                 # LLCC_BuildHoardingDB(int, int, int, int, char, bool)
                      __ZN3tpw4land14UnboughtBeforeEiiii              # tpw::land::UnboughtBefore(int, int, int, int)
                      __ZN3tpw4land15UnboughtPrepareEv                # tpw::land::UnboughtPrepare()
                      __ZN3tpw4land18UnboughtKeepsFenceEPK10CTrackCell   # tpw::land::UnboughtKeepsFence(CTrackCell const*)
                      __ZN3tpw4land13UnboughtAfterEv                  # tpw::land::UnboughtAfter()
                      _gHoardingLeft _gHoardingTop _gHoardingRight _gHoardingBottom _gLLCCWidth _gLLCCHeight _gLLCC4818
                      _gLLCCE0CC _gLLCCHoardingImages _gLLCCReviseAnswer
                      _gLLCCHoardMinX _gLLCCHoardMinY _gLLCCHoardMaxX _gLLCCHoardMaxY)

# PlayStation rides: its rides are content made from the player's own PlayStation disc (mod.json's "content", the data
# folder's assets/ps1), which the launcher lays over the game folder with the mod on; the ps1_badge hook tags them "PS1"
# on the Buy Ride panel while the launcher's "Show Ride Badges" is on, the ps1_ground hook blends their own ground
# into the park's ground, the ps1_save_repair hook moves the doors of rides placed with launcher 0.4.0's conversion as a
# park loads, and the ps1_pick_rotation hook starts each of its rides picked from Buy Ride half a turn round, its
# entrance at the bottom like a PC ride's.
tpw_add_mod(ps1-rides SOURCES ps1_rides.cpp)

# TPI Worlds and Rides: three more worlds (Arabian Nights, Polar Zone, Land of Invention), content made from the
# player's own copy of Theme Park Inc (mod.json's "content", the data folder's assets/tpi), which the launcher lays over
# the game folder with the mod on; the tpi_worlds hook adds them to the game's list of worlds and the tpi_islands hook
# gives the island screen a second group of islands for them.
tpw_add_mod(tpi-worlds SOURCES tpi_worlds.cpp)

# Entertainers' second acts: the eight costumes whose sprite files hold a finished second act that no custom block names
# perform it at random as well as their first (the entertainer_second_acts hook).
tpw_add_mod(entertainer-second-acts SOURCES entertainer_second_acts.cpp)
tpw_add_mod_test(entertainer-second-acts NAME entertainer_second_acts SOURCES tests/test_entertainer_second_acts.cpp
                 GAME game/people/Entertainer.cpp
                 KEEP __ZN12CEntertainer8SetStateEN6CStaff10StaffStateE)   # CEntertainer::SetState(CStaff::StaffState)

# PS2 Guest Models (3D): the PlayStation 2 edition's 3D models of the children, made from the player's own PlayStation 2
# disc (mod.json's "content", the data folder's assets/ps2); the ps2_characters hook draws them in the sprites' place.
# Display only.
tpw_add_mod(ps2-characters SOURCES ps2_characters.cpp)

# Unlimited staff: a job goes on offering people for hire past the original's limit of staff in the park (the
# unlimited_staff hook).
tpw_add_mod(unlimited-staff SOURCES unlimited_staff.cpp)
tpw_add_mod_test(unlimited-staff NAME unlimited_staff SOURCES tests/test_unlimited_staff.cpp
                 GAME game/people/StaffDB.cpp
                 KEEP __ZN8CStaffDB15CountStaffTypesEv    # CStaffDB::CountStaffTypes()
                      __ZN8CStaffDB10EnforceCapEv)        # CStaffDB::EnforceCap()

# Quick-fire staff: a boot beside every worker in the All Staff panel fires that worker at once (the quick_fire_staff
# hook). The test runs the panel's own row and click functions over the game's own list control.
tpw_add_mod(quick-fire-staff SOURCES quick_fire_staff.cpp)
tpw_add_mod_test(quick-fire-staff NAME quick_fire_staff SOURCES tests/test_quick_fire_staff.cpp
                 GAME game/ui/ui_allStaffPanel.cpp game/ui/QuickFireStaff.cpp game/ui/InterfaceListControl2.cpp
                      game/ui/CoolRect.cpp game/ui/CoolRegion.cpp
                 KEEP __Z16AllStaffLCFormatv
                      __Z20AllStaffLCPostFormatP15InterfaceWindow
                      __Z22AllStaffPanelLCHandlerP15InterfaceWindowiii
                      _gStaffListFont
                      _gStaffListFormat
                      __Z11AddFireBootP15InterfaceWindow
                      __Z15FireBootMessageP21InterfaceListControl2iiiPi
                      __ZN21InterfaceListControl212AdvanceIndexEiPi
                      __ZN21InterfaceListControl213AllocNewBlockEi
                      __ZN21InterfaceListControl213FindFreeEntryERiS0_
                      __ZN21InterfaceListControl213GetColumnTypeEs
                      __ZN21InterfaceListControl213SetColumnTypeEs10LCDataType
                      __ZN21InterfaceListControl213UpdateDisplayEv
                      __ZN21InterfaceListControl214ChangeCurEntryEi
                      __ZN21InterfaceListControl215GetIndexedEntryEi
                      __ZN21InterfaceListControl215SetColumnFormatEiP15InterfaceWindow
                      __ZN21InterfaceListControl219SetColumnFormatsAllEPFP15InterfaceWindowvEPFvS1_E
                      __ZN21InterfaceListControl222ShouldIInsertEntryHereEP6LCWordS1_
                      __ZN21InterfaceListControl27AddItemEP6LCWordiii
                      __ZN21InterfaceListControl27GetDataEiPi
                      __ZN21InterfaceListControl210RemoveItemEi
                      __ZN21InterfaceListControl214RemoveAllItemsEv
                      __ZN21InterfaceListControl28RemoveMeEiiii
                      __ZN10CoolRegionD1Ev
                      __ZN10CoolRegion5ShiftEss
                      __ZN10CoolRegion6AdjustEssss
                      __ZN10CoolRegion6MiddleEPsS0_
                      __ZN10CoolRegion7PointInEss
                      __ZN10CoolRegioneqERS_
                      __ZN8CoolRectC1Ev
                      __ZN8CoolRectC1Essss
                      __ZN8CoolRectD1Ev
                      __ZN8CoolRect3SetEssss
                      __ZN8CoolRect3GetEPsS0_S0_S0_
                      __ZN8CoolRect5ShiftEss
                      __ZN8CoolRect6AdjustEssss
                      __ZN8CoolRect6MiddleEPsS0_
                      __ZN8CoolRect7GetDimsEPsS0_
                      __ZN8CoolRect7PointInEss
                      __ZN8CoolRect14RectIntersectsEPS_)

# Admission price guide: the park gate's ticket panel shows what visitors think of each ticket price (the
# admission_guide hook). The test builds the panel with the mod off and on, and holds the guide's prices against the
# game's own visitor.
tpw_add_mod(admission-guide SOURCES admission_guide.cpp)
tpw_add_mod_test(admission-guide NAME admission_guide SOURCES tests/test_admission_guide.cpp
                 GAME game/ui/ui_entryPricePanel.cpp game/ui/AdmissionGuide.cpp game/people/PersonQueue.cpp
                      game/ui/CoolRect.cpp game/ui/CoolRegion.cpp
                 KEEP __Z18EntryPricePanelMsgP15InterfaceWindowiii
                      __Z21CreateEntryPricePanelv
                      __Z21RemoveEntryPricePanelv
                      __Z23EntryPricePanelTitleMsgP15InterfaceWindowiii
                      _gEntryPriceClosed
                      _gEntryPriceFee
                      _gEntryPriceScript
                      __Z17AdmissionBandsForjj
                      __Z19BuildAdmissionGuideP15InterfaceWindow
                      __Z21RefreshAdmissionGuideP15InterfaceWindow
                      __ZN7CPerson20FeelingAboutEntryFeeEv
                      __ZN10CoolRegionD1Ev
                      __ZN10CoolRegion5ShiftEss
                      __ZN10CoolRegion6AdjustEssss
                      __ZN10CoolRegion6MiddleEPsS0_
                      __ZN10CoolRegion7PointInEss
                      __ZN10CoolRegioneqERS_
                      __ZN8CoolRectC1Ev
                      __ZN8CoolRectC1Essss
                      __ZN8CoolRectD1Ev
                      __ZN8CoolRect3SetEssss
                      __ZN8CoolRect3GetEPsS0_S0_S0_
                      __ZN8CoolRect5ShiftEss
                      __ZN8CoolRect6AdjustEssss
                      __ZN8CoolRect6MiddleEPsS0_
                      __ZN8CoolRect7GetDimsEPsS0_
                      __ZN8CoolRect7PointInEss
                      __ZN8CoolRect14RectIntersectsEPS_)

# Pinned visitor inspector: Ctrl and a click on a visitor follows them, with their figures on the screen (the
# guest_inspector hook). The test clicks on visitors in the park with the mod off and on.
tpw_add_mod(guest-inspector SOURCES guest_inspector.cpp)
tpw_add_mod_test(guest-inspector NAME guest_inspector SOURCES tests/test_guest_inspector.cpp
                 GAME game/ui/GuestInspector.cpp game/ui/ui_main.cpp
                 KEEP __Z19GuestInspectorClickP6CThing
                      __Z17FollowPinnedGuestv
                      __Z16PinnedGuestLinesv
                      __Z16PinnedGuestLinesB5cxx11v   # the same function as Linux's C++ library names it
                      __Z12ContextMousei
                      __Z17ContextMouseClickv
                      _gUIPanelWindow
                      _gGameWindow
                      _gFirstPersonWindow
                      _gGameWinWordC34
                      _gGameWinWordC38
                      _gRideHighlightKeep
                      _gClickNoCell
                      _gClickNoResult
                      _gClickNoThing3
                      _gClickNoThing5
                      _gClickNoThing6)

# Cheat menu: F10 opens a panel for the game's own cheats, with a button for each that does something (the cheat_menu
# hook). The test presses the keys and the buttons with the mod off and on.
tpw_add_mod(cheat-menu SOURCES cheat_menu.cpp)
tpw_add_mod_test(cheat-menu NAME cheat_menu SOURCES tests/test_cheat_menu.cpp
                 GAME game/ui/CheatMenu.cpp game/ui/ui_main.cpp game/ui/CoolRect.cpp game/ui/CoolRegion.cpp
                 KEEP __Z14CheatMenuInputiii
                      __Z17Engine_GameWinMsgP15InterfaceWindowiii
                      __Z22UIMain_DefaultPanelMsgP15InterfaceWindowiii
                      __Z17UIMain_CheckPanelv
                      _gGameWinCameraOn
                      _gGameWinCameraOnGuard
                      _gGameWinCheat
                      _gGameWinCheatGuard
                      _gGameWinPointerIn
                      _gGameWinPressTicks
                      _gGameWinPressTicksGuard
                      _gGameWinPressX
                      _gGameWinPressY
                      _gGameWinRightDown
                      _gGameWinRightDownGuard
                      _gGameWinWordC34
                      _gGameWinWordC38
                      _gRideHighlightKeep
                      __ZN10CoolRegionD1Ev
                      __ZN10CoolRegion5ShiftEss
                      __ZN10CoolRegion6AdjustEssss
                      __ZN10CoolRegion6MiddleEPsS0_
                      __ZN10CoolRegion7PointInEss
                      __ZN10CoolRegioneqERS_
                      __ZN8CoolRectC1Ev
                      __ZN8CoolRectC1Essss
                      __ZN8CoolRectD1Ev
                      __ZN8CoolRect3SetEssss
                      __ZN8CoolRect3GetEPsS0_S0_S0_
                      __ZN8CoolRect5ShiftEss
                      __ZN8CoolRect6AdjustEssss
                      __ZN8CoolRect6MiddleEPsS0_
                      __ZN8CoolRect7GetDimsEPsS0_
                      __ZN8CoolRect7PointInEss
                      __ZN8CoolRect14RectIntersectsEPS_)

# Patrol manager: numbered patrol zones on the park map, with a list to put staff in them (the patrol_manager hook). The
# test opens the map and uses the list, the mouse and the keys with the mod off and on.
tpw_add_mod(patrol-manager SOURCES patrol_manager.cpp)
tpw_add_mod_test(patrol-manager NAME patrol_manager SOURCES tests/test_patrol_manager.cpp
                 GAME game/ui/PatrolManager.cpp game/ui/ui_2dmap.cpp game/ui/CoolRect.cpp game/ui/CoolRegion.cpp
                      bullfrog/Colour.cpp
                 KEEP __Z17PatrolManagerOpenP15InterfaceWindow
                      __Z18PatrolManagerCloseP15InterfaceWindow
                      __Z18PatrolManagerShownv
                      __Z18PatrolManagerPanelP15InterfaceWindowiii
                      __Z16PatrolManagerMapP8CUI2DMapP15InterfaceWindowiiif
                      __Z17PatrolManagerDrawP8CUI2DMapRN3bfl4draw5CDrawE
                      __ZNK3bfl4draw7CColour17GetFormattedValueERK11TbPixFormat
                      __ZNK3bfl4draw7CColour17GetFormattedValueERKNS0_13TbMaskRotatesE
                      __ZNK3bfl4draw13TbMaskRotates15GetRightRotate2Ejj
                      __ZN8CUI2DMap14CreateMapPanelEv
                      __ZN8CUI2DMap11MapCallbackEP15InterfaceWindowiii
                      __ZN8CUI2DMap21MapAreaCallbackResultEP15InterfaceWindowiii
                      __ZN8CUI2DMap15MapAreaCallbackEP15InterfaceWindowiii
                      __ZN8CUI2DMap20UpdateAllDrawRelatedEv
                      __Z19UI_2DMap_CallbackFnP15InterfaceWindowiii
                      __Z24UI_2DMap_MapAreaCallbackP15InterfaceWindowiii
                      __ZN12mapcb_callee13WindowSetTextEP15InterfaceWindowPKDs
                      __ZN15mappanel_callee13NewTextSpriteEv
                      __Z22UI2DMReturnScaleColouriRKN3bfl4draw7CColourES3_S3_
                      _gMapPanelScript
                      _gMapNoThingA
                      _gMapNoThingB
                      __ZN10CoolRegionD1Ev
                      __ZN10CoolRegion5ShiftEss
                      __ZN10CoolRegion6AdjustEssss
                      __ZN10CoolRegion6MiddleEPsS0_
                      __ZN10CoolRegion7PointInEss
                      __ZN10CoolRegioneqERS_
                      __ZN8CoolRectC1Ev
                      __ZN8CoolRectC1Essss
                      __ZN8CoolRectD1Ev
                      __ZN8CoolRect3SetEssss
                      __ZN8CoolRect3GetEPsS0_S0_S0_
                      __ZN8CoolRect5ShiftEss
                      __ZN8CoolRect6AdjustEssss
                      __ZN8CoolRect6MiddleEPsS0_
                      __ZN8CoolRect7GetDimsEPsS0_
                      __ZN8CoolRect7PointInEss
                      __ZN8CoolRect14RectIntersectsEPS_)
