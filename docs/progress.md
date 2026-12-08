# Decompilation progress

Matching work is **paused at the user's request** on 2026-10-20. The latest batches
promoted **213 STUBs** (195 exact, 18 reviewed near matches) and recovered one
additional exact helper. No game runs were performed for these batches.

Both 465-unit SP5 builds agree on all **5,428 measured scores and statuses**:
**3034 exact functions, 53 reviewed near matches and 2,341 STUB reconstructions**.
All 619 previously implemented functions retain their raw accuracy or improve.
Forty-nine complete folded aliases, twelve dispatch inventories per build
(including 1,321 scene pointers), 307 input-format records and 29 tooling/library
tests pass. Source STUBs without a separate matched report row remain unimplemented.

`tools/compare.py` uses **6,613 original binary entries**, including **966 thunks**
and **5,647 bodies**, for console, JSON, HTML and SVG coverage:

<!-- The three lines below are pasted unchanged from tools/compare.py output. Never edit them by hand: rerun compare.py and paste all three together. -->
```text
Implemented:  50.43%  (3335 / 6613)
Accuracy:     99.76%
Progress:     50.31%
```

The inventory includes linked libraries and compiler helpers; external imports
and inlined functions are excluded. Discovery is not proven exhaustive. Known
libraries stay excluded from implemented comparisons with `--nolib` while remaining
in the whole-binary denominator. See [inventory evidence](research.md).

Datacmp checks 508 globals and flags 27 variables: twenty-five mapped
callback tables (nine more were labelled for constructor/destructor matches) have ABI-bridge/folded-pointer identity differences covered
by the complete passing slot inventories; two existing variables contain five
verified duplicate-string aliases. These are documented comparison limits, not
byte-perfect data equality. See [matching validation and pause notes](work-small-core-matches.md)
and the linked worker reviews.

Menu rendering, keyboard navigation and sound were runtime-confirmed before this
matching-only work. New Game recovery remains separately paused at its unfinished
boundary (`0x00411670`); a playable race has not been verified. See
[menu startup evidence](work-menu-startup.md). Function-count progress does not
measure runtime completeness.

| Original VA | Function | Instruction accuracy | Status |
| --- | --- | ---: | --- |
| `0x00401020` | ``vector constructor iterator'` | 100.00% | Verified exact |
| `0x00401020` | ``vector constructor iterator'` | 100.00% | Verified exact |
| `0x00401020` | ``vector constructor iterator'` | 100.00% | Verified exact |
| `0x00401020` | ``vector constructor iterator'` | 100.00% | Verified exact |
| `0x00401020` | ``vector constructor iterator'` | 100.00% | Verified exact |
| `0x00401020` | ``vector constructor iterator'` | 100.00% | Verified exact |
| `0x00401020` | ``vector constructor iterator'` | 100.00% | Verified exact |
| `0x00401050` | `$CRT_CPP_Initializer(3)` | 100.00% | Verified exact |
| `0x00401060` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00401070` | `$CRT_CPP_Initializer(5)` | 100.00% | Verified exact |
| `0x00401080` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x004010a0` | `$CRT_CPP_Initializer(7)` | 100.00% | Verified exact |
| `0x004010b0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x004010d0` | `$CRT_CPP_Initializer(9)` | 100.00% | Verified exact |
| `0x004010e0` | `Static initializer for g_secondaryGenericBrickPath` | 100.00% | Verified exact |
| `0x004010f0` | `$CRT_CPP_Initializer(11)` | 100.00% | Verified exact |
| `0x00401100` | `$CRT_CPP_Initializer(12)` | 100.00% | Verified exact |
| `0x004011b0` | `BrickManagerInitialiseObject` | 32.77% | Work in progress |
| `0x00401410` | `GameObjectType::GameObjectType(enum GameObjectClass)` | 100.00% | Verified exact |
| `0x00401420` | `BrickManagerShutDownObject` | 36.84% | Work in progress |
| `0x00401490` | `SecondaryBrickBuilder::UpdateSecondaryBrickPlacement` | 64.85% | Work in progress |
| `0x004016c0` | `SecondaryBrickBuilder::SetSecondaryHeldBrickType` | 41.28% | Work in progress |
| `0x00401830` | `SecondaryBrickBuilder::TakeSecondaryBrick` | 52.77% | Work in progress |
| `0x00401b80` | `SecondaryBrickBuilder::DropSecondaryHeldBrick` | 72.22% | Work in progress |
| `0x00401bd0` | `SecondaryBrickBuilder::RemoveSecondaryHeldBrick` | 80.28% | Work in progress |
| `0x00401cb0` | `SecondaryBrickBuilder::SelectSecondaryPlacedBrick` | 39.24% | Work in progress |
| `0x00401db0` | `SecondaryBrickBuilder::SetSecondaryHeldBrickPosition` | 100.00% | Verified exact |
| `0x00401e00` | `SecondaryBrickBuilder::ShiftSecondaryHeldBrick` | 43.68% | Work in progress |
| `0x00401e90` | `SecondaryBrickBuilder::TurnSecondaryHeldBrick` | 80.95% | Work in progress |
| `0x00401ee0` | `SecondaryBrickBuilder::ClearSecondaryBrickBuilder` | 20.45% | Work in progress |
| `0x00401f80` | `GetSelectedBuilderSeatPosition` | 16.07% | Work in progress |
| `0x00402050` | `SecondaryBrickBuilder::GetSecondaryHeldBrickType` | 100.00% | Verified exact |
| `0x00402070` | `BrickManagerInitialiseGrid` | 88.37% | Work in progress |
| `0x004020c0` | `SecondaryBrickBuilder::ClearGrid` | 24.00% | Work in progress |
| `0x004020f0` | `SecondaryBrickBuilder::FreeGrid` | 53.33% | Work in progress |
| `0x00402110` | `SecondaryBrickBuilder::PlaceSecondaryHeldBrick` | 100.00% | Verified exact |
| `0x004021d0` | `SecondaryBrickBuilder::LiftSecondaryHeldBrick` | 100.00% | Verified exact |
| `0x00402220` | `SecondaryBrickBuilder::MoveSecondaryHeldBrick` | 76.00% | Work in progress |
| `0x00402350` | `SecondaryBrickBuilder::UpdateSecondaryBricksBelow` | 41.08% | Work in progress |
| `0x00402470` | `SecondaryBrickBuilder::DoSecondaryBricksOverlap` | 93.41% | Work in progress |
| `0x00402680` | `SecondaryBrickBuilder::GetBrickBox` | 77.37% | Work in progress |
| `0x00402770` | `SecondaryBrickBuilder::WorldToCell` | 88.50% | Work in progress |
| `0x00402820` | `SecondaryBrickBuilder::CellToWorld` | 100.00% | Verified exact |
| `0x004028b0` | `SecondaryBrickBuilder::MarkSecondaryBrickInGrid` | 62.96% | Work in progress |
| `0x00402a10` | `SecondaryBrickBuilder::ClearSecondaryBrickFromGrid` | 62.96% | Work in progress |
| `0x00402b70` | `SecondaryBrickBuilder::TestSecondaryBrickFit` | 20.13% | Work in progress |
| `0x00402d70` | `SecondaryBrickBuilder::FindBrickLanding` | 64.25% | Work in progress |
| `0x00402eb0` | `IsSecondaryBrickSupported` | 51.94% | Work in progress |
| `0x00403060` | `SecondaryBrickBuilder::StoreOutCarCreationData` | 66.35% | Work in progress |
| `0x004031e0` | `SecondaryBrickBuilder::CalculateSecondaryBuiltCarBounds` | 84.55% | Work in progress |
| `0x00403380` | `LoadDefaultPlayerCar` | 100.00% | Verified exact |
| `0x004033c0` | `SecondaryBrickBuilder::SettleBuiltCar` | 86.21% | Work in progress |
| `0x00403450` | `$CRT_CPP_Initializer(17)` | 100.00% | Verified exact |
| `0x00403460` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004034e0` | `ConstructSecondaryCarCollisionStore` | 100.00% | Verified exact |
| `0x00403510` | `SecondaryCarCollisionStore::Release` | 53.33% | Work in progress |
| `0x00403530` | `TurnSecondaryBrickVoxelCell` | 100.00% | Verified exact |
| `0x004035d0` | `SecondaryCarCollisionStore::LoadSecondaryCarCollisionStore` | 57.14% | Work in progress |
| `0x004036d0` | `SecondaryCarCollisionStore::GetSecondaryBrickVoxel` | 47.06% | Work in progress |
| `0x00403770` | `GetSecondaryBrickVoxelBits` | 100.00% | Verified exact |
| `0x00403790` | `$CRT_CPP_Initializer(21)` | 100.00% | Verified exact |
| `0x004037a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004037b0` | `AssignCarDisplayModelResource` | 100.00% | Verified exact |
| `0x004037e0` | `LegoBrickObjectGetModelPointer` | 100.00% | Verified exact |
| `0x004037f0` | `CarDisplayNameObject::TranslateBrick` | 92.06% | Work in progress |
| `0x00403850` | `CarDisplayNameObject::SetCarDisplayBrickPosition` | 100.00% | Verified exact |
| `0x00403870` | `$CRT_CPP_Initializer(23)` | 100.00% | Verified exact |
| `0x00403880` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00403890` | `CarDisplayNameObject::ConstructCarDisplayNameObject` | 84.85% | Work in progress |
| `0x004038d0` | `ApplicationNoOp` | 100.00% | Verified exact |
| `0x00403910` | `IsApplicationDevelopmentMode` | 100.00% | Verified exact |
| `0x00403930` | `OnApplicationDiagnostic` | 100.00% | Verified exact |
| `0x00403940` | `CarDisplayLifecycleGetPosition` | 100.00% | Verified exact |
| `0x00403950` | `CarDisplayLifecycleGetAuxiliaryVector` | 100.00% | Verified exact |
| `0x00403960` | `CarDisplayLifecycleGetRotation` | 100.00% | Verified exact |
| `0x00403980` | `CarDisplayNameDestroy` | 83.33% | Work in progress |
| `0x004039c0` | `CarDisplayNameInitialize` | 51.06% | Work in progress |
| `0x00403a30` | `CarDisplayNameRemove` | 100.00% | Verified exact |
| `0x00403a50` | `CarDisplayNameUpdate` | 74.04% | Work in progress |
| `0x00403bf0` | `CarDisplayNameDraw` | 20.19% | Work in progress |
| `0x00403d10` | `PrepareCarDisplayObject` | 6.25% | Work in progress |
| `0x00403d50` | `MarkCarDisplayObjectForRemoval` | 0.00% | Work in progress |
| `0x00403da0` | `CarDisplayNameObject::HighlightCarDisplayBrick` | 100.00% | Verified exact |
| `0x00403db0` | `UpdateCarDisplayRemovalState` | 40.91% | Work in progress |
| `0x00403e00` | `CarDisplayNameObject::StartCarDisplayBrickDrop` | 85.29% | Work in progress |
| `0x00403ea0` | `CarDisplayNameObject::UpdateCarDisplayBrickDrop` | 92.98% | Work in progress |
| `0x00403f90` | `CarDisplayNameObject::StopBrickDrop` | 100.00% | Verified exact |
| `0x00403fa0` | `CarDisplayNameTargetDestroy` | 0.00% | Work in progress |
| `0x00403fb0` | `$CRT_CPP_Initializer(25)` | 100.00% | Verified exact |
| `0x00403fc0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00403fd0` | `LegoBrickUtilsCreateALegoBrick` | 25.32% | Work in progress |
| `0x00404100` | `Vector3::SetValues` | 100.00% | Verified exact |
| `0x00404120` | `PreviewVectorAndWord::Copy` | 40.00% | Work in progress |
| `0x00404150` | `PreviewTemplateFlags::Pack` | 9.30% | Work in progress |
| `0x004041e0` | `CarDisplayTemplateBase::Initialize` | 39.02% | Work in progress |
| `0x00404210` | `CarDisplayTemplateTransform::Initialize` | 20.69% | Work in progress |
| `0x00404260` | `CarDisplayPartTemplate::Assemble` | 14.41% | Work in progress |
| `0x004042e0` | `$CRT_CPP_Initializer(29)` | 100.00% | Verified exact |
| `0x004042f0` | `Static initializer for g_secondaryAllBrickPath` | 100.00% | Verified exact |
| `0x00404300` | `LegoUniqueBlocksInitialiseObject` | 70.06% | Work in progress |
| `0x00404420` | `LegoUniqueBlocksShutDownObject` | 50.00% | Work in progress |
| `0x00404450` | `LegoUniqueBlocksParseUniqueBricksLine` | 40.65% | Work in progress |
| `0x004047a0` | `IsCollisionSweepPositionClear` | 100.00% | Verified exact |
| `0x004047b0` | `SecondaryCarResourcePool::AppendSecondaryBrickResource` | 74.19% | Work in progress |
| `0x00404830` | `SecondaryCarResourcePool::GetSecondaryBrickPath` | 100.00% | Verified exact |
| `0x00404870` | `SecondaryCarResourcePool::FindSecondaryBrickPath` | 100.00% | Verified exact |
| `0x004048e0` | `SecondaryCarResourcePool::IsSecondaryBrickLoaded` | 100.00% | Verified exact |
| `0x00404920` | `SecondaryCarResourcePool::GetSecondaryBrickScale` | 100.00% | Verified exact |
| `0x00404960` | `SecondaryCarResourcePool::GetSecondaryBrickOrientation` | 100.00% | Verified exact |
| `0x004049a0` | `SecondaryCarResourcePool::GetSecondaryBrickOffset` | 100.00% | Verified exact |
| `0x004049e0` | `SecondaryCarResourcePool::GetSecondaryBrickWorldMask` | 100.00% | Verified exact |
| `0x00404a20` | `$CRT_CPP_Initializer(31)` | 100.00% | Verified exact |
| `0x00404a30` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00404a40` | `SecondaryCarResourcePool::LoadSecondaryBrickModels` | 26.81% | Work in progress |
| `0x00404e00` | `SecondaryCarResourcePool::ReleaseSecondaryBrickModels` | 60.24% | Work in progress |
| `0x00404e70` | `SecondaryCarResourcePool::LoadSecondaryBrickMask` | 7.77% | Work in progress |
| `0x00404f90` | `SecondaryCarResourcePool::LoadSecondaryBuilderWorldMasks` | 100.00% | Verified exact |
| `0x00404fd0` | `FindCarDisplayModelResource` | 100.00% | Verified exact |
| `0x00404ff0` | `RotateSecondaryBrickModel` | 37.12% | Work in progress |
| `0x00405330` | `SecondaryCarResourcePool::AlignSecondaryBrickModel` | 22.62% | Work in progress |
| `0x00405820` | `CalculateSecondaryBrickBounds` | 52.46% | Work in progress |
| `0x004059a0` | `ContainsSeatPositionTag` | 100.00% | Verified exact |
| `0x00405a00` | `GetSecondaryPinVertexCount` | 67.21% | Work in progress |
| `0x00405ab0` | `FindSecondaryPinAnchor` | 38.61% | Work in progress |
| `0x00405cf0` | `FindBuilderSeatPosition` | 34.63% | Work in progress |
| `0x00405ed0` | `LegoUniqueBlocksUniqueSeatPosTextureExists` | 48.84% | Work in progress |
| `0x00405f40` | `$CRT_CPP_Initializer(33)` | 100.00% | Verified exact |
| `0x00405f50` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00405f60` | `$CRT_CPP_Initializer(35)` | 100.00% | Verified exact |
| `0x00405f70` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00405f90` | `$CRT_CPP_Initializer(37)` | 100.00% | Verified exact |
| `0x00405fa0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00405fc0` | `$CRT_CPP_Initializer(39)` | 100.00% | Verified exact |
| `0x00405fd0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00405fe0` | `$CRT_CPP_Initializer(41)` | 100.00% | Verified exact |
| `0x00405ff0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00406010` | `$CRT_CPP_Initializer(43)` | 100.00% | Verified exact |
| `0x00406020` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00406040` | `BattleManager::BattleManager` | 100.00% | Verified exact |
| `0x00406070` | `BattleManagerGetObjectSize` | 100.00% | Verified exact |
| `0x00406080` | `DestroyBattleManager` | 100.00% | Verified exact |
| `0x004060a0` | `BattleManager::~BattleManager` | 100.00% | Verified exact |
| `0x004060b0` | `UpdateBattleManager` | 66.96% | Work in progress |
| `0x00406710` | `BattleManager::UpdateBattleInfo` | 100.00% | Verified exact |
| `0x004067e0` | `BattleManager::FindOpponent` | 100.00% | Verified exact |
| `0x00406810` | `IsAnyPlayerButtonPressed` | 100.00% | Verified exact |
| `0x00406880` | `BattleManager::EndBattle` | 100.00% | Verified exact |
| `0x00406930` | `BattleManager::RestartBattle` | 100.00% | Verified exact |
| `0x00406960` | `BattleManager::QuitBattle` | 100.00% | Verified exact |
| `0x00406980` | `BattleManager::GetRacerPlace` | 100.00% | Verified exact |
| `0x004069c0` | `$CRT_CPP_Initializer(45)` | 100.00% | Verified exact |
| `0x004069d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004069e0` | `$CRT_CPP_Initializer(47)` | 100.00% | Verified exact |
| `0x004069f0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00406a10` | `$CRT_CPP_Initializer(49)` | 100.00% | Verified exact |
| `0x00406a20` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00406a50` | `InitializeControllerStartupSceneTemplate` | 63.83% | Work in progress |
| `0x00406ab0` | `ControllerStartupScene::ControllerStartupScene` | 62.96% | Work in progress |
| `0x00406b00` | `DestroyControllerStartupScene` | 100.00% | Verified exact |
| `0x00406b20` | `ControllerStartupScene::~ControllerStartupScene` | 50.00% | Work in progress |
| `0x00406b30` | `UpdateControllerStartupScene` | 61.90% | Work in progress |
| `0x00406b80` | `ControllerStartupScene::CountDownControllerAttractMode` | 20.69% | Work in progress |
| `0x00406bb0` | `ControllerStartupScene::UpdateControllerAttractNotice` | 26.57% | Work in progress |
| `0x00406cd0` | `IsMenuPlayerAvailable` | 100.00% | Verified exact |
| `0x00406ce0` | `ControllerStartupScene::AdvanceControllerAttractMode` | 41.18% | Work in progress |
| `0x00406d60` | `DisableSecondaryInactivityTimer` | 100.00% | Verified exact |
| `0x00406d90` | `EnableSecondaryInactivityTimer` | 83.33% | Work in progress |
| `0x00406dc0` | `ResetSecondaryInactivityTimer` | 100.00% | Verified exact |
| `0x00406dd0` | `$CRT_CPP_Initializer(53)` | 100.00% | Verified exact |
| `0x00406de0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00406df0` | `$CRT_CPP_Initializer(55)` | 100.00% | Verified exact |
| `0x00406e00` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00406e20` | `$CRT_CPP_Initializer(57)` | 100.00% | Verified exact |
| `0x00406e30` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00406e50` | `$CRT_CPP_Initializer(59)` | 100.00% | Verified exact |
| `0x00406e60` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00406e70` | `$CRT_CPP_Initializer(61)` | 100.00% | Verified exact |
| `0x00406e80` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00406ea0` | `$CRT_CPP_Initializer(63)` | 100.00% | Verified exact |
| `0x00406eb0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00406ee0` | `InitializeGameControllerTemplate` | 61.02% | Work in progress |
| `0x00406f50` | `ConstructGameController` | 54.55% | Work in progress |
| `0x00406f60` | `RegisterGameControllerExit` | 100.00% | Verified exact |
| `0x00406f70` | `DestroyGameControllerAtExit` | 100.00% | Verified exact |
| `0x00406f80` | `$CRT_CPP_Initializer(70)` | 100.00% | Verified exact |
| `0x00406f90` | `Static initializer for g_gameLocalizationPath` | 100.00% | Verified exact |
| `0x00406fa0` | `GameController::GameController` | 26.18% | Work in progress |
| `0x004071a0` | `GameControllerScore::Initialize` | 100.00% | Verified exact |
| `0x004071c0` | `GameManagerGetObjectSize` | 100.00% | Verified exact |
| `0x004071d0` | `DeleteGameController` | 100.00% | Verified exact |
| `0x004071f0` | `GameControllerPairGroups::Initialize` | 22.64% | Work in progress |
| `0x00407240` | `GameController::~GameController` | 100.00% | Verified exact |
| `0x00407250` | `GameController::Initialize` | 39.85% | Work in progress |
| `0x00407f00` | `PauseDetector::PauseDetector` | 100.00% | Verified exact |
| `0x00407f30` | `BodypartManagerGetObjectSize` | 100.00% | Verified exact |
| `0x00407f40` | `GameController::Remove` | 35.27% | Work in progress |
| `0x004082a0` | `GameController::Update` | 60.69% | Work in progress |
| `0x004086a0` | `GameControllerTimedEvents::Clear` | 56.00% | Work in progress |
| `0x004086e0` | `GameController::ReinitializeRaceObjects` | 100.00% | Verified exact |
| `0x00408710` | `GameController::PrepareControllerSelection` | 87.43% | Work in progress |
| `0x00408850` | `GameController::ResetControllerSelection` | 74.58% | Work in progress |
| `0x00408910` | `GameController::GetWorldName` | 67.14% | Work in progress |
| `0x00408a10` | `GameController::CreateCamera` | 44.02% | Work in progress |
| `0x00408bf0` | `GameController::CreateInGameManagers` | 49.68% | Work in progress |
| `0x00409190` | `GameControllerItem::Initialize` | 100.00% | Verified exact |
| `0x004091a0` | `GameController::ResetInGameManagers` | 100.00% | Verified exact |
| `0x004091e0` | `GameController::RefreshControllerSelection` | 62.96% | Work in progress |
| `0x004092d0` | `GameController::CreateControllerCameras` | 69.29% | Work in progress |
| `0x00409440` | `GameController::UpdateControllerScene` | 27.27% | Work in progress |
| `0x00409550` | `GameController::ResetControllerSelectionWidgets` | 53.85% | Work in progress |
| `0x004095b0` | `GameController::PrepareControllerSceneChildren` | 100.00% | Verified exact |
| `0x004095e0` | `GameController::PrepareFoyerControllerScene` | 45.90% | Work in progress |
| `0x00409880` | `ResetFoyerGameControllerState` | 50.42% | Work in progress |
| `0x00409950` | `GameController::LoadTrack` | 42.53% | Work in progress |
| `0x00409e50` | `GameController::DestroyTrack` | 90.38% | Work in progress |
| `0x00409fc0` | `GameController::GiveControllerToRacer` | 100.00% | Verified exact |
| `0x00409fe0` | `GameController::TakeControllerFromRacer` | 100.00% | Verified exact |
| `0x0040a000` | `GameController::InitializeControllerBindingProfile` | 39.72% | Work in progress |
| `0x0040a150` | `GameController::SetRacerInputRecorded` | 100.00% | Verified exact |
| `0x0040a170` | `GameController::LoadControllerSceneResources` | 100.00% | Verified exact |
| `0x0040a1d0` | `GameController::ReleaseControllerSceneResources` | 100.00% | Verified exact |
| `0x0040a230` | `GameController::ApplyFonts` | 100.00% | Verified exact |
| `0x0040a250` | `SetControllerFaceTexturesLoaded` | 89.80% | Work in progress |
| `0x0040a290` | `StartControllerMusic` | 83.91% | Work in progress |
| `0x0040a3b0` | `StopControllerCdTrack` | 50.00% | Work in progress |
| `0x0040a3d0` | `GameController::InitializeLocalizedPlayerNames` | 71.64% | Work in progress |
| `0x0040a440` | `GameController::PlayStartupMovies` | 80.98% | Work in progress |
| `0x0040a540` | `GameController::AccessGameLanguagePreference` | 53.12% | Work in progress |
| `0x0040a600` | `GameController::GetRegistryMediaPath` | 62.30% | Work in progress |
| `0x0040a6d0` | `GameController::HasCdLanguageExport` | 67.35% | Work in progress |
| `0x0040a760` | `GameController::ConfigureGameScreenshotDirectory` | 100.00% | Verified exact |
| `0x0040a7d0` | `GameController::BuildUserDataPath` | 100.00% | Verified exact |
| `0x0040a870` | `$CRT_CPP_Initializer(72)` | 100.00% | Verified exact |
| `0x0040a880` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0040a890` | `$CRT_CPP_Initializer(74)` | 100.00% | Verified exact |
| `0x0040a8a0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0040a8c0` | `$CRT_CPP_Initializer(76)` | 100.00% | Verified exact |
| `0x0040a8d0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0040a8f0` | `$CRT_CPP_Initializer(78)` | 100.00% | Verified exact |
| `0x0040a900` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0040a910` | `$CRT_CPP_Initializer(80)` | 100.00% | Verified exact |
| `0x0040a920` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0040a940` | `$CRT_CPP_Initializer(82)` | 100.00% | Verified exact |
| `0x0040a950` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0040a970` | `GameController::InitializeGameControllerDefaults` | 59.33% | Work in progress |
| `0x0040abc0` | `GameController::ResetGameControllerSession` | 100.00% | Verified exact |
| `0x0040ac30` | `InitializeGameControllerPlayers` | 29.20% | Work in progress |
| `0x0040ad30` | `GameControllerSettings::SetPlayerName` | 100.00% | Verified exact |
| `0x0040ad60` | `GameControllerPairGroups::ConfigureControllerInputBindings` | 38.97% | Work in progress |
| `0x0040aef0` | `GameControllerName::Initialize` | 100.00% | Verified exact |
| `0x0040af10` | `GameControllerName::SetNarrowText` | 100.00% | Verified exact |
| `0x0040af30` | `GameControllerName::SetWideText` | 69.23% | Work in progress |
| `0x0040af60` | `SetControllerTrackScore` | 100.00% | Verified exact |
| `0x0040af90` | `SetControllerWorldScore` | 100.00% | Verified exact |
| `0x0040afc0` | `GetControllerTrackScore` | 100.00% | Verified exact |
| `0x0040afe0` | `GetControllerWorldScore` | 100.00% | Verified exact |
| `0x0040b000` | `GameControllerSelection::Initialize` | 9.09% | Work in progress |
| `0x0040b020` | `GameControllerSelection::UnlockAllSecondaryWorlds` | 100.00% | Verified exact |
| `0x0040b040` | `GameControllerSelection::UnlockAllSecondaryRewards` | 100.00% | Verified exact |
| `0x0040b070` | `GameControllerSelection::GetWorldUnlockOrder` | 100.00% | Verified exact |
| `0x0040b0a0` | `GameControllerSelection::UnlockWorld` | 50.00% | Work in progress |
| `0x0040b0d0` | `GameControllerSelection::UnlockTrack` | 100.00% | Verified exact |
| `0x0040b0f0` | `GameControllerSelection::IsTrackUnlocked` | 96.00% | Reviewed near match |
| `0x0040b120` | `SetFoyerModeUnlocked` | 15.38% | Work in progress |
| `0x0040b140` | `IsFoyerModeUnlocked` | 12.50% | Work in progress |
| `0x0040b160` | `GameControllerSelection::UnlockReward` | 24.00% | Work in progress |
| `0x0040b1b0` | `GameControllerSelection::HasReward` | 96.00% | Reviewed near match |
| `0x0040b200` | `GameControllerSelection::SetBonusCompleted` | 100.00% | Verified exact |
| `0x0040b220` | `GameControllerSelection::IsBonusCompleted` | 100.00% | Verified exact |
| `0x0040b250` | `GameControllerSelection::MergeSecondarySelection` | 100.00% | Verified exact |
| `0x0040b2c0` | `GameControllerSelection::UnlockDefaults` | 91.38% | Work in progress |
| `0x0040b340` | `InitializeGameControllerWord` | 100.00% | Verified exact |
| `0x0040b350` | `UnlockAllSecondaryBonusFlags` | 100.00% | Verified exact |
| `0x0040b390` | `IsSecondaryCarUnlockFlagSet` | 37.50% | Work in progress |
| `0x0040b3e0` | `$CRT_CPP_Initializer(84)` | 100.00% | Verified exact |
| `0x0040b3f0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0040b400` | `$CRT_CPP_Initializer(86)` | 100.00% | Verified exact |
| `0x0040b410` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0040b430` | `$CRT_CPP_Initializer(88)` | 100.00% | Verified exact |
| `0x0040b440` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0040b460` | `$CRT_CPP_Initializer(90)` | 100.00% | Verified exact |
| `0x0040b470` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0040b480` | `$CRT_CPP_Initializer(92)` | 100.00% | Verified exact |
| `0x0040b490` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0040b4b0` | `$CRT_CPP_Initializer(94)` | 100.00% | Verified exact |
| `0x0040b4c0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0040b4e0` | `PauseDetectorUpdate` | 30.71% | Work in progress |
| `0x0040b670` | `InitializeGamePauseObserver` | 100.00% | Verified exact |
| `0x0040b680` | `ReleaseGamePauseObserver` | 85.71% | Work in progress |
| `0x0040b6a0` | `UpdateGamePauseObserver` | 72.73% | Work in progress |
| `0x0040b6f0` | `EnterGamePauseObserver` | 24.29% | Work in progress |
| `0x0040b840` | `FUN_0040b840` | 100.00% | Verified exact |
| `0x0040b850` | `LeaveGamePauseObserver` | 75.86% | Work in progress |
| `0x0040b8c0` | `$CRT_CPP_Initializer(96)` | 100.00% | Verified exact |
| `0x0040b8d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0040b8e0` | `$CRT_CPP_Initializer(98)` | 100.00% | Verified exact |
| `0x0040b8f0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0040b910` | `$CRT_CPP_Initializer(100)` | 100.00% | Verified exact |
| `0x0040b920` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0040b940` | `$CRT_CPP_Initializer(102)` | 100.00% | Verified exact |
| `0x0040b950` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0040b960` | `$CRT_CPP_Initializer(104)` | 100.00% | Verified exact |
| `0x0040b970` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0040b990` | `$CRT_CPP_Initializer(106)` | 100.00% | Verified exact |
| `0x0040b9a0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0040b9c0` | `RaceManager::RaceManager` | 100.00% | Verified exact |
| `0x0040ba10` | `DestroyRaceManager` | 80.00% | Work in progress |
| `0x0040baf0` | `RemoveRaceManager` | 100.00% | Verified exact |
| `0x0040c460` | `CreditsInitText` | 5.02% | Work in progress |
| `0x0040e360` | `CreditsLine::Create` | 50.00% | Work in progress |
| `0x0040e430` | `CreditsLine::GetBottom` | 100.00% | Verified exact |
| `0x0040e450` | `CreditsLine::FitWidth` | 100.00% | Verified exact |
| `0x0040e490` | `RaceManager::AdjustStoryDifficulty` | 56.03% | Work in progress |
| `0x0040e640` | `RaceManager::UpdateCatchUp` | 78.08% | Work in progress |
| `0x0040e730` | `RaceManager::EndRace` | 88.16% | Work in progress |
| `0x0040e830` | `RestartSecondaryRace` | 100.00% | Verified exact |
| `0x0040e870` | `StartSecondarySessionRace` | 100.00% | Verified exact |
| `0x0040e8e0` | `RaceManager::FinishSecondaryRace` | 81.25% | Work in progress |
| `0x0040e970` | `RaceManager::QuitToBonusGame` | 100.00% | Verified exact |
| `0x0040e9c0` | `RaceManager::GetEndOfRaceScript` | 64.71% | Work in progress |
| `0x0040ea20` | `RaceManager::IsBossSceneAllowed` | 100.00% | Verified exact |
| `0x0040ea80` | `RaceManager::StopRacersAndWeapons` | 92.11% | Work in progress |
| `0x0040eb00` | `RaceManager::SetCinematicsEnabled` | 100.00% | Verified exact |
| `0x0040eb40` | `RaceManager::LoadRaceStartSounds` | 100.00% | Verified exact |
| `0x0040eb50` | `RaceManager::StopRaceStartSounds` | 100.00% | Verified exact |
| `0x0040eb60` | `$CRT_CPP_Initializer(108)` | 100.00% | Verified exact |
| `0x0040eb70` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0040eb80` | `$CRT_CPP_Initializer(110)` | 100.00% | Verified exact |
| `0x0040eb90` | `Static initializer for g_startLightBestTime` | 100.00% | Verified exact |
| `0x0040ebb0` | `$CRT_CPP_Initializer(112)` | 100.00% | Verified exact |
| `0x0040ebc0` | `Static initializer for g_startPowerScale` | 100.00% | Verified exact |
| `0x0040ebe0` | `$CRT_CPP_Initializer(114)` | 100.00% | Verified exact |
| `0x0040ebf0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0040ec00` | `$CRT_CPP_Initializer(116)` | 100.00% | Verified exact |
| `0x0040ec10` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0040ec30` | `$CRT_CPP_Initializer(118)` | 100.00% | Verified exact |
| `0x0040ec40` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0040ec60` | `$CRT_CPP_Initializer(120)` | 100.00% | Verified exact |
| `0x0040ec70` | `Static initializer for g_raceStartPositionFactoryRegistration` | 100.00% | Verified exact |
| `0x0040ec90` | `Application::GetDisplaySettings` | 100.00% | Verified exact |
| `0x0040eca0` | `GameObjectFactoryReturnZeroForFourArguments` | 100.00% | Verified exact |
| `0x0040ecb0` | `ConstructRaceStartPosition` | 30.00% | Work in progress |
| `0x0040ed40` | `GetRaceStartPositionBaseSize` | 100.00% | Verified exact |
| `0x0040ed50` | `GetRaceStartPositionSize` | 100.00% | Verified exact |
| `0x0040edb0` | `UpdateStartLightParticles` | 79.53% | Work in progress |
| `0x0040f0a0` | `FreeStartLightParticles` | 41.38% | Work in progress |
| `0x0040f0e0` | `PlaceStartLightParticles` | 22.98% | Work in progress |
| `0x0040f320` | `StartLightsManager::StartLightsManager` | 97.06% | Work in progress |
| `0x0040f3a0` | `DestroyStartLightsManager` | 80.00% | Work in progress |
| `0x0040f790` | `StartLightsManagerShutDownObject` | 100.00% | Verified exact |
| `0x0040f7e0` | `StartLightsManager::LoadSounds` | 38.67% | Work in progress |
| `0x0040fb70` | `StartLightsManager::FreeSounds` | 100.00% | Verified exact |
| `0x0040fbc0` | `StartLightsManager::Begin` | 54.55% | Work in progress |
| `0x00410040` | `StartLightsManager::Reset` | 100.00% | Verified exact |
| `0x00410090` | `StartLightsManager::SetLight` | 6.84% | Work in progress |
| `0x00410280` | `StartLightsManager::GetStartPower` | 100.00% | Verified exact |
| `0x00410340` | `StartOfRace::StartOfRace` | 100.00% | Verified exact |
| `0x00410380` | `GetScreenPrinterSize` | 100.00% | Verified exact |
| `0x00410390` | `DestroyStartOfRace` | 80.00% | Work in progress |
| `0x00410470` | `StartOfRaceShutDownObject` | 100.00% | Verified exact |
| `0x004107b0` | `ResetStartOfRace` | 100.00% | Verified exact |
| `0x004107c0` | `StartOfRace::RestartTimersAndObjects` | 100.00% | Verified exact |
| `0x00410810` | `StartOfRace::GetStartScript` | 61.68% | Work in progress |
| `0x004108b0` | `$CRT_CPP_Initializer(122)` | 100.00% | Verified exact |
| `0x004108c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004108d0` | `$CRT_CPP_Initializer(124)` | 100.00% | Verified exact |
| `0x004108e0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00410900` | `$CRT_CPP_Initializer(126)` | 100.00% | Verified exact |
| `0x00410910` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00410930` | `$CRT_CPP_Initializer(128)` | 100.00% | Verified exact |
| `0x00410940` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00410950` | `$CRT_CPP_Initializer(130)` | 100.00% | Verified exact |
| `0x00410960` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00410980` | `$CRT_CPP_Initializer(132)` | 100.00% | Verified exact |
| `0x00410990` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x004109b0` | `$CRT_CPP_Initializer(134)` | 0.00% | Reviewed near match |
| `0x004109c0` | `InitializeFoyerSceneNames` | 38.46% | Work in progress |
| `0x00410a30` | `StorySession::Reset` | 81.52% | Work in progress |
| `0x00410b60` | `SetSecondarySessionName` | 100.00% | Verified exact |
| `0x00410b80` | `SetSecondarySessionCharacter` | 100.00% | Verified exact |
| `0x00410bc0` | `SetSecondarySessionCar` | 100.00% | Verified exact |
| `0x00410bf0` | `StoryManager::GetPlayerCar` | 100.00% | Verified exact |
| `0x00410c10` | `GetSecondarySessionCharacter` | 100.00% | Verified exact |
| `0x00410c30` | `StorySessionPair::Clear` | 28.57% | Work in progress |
| `0x00410c40` | `UnlockSecondaryTrackProgress` | 86.79% | Work in progress |
| `0x00410c80` | `UnlockSecondaryBonusProgress` | 100.00% | Verified exact |
| `0x00410cb0` | `CountFoyerTrackAndBonusProgress` | 58.33% | Work in progress |
| `0x00410cd0` | `CountFoyerTrackProgress` | 6.25% | Work in progress |
| `0x00410d10` | `CountFoyerBonusProgress` | 6.45% | Work in progress |
| `0x00410d40` | `SetSecondaryTrackProgress` | 96.00% | Work in progress |
| `0x00410d70` | `IsFoyerTrackProgressSet` | 23.53% | Work in progress |
| `0x00410d90` | `SetSecondaryBonusProgress` | 96.30% | Work in progress |
| `0x00410dc0` | `IsFoyerBonusProgressSet` | 11.11% | Work in progress |
| `0x00410de0` | `GetFoyerProgressModeIndex` | 10.53% | Work in progress |
| `0x00410e10` | `UnlockSecondaryModeProgress` | 100.00% | Verified exact |
| `0x00410e40` | `SetSecondaryModeProgress` | 95.65% | Work in progress |
| `0x00410e70` | `IsFoyerModeProgressSet` | 28.57% | Work in progress |
| `0x00410e90` | `SetFoyerModeProgressMapped` | 69.23% | Work in progress |
| `0x00410eb0` | `IsFoyerModeProgressMapped` | 62.50% | Work in progress |
| `0x00410ee0` | `CountFoyerModeProgress` | 30.77% | Work in progress |
| `0x00410f10` | `IncrementSecondaryModeProgress` | 93.33% | Work in progress |
| `0x00410f50` | `GetFoyerModeProgressValue` | 100.00% | Verified exact |
| `0x00410f70` | `GetFoyerModeProgressFraction` | 55.32% | Work in progress |
| `0x00410fc0` | `ConstructControllerSaveRecords` | 22.22% | Work in progress |
| `0x004110e0` | `StorySession::ResetForNewGame` | 100.00% | Verified exact |
| `0x00411110` | `StorySession::UpdateSessionScale` | 100.00% | Verified exact |
| `0x004111b0` | `StoryManager::RegisterGoldenBrick` | 61.54% | Work in progress |
| `0x00411230` | `StoryManager::UnregisterGoldenBrick` | 100.00% | Verified exact |
| `0x00411260` | `StoryManager::CollectGoldenBrick` | 100.00% | Verified exact |
| `0x004112b0` | `StoryManager::GetBonusVortexState` | 41.00% | Work in progress |
| `0x004113e0` | `StoryManager::ActivateBonusVortex` | 100.00% | Verified exact |
| `0x004114a0` | `StoryManager::NotifyBonusGameWon` | 100.00% | Verified exact |
| `0x004114f0` | `StoryManager::IncrementModeProgress` | 100.00% | Verified exact |
| `0x00411520` | `StoryManager::RefreshProgressUnlocks` | 74.24% | Work in progress |
| `0x00411670` | `StorySession::StartNewGame` | 100.00% | Verified exact |
| `0x00411690` | `StoryManager::StartLoadedAdventure` | 100.00% | Verified exact |
| `0x00411700` | `StoryManager::LoadSavedAdventure` | 100.00% | Verified exact |
| `0x00411740` | `StoryManager::CaptureAdventureForSave` | 100.00% | Verified exact |
| `0x00411760` | `StoryManager::IsControllerBodyInputEnabled` | 66.67% | Work in progress |
| `0x004117a0` | `StorySession::IsCreditsDue` | 100.00% | Work in progress |
| `0x004117f0` | `StoryManager::FinishSecondarySelection` | 46.79% | Work in progress |
| `0x004119b0` | `StorySession::PlayStoryContinuationScript` | 54.55% | Work in progress |
| `0x00411a30` | `GetFoyerSceneIndex` | 35.44% | Work in progress |
| `0x00411b10` | `StorySession::RecordRaceResult` | 37.55% | Work in progress |
| `0x00411c80` | `IsFoyerModeSelected` | 96.00% | Reviewed near match |
| `0x00411cb0` | `GetFoyerSelectedObjectIndex` | 78.10% | Work in progress |
| `0x00411d40` | `SelectFoyerInputTarget` | 12.50% | Work in progress |
| `0x00411db0` | `ResetFoyerSceneState` | 34.21% | Work in progress |
| `0x00411e50` | `CompleteFoyerSessionTransition` | 91.89% | Work in progress |
| `0x00411e90` | `StoryManager::SetExitAction` | 100.00% | Verified exact |
| `0x00411eb0` | `StoryManager::ActivateCheat` | 39.23% | Work in progress |
| `0x004120c0` | `$CRT_CPP_Initializer(136)` | 100.00% | Verified exact |
| `0x004120d0` | `Static initializer for g_secondaryWheelFullAngle` | 100.00% | Verified exact |
| `0x004120e0` | `$CRT_CPP_Initializer(138)` | 100.00% | Verified exact |
| `0x004120f0` | `Static initializer for g_secondaryWheelPosition` | 100.00% | Verified exact |
| `0x00412110` | `$CRT_CPP_Initializer(140)` | 100.00% | Verified exact |
| `0x00412120` | `Static initializer for g_secondaryWheelHeaderSize` | 100.00% | Verified exact |
| `0x00412150` | `$CRT_CPP_Initializer(142)` | 100.00% | Verified exact |
| `0x00412160` | `Static initializer for g_secondaryWheelIconSize` | 100.00% | Verified exact |
| `0x00412190` | `$CRT_CPP_Initializer(144)` | 100.00% | Verified exact |
| `0x004121a0` | `Static initializer for g_secondaryWheelCenterOffset` | 100.00% | Verified exact |
| `0x004121c0` | `$CRT_CPP_Initializer(146)` | 100.00% | Verified exact |
| `0x004121d0` | `Static initializer for g_secondaryWheelFirstBasis` | 100.00% | Verified exact |
| `0x00412200` | `$CRT_CPP_Initializer(148)` | 100.00% | Verified exact |
| `0x00412210` | `Static initializer for g_secondaryWheelSecondBasis` | 100.00% | Verified exact |
| `0x00412240` | `$CRT_CPP_Initializer(150)` | 100.00% | Verified exact |
| `0x00412250` | `Static initializer for g_secondaryWheelPhase` | 100.00% | Verified exact |
| `0x00412270` | `$CRT_CPP_Initializer(152)` | 100.00% | Verified exact |
| `0x00412280` | `Static initializer for g_secondaryWheelAngularSpeed` | 100.00% | Verified exact |
| `0x004122a0` | `$CRT_CPP_Initializer(154)` | 100.00% | Verified exact |
| `0x004122b0` | `Static initializer for g_secondaryWheelShadowOffset` | 100.00% | Verified exact |
| `0x004122d0` | `SecondaryCategoryWheel::Construct` | 100.00% | Verified exact |
| `0x00412300` | `SecondaryCategoryWheel::Initialize` | 100.00% | Verified exact |
| `0x00412360` | `SecondaryCategoryWheel::Shutdown` | 100.00% | Verified exact |
| `0x00412390` | `SecondaryCategoryWheel::LoadTextures` | 100.00% | Verified exact |
| `0x004123b0` | `SecondaryCategoryWheel::ReleaseTextures` | 100.00% | Verified exact |
| `0x004123e0` | `SecondaryCategoryWheel::CreateSecondaryWheelSprites` | 23.60% | Work in progress |
| `0x004126e0` | `ClearSecondaryManagerAuxiliaryResources` | 3.17% | Work in progress |
| `0x00412770` | `SecondaryCategoryWheel::UpdateSecondaryAuxiliary` | 59.60% | Work in progress |
| `0x00412ca0` | `ProjectSecondaryWheelIcon` | 83.24% | Work in progress |
| `0x00412dd0` | `SecondaryCategoryWheel::SnapshotSecondaryWheelIcons` | 47.40% | Work in progress |
| `0x00412f20` | `SetSecondaryManagerAuxiliaryEnabled` | 19.05% | Work in progress |
| `0x00412f70` | `SecondaryCategoryWheel::CreateSecondaryWheelIcons` | 64.16% | Work in progress |
| `0x004131b0` | `$CRT_CPP_Initializer(156)` | 100.00% | Verified exact |
| `0x004131c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004131d0` | `$CRT_CPP_Initializer(158)` | 100.00% | Verified exact |
| `0x004131e0` | `Static initializer for g_menuInputMode3Names` | 100.00% | Verified exact |
| `0x004132c0` | `MenuInputNameEntry::MenuInputNameEntry` | 100.00% | Verified exact |
| `0x00413300` | `$CRT_CPP_Initializer(160)` | 100.00% | Verified exact |
| `0x00413310` | `Static initializer for g_menuInputMode1Names` | 97.90% | Work in progress |
| `0x00414af0` | `$CRT_CPP_Initializer(162)` | 100.00% | Verified exact |
| `0x00414b00` | `Static initializer for g_menuInputTranslations` | 98.94% | Work in progress |
| `0x004153d0` | `MenuInputTranslationEntry::MenuInputTranslationEntry` | 100.00% | Verified exact |
| `0x004154e0` | `$CRT_CPP_Initializer(164)` | 100.00% | Verified exact |
| `0x004154f0` | `Static initializer for g_menuInputFallbackNames` | 100.00% | Work in progress |
| `0x00415570` | `GetNpcTextBindingName` | 50.00% | Work in progress |
| `0x004155b0` | `GetMenuInputName` | 84.48% | Work in progress |
| `0x00415730` | `$CRT_CPP_Initializer(166)` | 100.00% | Verified exact |
| `0x00415740` | `Static initializer for g_menuInputRowSpacing` | 100.00% | Verified exact |
| `0x00415760` | `MenuInputBindingWidget::MenuInputBindingWidget` | 59.74% | Work in progress |
| `0x004157f0` | `MenuInputBindingWidget::SetFontAndCreateSelectors` | 45.36% | Work in progress |
| `0x004158b0` | `MenuInputBindingWidget::DestroySelectors` | 39.39% | Work in progress |
| `0x00415930` | `MenuInputBindingWidget::Initialize` | 31.03% | Work in progress |
| `0x00415a60` | `MenuInputBindingWidget::Reset` | 100.00% | Verified exact |
| `0x00415ae0` | `MenuInputBindingWidget::HandleInput` | 35.36% | Work in progress |
| `0x00416090` | `MenuInputBindingWidget::SetClipRectangle` | 100.00% | Verified exact |
| `0x00416130` | `MenuInputBindingWidget::UpdateBounds` | 45.87% | Work in progress |
| `0x00416210` | `MenuInputBindingWidget::RefreshRows` | 23.45% | Work in progress |
| `0x00416700` | `MenuInputBindingWidget::SetActionRowSelected` | 100.00% | Verified exact |
| `0x00416780` | `MenuInputBindingWidget::GetMenuActionHeadingTextWidth` | 65.75% | Work in progress |
| `0x004167e0` | `MenuInputBindingWidget::GetMenuInputLabelTextWidth` | 24.37% | Work in progress |
| `0x00416aa0` | `MenuInputBindingWidget::HasDuplicateMenuInputBinding` | 57.89% | Work in progress |
| `0x00416b00` | `$CRT_CPP_Initializer(168)` | 100.00% | Verified exact |
| `0x00416b10` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00416b20` | `MenuTrackSelector::MenuTrackSelector` | 82.61% | Work in progress |
| `0x00416b80` | `SetMenuWidgetFont` | 100.00% | Verified exact |
| `0x00416b90` | `MenuTrackSelector::Initialize` | 43.57% | Work in progress |
| `0x00416da0` | `MenuTrackSelector::Reset` | 100.00% | Verified exact |
| `0x00416df0` | `MenuTrackSelector::HandleInput` | 62.42% | Work in progress |
| `0x00416fe0` | `MenuTrackSelector::SetActive` | 100.00% | Verified exact |
| `0x00417010` | `MenuTrackSelector::PopulateRows` | 29.15% | Work in progress |
| `0x00417230` | `MenuTrackSelector::UpdateRowSelectionVisual` | 69.03% | Work in progress |
| `0x00417300` | `MenuTrackSelector::SetClipRectangle` | 100.00% | Verified exact |
| `0x00417350` | `MenuTrackSelector::UpdateBounds` | 69.16% | Work in progress |
| `0x00417410` | `MenuTrackSelector::FindHoveredRow` | 100.00% | Verified exact |
| `0x00417450` | `MenuTrackSelector::SetLayoutPosition` | 48.32% | Work in progress |
| `0x00417550` | `$CRT_CPP_Initializer(170)` | 100.00% | Verified exact |
| `0x00417560` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00417570` | `$CRT_CPP_Initializer(172)` | 100.00% | Verified exact |
| `0x00417580` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x004175a0` | `$CRT_CPP_Initializer(174)` | 100.00% | Verified exact |
| `0x004175b0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x004175d0` | `InitializeSecondaryModeState` | 46.81% | Work in progress |
| `0x00417630` | `ResetSecondaryManagerModeStateAtEntry` | 0.00% | Work in progress |
| `0x00417640` | `SecondaryInputSequenceState::MergeSecondaryModeInput` | 93.75% | Work in progress |
| `0x00417700` | `SecondaryInputSequenceState::AddSecondaryModeInput` | 92.11% | Work in progress |
| `0x00417790` | `SecondaryInputSequenceState::CheckSecondaryInputSequences` | 40.64% | Work in progress |
| `0x004178a0` | `SecondaryInputSequenceState::ApplySecondaryInputSequence` | 44.22% | Work in progress |
| `0x00417a00` | `$CRT_CPP_Initializer(176)` | 100.00% | Verified exact |
| `0x00417a10` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00417a20` | `$CRT_CPP_Initializer(178)` | 100.00% | Verified exact |
| `0x00417a30` | `Static initializer for g_menuPanelCloseDuration` | 100.00% | Verified exact |
| `0x00417a50` | `$CRT_CPP_Initializer(180)` | 100.00% | Verified exact |
| `0x00417a60` | `Static initializer for g_menuPanelResizeDuration` | 100.00% | Verified exact |
| `0x00417a80` | `$CRT_CPP_Initializer(182)` | 100.00% | Verified exact |
| `0x00417a90` | `Static initializer for g_menuPanelTotalDuration` | 100.00% | Verified exact |
| `0x00417aa0` | `$CRT_CPP_Initializer(184)` | 100.00% | Verified exact |
| `0x00417ab0` | `Static initializer for g_menuPanelCloseEnd` | 100.00% | Verified exact |
| `0x00417ad0` | `$CRT_CPP_Initializer(186)` | 100.00% | Verified exact |
| `0x00417ae0` | `Static initializer for g_menuPanelOpenStart` | 100.00% | Verified exact |
| `0x00417b00` | `$CRT_CPP_Initializer(188)` | 100.00% | Verified exact |
| `0x00417b10` | `Static initializer for g_menuPanelOpenEnd` | 100.00% | Verified exact |
| `0x00417b30` | `$CRT_CPP_Initializer(190)` | 100.00% | Verified exact |
| `0x00417b40` | `Static initializer for g_menuPanelBorder` | 100.00% | Verified exact |
| `0x00417b60` | `$CRT_CPP_Initializer(192)` | 100.00% | Verified exact |
| `0x00417b70` | `Static initializer for g_menuPanelPadding` | 100.00% | Verified exact |
| `0x00417b90` | `$CRT_CPP_Initializer(194)` | 100.00% | Verified exact |
| `0x00417ba0` | `Static initializer for g_menuPanelLargeBorder` | 100.00% | Verified exact |
| `0x00417bc0` | `$CRT_CPP_Initializer(196)` | 100.00% | Verified exact |
| `0x00417bd0` | `Static initializer for g_menuPanelLargePadding` | 100.00% | Verified exact |
| `0x00417bf0` | `$CRT_CPP_Initializer(198)` | 100.00% | Verified exact |
| `0x00417c00` | `Static initializer for g_menuPanelSmallBorder` | 100.00% | Verified exact |
| `0x00417c20` | `$CRT_CPP_Initializer(200)` | 100.00% | Verified exact |
| `0x00417c30` | `Static initializer for g_menuPanelSmallPadding` | 100.00% | Verified exact |
| `0x00417c50` | `$CRT_CPP_Initializer(202)` | 100.00% | Verified exact |
| `0x00417c60` | `Static initializer for g_menuPanelSecondaryBorder` | 100.00% | Verified exact |
| `0x00417c80` | `$CRT_CPP_Initializer(204)` | 100.00% | Verified exact |
| `0x00417c90` | `Static initializer for g_menuPanelSecondaryInset` | 100.00% | Verified exact |
| `0x00417cb0` | `$CRT_CPP_Initializer(206)` | 100.00% | Verified exact |
| `0x00417cc0` | `Static initializer for g_menuPanelSecondaryOffset` | 100.00% | Verified exact |
| `0x00417ce0` | `$CRT_CPP_Initializer(208)` | 100.00% | Verified exact |
| `0x00417cf0` | `Static initializer for g_menuPanelShadowOffset` | 100.00% | Verified exact |
| `0x00417d10` | `MenuPanel::MenuPanel` | 100.00% | Verified exact |
| `0x00417d40` | `MenuPanel::Initialize` | 25.00% | Work in progress |
| `0x00417e30` | `MenuPanel::Release` | 100.00% | Verified exact |
| `0x00417e40` | `MenuPanel::Activate` | 24.47% | Work in progress |
| `0x00417fd0` | `MenuPanel::AllocateSprites` | 47.01% | Work in progress |
| `0x004181c0` | `MenuPanel::ReleaseSprites` | 100.00% | Verified exact |
| `0x00418230` | `MenuPanel::BeginClosing` | 100.00% | Verified exact |
| `0x00418260` | `MenuPanel::Deactivate` | 100.00% | Verified exact |
| `0x00418280` | `MenuPanel::Update` | 61.95% | Work in progress |
| `0x004187f0` | `MenuPanel::UpdateClipping` | 39.07% | Work in progress |
| `0x004189a0` | `MenuPanel::ResetGeometry` | 48.65% | Work in progress |
| `0x00418a10` | `MenuPanel::SetTransitionVelocity` | 30.77% | Work in progress |
| `0x00418ba0` | `MenuPanel::UpdateSpriteGeometry` | 11.68% | Work in progress |
| `0x00418fd0` | `MenuPanel::QuerySelection` | 95.73% | Work in progress |
| `0x00419090` | `MenuPanel::QueryTargetGeometry` | 26.24% | Work in progress |
| `0x00419410` | `MenuPanelSet::Initialize` | 84.38% | Work in progress |
| `0x00419470` | `MenuPanelSet::Release` | 100.00% | Verified exact |
| `0x004194c0` | `MenuPanelSet::Begin` | 100.00% | Verified exact |
| `0x004194f0` | `MenuPanelSet::End` | 100.00% | Verified exact |
| `0x00419520` | `MenuPanelSet::UpdateSecondaryPanels` | 70.89% | Work in progress |
| `0x00419680` | `MenuPanelSet::SetActive` | 100.00% | Verified exact |
| `0x004196d0` | `$CRT_CPP_Initializer(210)` | 100.00% | Verified exact |
| `0x004196e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004196f0` | `MenuWidgetBase::MenuWidgetBase` | 100.00% | Verified exact |
| `0x00419720` | `MenuWidgetBase::SetFont` | 100.00% | Verified exact |
| `0x00419730` | `MenuWidgetBase::RestoreBaseDispatch` | 100.00% | Verified exact |
| `0x00419740` | `MenuWidgetBase::BeginState` | 100.00% | Verified exact |
| `0x00419760` | `MenuWidgetBase::ResetState` | 100.00% | Verified exact |
| `0x00419780` | `MenuWidgetBase::CreateChildSprites` | 47.67% | Work in progress |
| `0x00419910` | `MenuWidgetBase::ReleaseChildSprites` | 100.00% | Verified exact |
| `0x00419940` | `MenuWidgetBase::GetNavigationDirection` | 20.65% | Work in progress |
| `0x00419a00` | `MenuWidgetBase::SetChildClipRectangle` | 100.00% | Verified exact |
| `0x00419a30` | `MenuWidgetBase::UpdateBounds` | 36.00% | Work in progress |
| `0x00419b80` | `InitializeMenuWidgetAnimationTuning` | 63.16% | Work in progress |
| `0x00419bf0` | `InitializeMenuWidgetChoiceTuning` | 100.00% | Verified exact |
| `0x00419c60` | `InitializeMenuWidgetLabelPositionTuning` | 100.00% | Verified exact |
| `0x00419c80` | `MenuVolumeSlider::MenuVolumeSlider` | 100.00% | Verified exact |
| `0x00419cb0` | `MenuVolumeSlider::InitializeMenuVolumeControl` | 38.07% | Work in progress |
| `0x00419fa0` | `MenuVolumeSlider::Destroy` | 100.00% | Verified exact |
| `0x00419ff0` | `MenuVolumeSlider::HandleInput` | 74.83% | Work in progress |
| `0x0041a0c0` | `MenuVolumeSlider::UpdateMarker` | 74.42% | Work in progress |
| `0x0041a120` | `MenuVolumeSlider::SetClipRectangle` | 100.00% | Verified exact |
| `0x0041a170` | `MenuVolumeSlider::UpdateBounds` | 55.28% | Work in progress |
| `0x0041a2d0` | `InitializeMenuRangeMarkerSize` | 100.00% | Verified exact |
| `0x0041a2f0` | `MenuRangeSlider::MenuRangeSlider` | 76.00% | Work in progress |
| `0x0041a340` | `MenuRangeSlider::InitializeMenuRangeControl` | 35.94% | Work in progress |
| `0x0041a760` | `MenuRangeSlider::Reset` | 100.00% | Verified exact |
| `0x0041a7c0` | `MenuRangeSlider::UpdateMarker` | 64.71% | Work in progress |
| `0x0041a810` | `MenuRangeSlider::HandleInput` | 56.35% | Work in progress |
| `0x0041aa50` | `MenuRangeSlider::SetClipRectangle` | 100.00% | Verified exact |
| `0x0041aab0` | `MenuRangeSlider::UpdateBounds` | 100.00% | Verified exact |
| `0x0041ab60` | `MenuRangeSlider::GetPointerValue` | 100.00% | Verified exact |
| `0x0041abf0` | `MenuRangeSlider::SnapValue` | 81.82% | Work in progress |
| `0x0041ac50` | `MenuRangeSlider::UpdateValueLabel` | 76.92% | Work in progress |
| `0x0041acd0` | `MenuToggle::InitializeMenuToggleControl` | 47.78% | Work in progress |
| `0x0041ae40` | `MenuToggle::Reset` | 100.00% | Verified exact |
| `0x0041ae70` | `MenuToggle::HandleInput` | 84.62% | Work in progress |
| `0x0041aee0` | `MenuToggle::GetLabelRectangle` | 58.44% | Work in progress |
| `0x0041afd0` | `MenuToggle::SetClipRectangle` | 100.00% | Verified exact |
| `0x0041b000` | `MenuToggle::UpdateBounds` | 100.00% | Verified exact |
| `0x0041b080` | `MenuChoiceSelector::MenuChoiceSelector` | 94.44% | Work in progress |
| `0x0041b0d0` | `InitializeMenuChoiceSelectorFromMode` | 23.00% | Work in progress |
| `0x0041b510` | `MenuChoiceSelector::Destroy` | 100.00% | Verified exact |
| `0x0041b550` | `MenuChoiceSelector::HandleInput` | 45.74% | Work in progress |
| `0x0041b6f0` | `MenuChoiceSelector::UpdateMenuChoiceSelectorHover` | 100.00% | Verified exact |
| `0x0041b740` | `MenuChoiceSelector::SetClipRectangle` | 100.00% | Verified exact |
| `0x0041b780` | `MenuChoiceSelector::UpdateBounds` | 74.14% | Work in progress |
| `0x0041b840` | `MenuIntegerSelector::FormatNumber` | 43.90% | Work in progress |
| `0x0041b8a0` | `MenuIntegerSelector::InitializeMenuIntegerControl` | 37.42% | Work in progress |
| `0x0041ba00` | `MenuIntegerSelector::Reset` | 100.00% | Verified exact |
| `0x0041ba30` | `MenuIntegerSelector::HandleInput` | 73.47% | Work in progress |
| `0x0041bab0` | `MenuIntegerSelector::SetClipRectangle` | 100.00% | Verified exact |
| `0x0041bae0` | `MenuIntegerSelector::UpdateBounds` | 81.43% | Work in progress |
| `0x0041bbc0` | `MenuLabelSelector::SelectLabel` | 57.97% | Work in progress |
| `0x0041bc20` | `MenuLabelSelector::Initialize` | 36.43% | Work in progress |
| `0x0041be00` | `MenuLabelSelector::Reset` | 100.00% | Verified exact |
| `0x0041be30` | `MenuLabelSelector::HandleInput` | 77.42% | Work in progress |
| `0x0041bec0` | `MenuLabelSelector::SetClipRectangle` | 100.00% | Verified exact |
| `0x0041bef0` | `MenuLabelSelector::UpdateBounds` | 55.84% | Work in progress |
| `0x0041c000` | `$CRT_CPP_Initializer(220)` | 100.00% | Verified exact |
| `0x0041c010` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0041c020` | `$CRT_CPP_Initializer(222)` | 100.00% | Verified exact |
| `0x0041c030` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0041c040` | `$CRT_CPP_Initializer(224)` | 100.00% | Verified exact |
| `0x0041c050` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0041c070` | `$CRT_CPP_Initializer(226)` | 100.00% | Verified exact |
| `0x0041c080` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0041c0a0` | `$CRT_CPP_Initializer(228)` | 100.00% | Verified exact |
| `0x0041c0b0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0041c0d0` | `$CRT_CPP_Initializer(230)` | 100.00% | Verified exact |
| `0x0041c0e0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0041c110` | `InitializeMenuActionDefaultPosition` | 100.00% | Verified exact |
| `0x0041c140` | `InitializeMenuActionPausePosition` | 100.00% | Verified exact |
| `0x0041c170` | `InitializeMenuActionHeaderOffset` | 20.00% | Work in progress |
| `0x0041c1b0` | `InitializeMenuActionFooterPosition` | 100.00% | Verified exact |
| `0x0041c1e0` | `InitializeMenuLayoutMargins` | 100.00% | Verified exact |
| `0x0041c210` | `InitializeMenuChoiceColorA` | 100.00% | Verified exact |
| `0x0041c240` | `InitializeMenuChoiceColorB` | 100.00% | Verified exact |
| `0x0041c260` | `$CRT_CPP_Initializer(246)` | 100.00% | Verified exact |
| `0x0041c270` | `Static initializer for g_menuDisabledColor` | 100.00% | Verified exact |
| `0x0041c2a0` | `InitializeMenuActionHeaderColors` | 15.38% | Work in progress |
| `0x0041c2f0` | `InitializeMenuActionNoticePosition` | 100.00% | Verified exact |
| `0x0041c310` | `MenuManager::MenuManager` | 95.92% | Work in progress |
| `0x0041c3f0` | `MenuManagerAllocationSizeBridge` | 100.00% | Verified exact |
| `0x0041c400` | `MenuManagerDestroyBridge` | 100.00% | Verified exact |
| `0x0041c420` | `MenuManager::~MenuManager` | 100.00% | Verified exact |
| `0x0041c430` | `MenuManager::Initialize` | 48.65% | Work in progress |
| `0x0041c4d0` | `MenuManager::Remove` | 100.00% | Verified exact |
| `0x0041c500` | `MenuManager::LoadResources` | 31.88% | Work in progress |
| `0x0041c680` | `MenuManager::ReleaseResources` | 100.00% | Verified exact |
| `0x0041c6d0` | `MenuManager::ApplyFonts` | 88.46% | Work in progress |
| `0x0041c710` | `MenuManager::CreateMenuManagerWidgets` | 100.00% | Verified exact |
| `0x0041c730` | `MenuManager::DestroyMenuManagerWidgets` | 100.00% | Verified exact |
| `0x0041c750` | `MenuManager::CreateCommonMenuWidgets` | 77.04% | Work in progress |
| `0x0041c810` | `MenuManager::DestroyCommonMenuWidgets` | 91.57% | Work in progress |
| `0x0041c890` | `MenuManager::CreateFrontendMenuWidgets` | 37.21% | Work in progress |
| `0x0041cab0` | `MenuManager::DestroyFrontendMenuWidgets` | 100.00% | Verified exact |
| `0x0041caf0` | `MenuManager::UpdateSecondaryMenuManager` | 71.22% | Work in progress |
| `0x0041d100` | `MenuManager::UpdateMenuTransition` | 53.21% | Work in progress |
| `0x0041d1e0` | `MenuManager::ResetMenuSelectionWidgets` | 39.59% | Work in progress |
| `0x0041d360` | `MenuManager::LayoutMenuOptionWidgets` | 29.57% | Work in progress |
| `0x0041dbf0` | `PushMenuManagerActionState` | 6.90% | Work in progress |
| `0x0041dcc0` | `MenuManager::PopSecondaryMenuActions` | 63.49% | Work in progress |
| `0x0041dd30` | `MenuManager::PopMenuManagerAction` | 40.00% | Work in progress |
| `0x0041dd50` | `BeginMenuManagerMode` | 84.21% | Work in progress |
| `0x0041dd80` | `MenuManager::ResetSecondaryMenuAction` | 100.00% | Verified exact |
| `0x0041ddb0` | `MenuManager::RestoreMenuManagerAction` | 27.03% | Work in progress |
| `0x0041de40` | `MenuManager::CanCancel` | 100.00% | Verified exact |
| `0x0041de70` | `BeginMenuTransition` | 93.75% | Work in progress |
| `0x0041dec0` | `MenuManager::BuildMenuManagerAction` | 26.29% | Work in progress |
| `0x00420bd0` | `ReleaseMenuResolutionNames` | 100.00% | Verified exact |
| `0x00420be0` | `MenuManager::ClearDisplay` | 100.00% | Verified exact |
| `0x00420c80` | `MenuManager::GetInactiveWidget` | 55.67% | Work in progress |
| `0x00420d30` | `ApplyMenuConfirmAction` | 26.29% | Work in progress |
| `0x00422620` | `MenuManager::CompleteSecondaryMenuAction` | 53.33% | Work in progress |
| `0x00422710` | `UpdateMenuManagerCurrentAction` | 46.74% | Work in progress |
| `0x00422b30` | `MenuManager::ProcessMenuWidgetsInput` | 37.08% | Work in progress |
| `0x00422c60` | `MenuManager::UpdateMenuInteractionWidgets` | 55.81% | Work in progress |
| `0x00422d60` | `MenuManager::RefreshMenuNetworkList` | 35.81% | Work in progress |
| `0x00422f50` | `MenuManager::SetInputEnabled` | 100.00% | Verified exact |
| `0x00422fa0` | `MenuManager::SetMenuManagerWaitForInput` | 78.57% | Work in progress |
| `0x00422fd0` | `MenuManager::SetMenuActionInputMask` | 100.00% | Verified exact |
| `0x00422ff0` | `MenuManager::SetMenuManagerSelectedInput` | 100.00% | Verified exact |
| `0x00423000` | `PlayMenuInteractionSound` | 100.00% | Verified exact |
| `0x00423020` | `MenuManager::IsOptionEnabled` | 100.00% | Verified exact |
| `0x00423060` | `MenuManager::CountMenuActionOptions` | 100.00% | Verified exact |
| `0x00423090` | `MenuManager::GetPanelRectangle` | 100.00% | Verified exact |
| `0x004230d0` | `MenuManager::GetSecondaryPanelRectangle` | 100.00% | Verified exact |
| `0x00423100` | `MenuManager::MeasureLocalizedTrackLabelWidth` | 52.17% | Work in progress |
| `0x004231d0` | `GetMenuParentAction` | 100.00% | Verified exact |
| `0x00423200` | `MenuManager::GetSecondaryNestedMenuAction` | 100.00% | Verified exact |
| `0x00423230` | `MenuManager::GetSecondaryPendingMenuAction` | 100.00% | Verified exact |
| `0x00423260` | `MenuManager::UpdateMenuActionBounds` | 33.33% | Work in progress |
| `0x00423540` | `MenuManager::MeasureMenuActionWidth` | 76.36% | Work in progress |
| `0x004235a0` | `MenuManager::HighlightMenuOption` | 67.44% | Work in progress |
| `0x00423640` | `BeginMenuManagerChoice` | 94.55% | Work in progress |
| `0x004236a0` | `MenuManager::SetPanelClipRectangle` | 100.00% | Verified exact |
| `0x00423710` | `MenuManager::SetSecondaryPanelClipRectangle` | 100.00% | Verified exact |
| `0x00423770` | `MenuManager::GetMenuManagerFloatValue` | 18.18% | Work in progress |
| `0x004237a0` | `MenuManager::GetMenuManagerFloatOption` | 9.09% | Work in progress |
| `0x004237e0` | `MenuManager::GetWordOption` | 9.09% | Work in progress |
| `0x00423810` | `MenuManager::GetMenuManagerInitialValue` | 9.09% | Work in progress |
| `0x00423840` | `MenuManager::GetMenuManagerWordAtEight` | 9.09% | Work in progress |
| `0x00423870` | `MenuManager::GetMenuManagerWordAtNine` | 9.09% | Work in progress |
| `0x004238a0` | `MenuManager::GetMenuManagerCharacterChoice` | 6.90% | Work in progress |
| `0x004238e0` | `MenuManager::GetMenuManagerCarChoice` | 5.56% | Work in progress |
| `0x00423940` | `MenuManager::GetMenuEnteredName` | 47.37% | Work in progress |
| `0x00423980` | `MenuManager::CommitMenuInputBindings` | 33.33% | Work in progress |
| `0x00423a00` | `SecondaryMessageBox::Close` | 100.00% | Verified exact |
| `0x00423a30` | `SecondaryMessageBox::Show` | 22.22% | Work in progress |
| `0x00423d00` | `MenuTextPair::SetClipRectangle` | 100.00% | Verified exact |
| `0x00423d30` | `MenuTextPair::GetRectangle` | 87.32% | Work in progress |
| `0x00423e10` | `$CRT_CPP_Initializer(254)` | 100.00% | Verified exact |
| `0x00423e20` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00423e40` | `InitializeSecondaryPointerSize` | 100.00% | Verified exact |
| `0x00423e70` | `InitializeSecondaryPointerOrigin` | 100.00% | Verified exact |
| `0x00423ea0` | `InitializeMenuPointerOffsets` | 100.00% | Verified exact |
| `0x00423ec0` | `MenuNavigationState::Begin` | 40.00% | Work in progress |
| `0x00423fd0` | `MenuNavigationState::End` | 100.00% | Verified exact |
| `0x00423ff0` | `MenuNavigationState::Update` | 71.94% | Work in progress |
| `0x00424130` | `MenuNavigationState::GetPointerPosition` | 34.78% | Work in progress |
| `0x00424160` | `MenuNavigationState::ReadDirectionInput` | 39.02% | Work in progress |
| `0x004241a0` | `MenuNavigationState::IsRecordUnderPointer` | 80.00% | Work in progress |
| `0x00424220` | `MenuNavigationState::IsSpriteUnderPointer` | 80.00% | Work in progress |
| `0x004242b0` | `InitializeMenuTextEntryTuning2Pi` | 33.33% | Work in progress |
| `0x004242d0` | `InitializeMenuTextEntryRowSpacing` | 100.00% | Verified exact |
| `0x00424300` | `InitializeMenuTextEntrySpriteSpacingX` | 100.00% | Verified exact |
| `0x00424330` | `InitializeMenuTextEntrySpriteSpacingY` | 100.00% | Verified exact |
| `0x00424360` | `InitializeMenuTextEntryKeySpacing` | 100.00% | Verified exact |
| `0x00424390` | `InitializeMenuTextEntrySpriteSpacing` | 100.00% | Verified exact |
| `0x004243b0` | `MenuTextEntry::MenuTextEntry` | 68.75% | Work in progress |
| `0x00424430` | `MenuTextEntry::Initialize` | 23.59% | Work in progress |
| `0x00424b10` | `MenuTextEntry::Reset` | 100.00% | Verified exact |
| `0x00424bb0` | `MenuTextEntry::AppendCharacter` | 86.11% | Work in progress |
| `0x00424c40` | `MenuTextEntry::RemoveLastCharacter` | 100.00% | Verified exact |
| `0x00424c80` | `MenuTextEntry::SetKeyboardSelectionColor` | 51.76% | Work in progress |
| `0x00424d10` | `MenuTextEntry::SetTextCursorColor` | 52.17% | Work in progress |
| `0x00424d70` | `MenuTextEntry::HandleInput` | 16.51% | Work in progress |
| `0x004251e0` | `MenuTextEntry::HandleKeyboardInput` | 27.36% | Work in progress |
| `0x00425460` | `MenuTextEntry::GetText` | 100.00% | Verified exact |
| `0x00425480` | `MenuTextEntry::FindPointerSelection` | 52.38% | Work in progress |
| `0x00425560` | `MenuTextEntry::SetClipRectangle` | 100.00% | Verified exact |
| `0x00425610` | `MenuTextEntry::UpdateBounds` | 55.49% | Work in progress |
| `0x00425820` | `$CRT_CPP_Initializer(274)` | 100.00% | Verified exact |
| `0x00425830` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00425850` | `InitializeNetworkStatusFirstLabelOffset` | 100.00% | Verified exact |
| `0x00425880` | `InitializeNetworkStatusSecondLabelOffset` | 100.00% | Verified exact |
| `0x004258b0` | `InitializeNetworkStatusHeadingOffset` | 100.00% | Verified exact |
| `0x004258d0` | `MenuNetworkStatusWidget::MenuNetworkStatusWidget` | 100.00% | Verified exact |
| `0x00425900` | `MenuNetworkStatusWidget::Initialize` | 18.25% | Work in progress |
| `0x00425d70` | `MenuNetworkStatusWidget::Reset` | 100.00% | Verified exact |
| `0x00425dc0` | `MenuNetworkStatusWidget::HandleInput` | 22.01% | Work in progress |
| `0x00426130` | `MenuNetworkStatusWidget::UpdateProviderBounds` | 40.27% | Work in progress |
| `0x00426330` | `MenuNetworkStatusWidget::UpdateBounds` | 23.26% | Work in progress |
| `0x00426430` | `MenuTextGroup::MenuTextGroup` | 100.00% | Verified exact |
| `0x00426460` | `InitializeMenuSessionTrackGroup` | 30.08% | Work in progress |
| `0x00426660` | `MenuTextGroup::Destroy` | 100.00% | Verified exact |
| `0x00426690` | `MenuTextGroup::SetClipRectangle` | 100.00% | Verified exact |
| `0x004266d0` | `MenuTextGroup::UpdateBounds` | 66.67% | Work in progress |
| `0x004267c0` | `MenuBackground::MenuBackground` | 100.00% | Verified exact |
| `0x004267e0` | `MenuBackground::Initialize` | 100.00% | Verified exact |
| `0x00426800` | `MenuBackground::~MenuBackground` | 100.00% | Verified exact |
| `0x00426820` | `MenuBackground::Update` | 20.47% | Work in progress |
| `0x00426a30` | `MenuBackground::Load` | 65.19% | Work in progress |
| `0x00426b60` | `MenuBackground::Release` | 100.00% | Verified exact |
| `0x00426bb0` | `MenuBackground::SetMode` | 100.00% | Verified exact |
| `0x00426bd0` | `MenuBackground::Hide` | 100.00% | Verified exact |
| `0x00426c00` | `MenuBackground::GetMenuCategory` | 17.32% | Work in progress |
| `0x00426d40` | `$CRT_CPP_Initializer(286)` | 100.00% | Verified exact |
| `0x00426d50` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00426d60` | `$CRT_CPP_Initializer(288)` | 100.00% | Verified exact |
| `0x00426d70` | `Static initializer for g_secondaryDefaultBodypartName` | 100.00% | Verified exact |
| `0x00426d80` | `$CRT_CPP_Initializer(290)` | 100.00% | Verified exact |
| `0x00426d90` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00426db0` | `$CRT_CPP_Initializer(292)` | 100.00% | Verified exact |
| `0x00426dc0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00426de0` | `$CRT_CPP_Initializer(294)` | 100.00% | Verified exact |
| `0x00426df0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00426e10` | `$CRT_CPP_Initializer(296)` | 100.00% | Verified exact |
| `0x00426e20` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00426e50` | `InitializeSecondaryManagerAudioNames` | 47.19% | Work in progress |
| `0x00426f00` | `InitializeSecondarySaveMessagePosition` | 100.00% | Verified exact |
| `0x00426f20` | `SecondaryManager::SecondaryManager` | 43.24% | Work in progress |
| `0x00427060` | `SecondaryManagerGetObjectSize` | 100.00% | Verified exact |
| `0x00427070` | `SecondaryManagerDestroyBridge` | 100.00% | Verified exact |
| `0x00427090` | `SecondaryManager::~SecondaryManager` | 100.00% | Verified exact |
| `0x004270a0` | `SecondaryManager::Initialize` | 39.92% | Work in progress |
| `0x00427480` | `SecondaryManager::Remove` | 52.34% | Work in progress |
| `0x004276e0` | `SecondaryManager::LoadAudioResources` | 26.17% | Work in progress |
| `0x004278d0` | `SecondaryManager::ReleaseAudioResources` | 100.00% | Verified exact |
| `0x00427910` | `ApplySavedAudioLevels` | 50.00% | Work in progress |
| `0x00427970` | `ApplySavedAudioQuality` | 100.00% | Verified exact |
| `0x004279b0` | `SecondaryManager::BeginStartup` | 69.57% | Work in progress |
| `0x00427a00` | `SecondaryManager::Update` | 74.73% | Work in progress |
| `0x00427d90` | `EnterSecondaryManagerMode` | 93.33% | Work in progress |
| `0x00427df0` | `SecondaryManager::EnterMainMenu` | 100.00% | Verified exact |
| `0x00427e40` | `SelectSecondaryManagerChoice` | 93.33% | Work in progress |
| `0x00427eb0` | `SecondaryManager::UpdateMenuMode` | 49.19% | Work in progress |
| `0x00428270` | `SecondaryManager::UpdateSpecialMode` | 60.45% | Work in progress |
| `0x00428540` | `SecondaryManager::PrepareSavedGame` | 100.00% | Verified exact |
| `0x004285a0` | `SecondaryManager::ValidateSavedGame` | 100.00% | Verified exact |
| `0x00428620` | `ComputeSecondarySaveChecksum` | 61.90% | Work in progress |
| `0x00428650` | `PrepareSecondarySessionPlayers` | 12.40% | Work in progress |
| `0x00428bf0` | `GetSecondaryDefaultRacerCount` | 81.36% | Work in progress |
| `0x00428c50` | `SecondaryManager::AssignSecondarySessionPlayers` | 37.16% | Work in progress |
| `0x00428e40` | `ChooseSecondarySessionCharacters` | 26.45% | Work in progress |
| `0x00429060` | `SecondaryManager::IsSecondaryButtonPressed` | 96.88% | Work in progress |
| `0x004290b0` | `SecondaryManager::AcquirePreviewCamera` | 72.97% | Work in progress |
| `0x00429130` | `SecondaryManager::ReleasePreviewCamera` | 90.00% | Work in progress |
| `0x00429180` | `SecondaryManager::AcquireMenuPreviewCharacter` | 66.67% | Work in progress |
| `0x004291e0` | `SecondaryManager::ReleasePreviewCharacter` | 53.85% | Work in progress |
| `0x00429220` | `SecondaryManager::AcquireMenuPreviewAmbient` | 66.67% | Work in progress |
| `0x00429280` | `SecondaryManager::ReleaseMenuPreviewAmbient` | 100.00% | Verified exact |
| `0x004292a0` | `SecondaryManager::AcquireMenuPreviewLight` | 72.97% | Work in progress |
| `0x00429320` | `SecondaryManager::ReleaseMenuPreviewLight` | 95.45% | Reviewed near match |
| `0x00429370` | `SecondaryManager::BeginSecondarySave` | 66.67% | Work in progress |
| `0x004293b0` | `SecondaryManager::BeginSecondaryLoad` | 33.33% | Work in progress |
| `0x004293d0` | `SecondaryManager::EnterSpecialMode` | 100.00% | Verified exact |
| `0x004293f0` | `SecondaryManager::SetSecondarySaveSlot` | 100.00% | Verified exact |
| `0x00429400` | `SecondaryManager::LoadSavedGame` | 97.84% | Work in progress |
| `0x00429580` | `SecondaryManager::ApplySavedSettings` | 98.00% | Reviewed near match |
| `0x00429620` | `UpdateMenuResolution` | 24.62% | Work in progress |
| `0x00429730` | `SecondaryManager::BeginCharacterSelection` | 100.00% | Verified exact |
| `0x00429750` | `SecondaryManager::BeginCarSelection` | 100.00% | Verified exact |
| `0x00429790` | `SetSecondaryManagerMoviePath` | 95.24% | Work in progress |
| `0x004297d0` | `SecondaryManager::LoadMenuResources` | 45.69% | Work in progress |
| `0x0042a2e0` | `InitializeSecondaryDirectionalLight` | 68.18% | Work in progress |
| `0x0042a330` | `DestroySecondaryDirectionalLight` | 88.24% | Work in progress |
| `0x0042a360` | `InitializeSecondaryAmbientLight` | 80.00% | Work in progress |
| `0x0042a380` | `SecondaryManager::ReleaseMenuResources` | 70.99% | Work in progress |
| `0x0042a550` | `SecondaryManager::LoadLanguageStrings` | 95.30% | Work in progress |
| `0x0042a660` | `SecondaryManager::ReleaseLocalizedMenuResources` | 83.72% | Work in progress |
| `0x0042a6b0` | `SecondaryManager::ApplyMenuLanguage` | 51.43% | Work in progress |
| `0x0042a6f0` | `BeginSecondaryManagerFallback` | 58.33% | Work in progress |
| `0x0042a740` | `SecondaryManager::RestoreStartupRendering` | 100.00% | Verified exact |
| `0x0042a770` | `SecondaryManager::ReturnToController` | 100.00% | Verified exact |
| `0x0042a7e0` | `RecordRaceWinner` | 38.78% | Work in progress |
| `0x0042a860` | `RequestDeferredWindowDestruction` | 100.00% | Verified exact |
| `0x0042a870` | `SecondaryManager::EnumerateDisplayModes` | 37.43% | Work in progress |
| `0x0042aac0` | `SecondaryManager::RefreshSecondaryResolution` | 20.00% | Work in progress |
| `0x0042ab00` | `SecondaryManager::DetectKeyboardLanguage` | 48.54% | Work in progress |
| `0x0042ac90` | `SecondaryManager::PrepareSplash` | 21.82% | Work in progress |
| `0x0042af30` | `IsRunningFromOpticalMedia` | 100.00% | Verified exact |
| `0x0042af50` | `$CRT_CPP_Initializer(302)` | 100.00% | Verified exact |
| `0x0042af60` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0042af70` | `SecondaryManagerMediaState::InitializeBindings` | 45.87% | Work in progress |
| `0x0042b1e0` | `SecondaryManagerMediaState::EnableSlot` | 100.00% | Verified exact |
| `0x0042b200` | `SecondaryManagerMediaState::IsSlotEnabled` | 100.00% | Verified exact |
| `0x0042b220` | `SecondaryManagerMediaState::Refresh` | 49.50% | Work in progress |
| `0x0042b2b0` | `SecondaryManagerMediaState::GetSlot` | 100.00% | Verified exact |
| `0x0042b2c0` | `SecondaryManagerMediaState::HasActiveSlot` | 77.42% | Work in progress |
| `0x0042b300` | `SecondaryManagerMediaState::PauseConditionSlotIsSet` | 87.50% | Work in progress |
| `0x0042b330` | `GetFoyerInputMask` | 54.55% | Work in progress |
| `0x0042b3b0` | `InitializeMenuCarPreviewCameraDistance` | 33.33% | Work in progress |
| `0x0042b3d0` | `InitializeMenuCarPreviewSize` | 100.00% | Verified exact |
| `0x0042b400` | `InitializeMenuCarPreviewVehicleParameters` | 100.00% | Verified exact |
| `0x0042b430` | `InitializeMenuCarPreviewCameraPosition` | 100.00% | Verified exact |
| `0x0042b460` | `InitializeMenuCarPreviewTargetOffset` | 100.00% | Verified exact |
| `0x0042b490` | `InitializeMenuCarPreviewAmbientColor` | 100.00% | Verified exact |
| `0x0042b4c0` | `InitializeMenuCarPreviewFirstAmbient` | 36.36% | Work in progress |
| `0x0042b500` | `InitializeMenuCarPreviewFirstDiffuse` | 18.18% | Work in progress |
| `0x0042b540` | `InitializeMenuCarPreviewFirstSpecular` | 36.36% | Work in progress |
| `0x0042b580` | `InitializeMenuCarPreviewFirstDirection` | 100.00% | Verified exact |
| `0x0042b5b0` | `InitializeMenuCarPreviewSecondAmbient` | 36.36% | Work in progress |
| `0x0042b5f0` | `InitializeMenuCarPreviewSecondDiffuse` | 18.18% | Work in progress |
| `0x0042b630` | `InitializeMenuCarPreviewSecondSpecular` | 36.36% | Work in progress |
| `0x0042b670` | `InitializeMenuCarPreviewSecondDirection` | 100.00% | Verified exact |
| `0x0042b690` | `MenuCarPreviewSelector::MenuCarPreviewSelector` | 21.43% | Work in progress |
| `0x0042b710` | `MenuCarPreviewSelector::SetFont` | 66.67% | Work in progress |
| `0x0042b770` | `MenuCarPreviewSelector::ReleaseResources` | 83.72% | Work in progress |
| `0x0042b7c0` | `MenuCarPreviewSelector::Initialize` | 69.41% | Work in progress |
| `0x0042b900` | `MenuCarPreviewSelector::AddChoice` | 100.00% | Verified exact |
| `0x0042b920` | `MenuCarPreviewSelector::SelectChoice` | 42.42% | Work in progress |
| `0x0042b990` | `MenuCarPreviewSelector::HandleInput` | 50.38% | Work in progress |
| `0x0042baa0` | `MenuCarPreviewSelector::Reset` | 95.83% | Work in progress |
| `0x0042bb00` | `MenuCarPreviewSelector::SetClipRectangle` | 54.76% | Work in progress |
| `0x0042bb90` | `MenuCarPreviewSelector::UpdateBounds` | 71.01% | Work in progress |
| `0x0042bc90` | `MenuCarPreviewSelector::GetChoice` | 100.00% | Verified exact |
| `0x0042bcb0` | `MenuCarPreviewSelector::InitializeLighting` | 20.85% | Work in progress |
| `0x0042bea0` | `MenuCarPreviewSelector::ReleaseLighting` | 72.13% | Work in progress |
| `0x0042bf00` | `MenuCarPreviewSelector::ConfigureViewport` | 33.96% | Work in progress |
| `0x0042c0e0` | `$CRT_CPP_Initializer(336)` | 100.00% | Verified exact |
| `0x0042c0f0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0042c150` | `InitializeCharacterPreviewSize` | 100.00% | Verified exact |
| `0x0042c180` | `InitializeCharacterPreviewPosition` | 100.00% | Verified exact |
| `0x0042c1b0` | `InitializeCharacterPreviewCameraPosition` | 100.00% | Verified exact |
| `0x0042c1e0` | `InitializeCharacterPreviewTargetOffset` | 100.00% | Verified exact |
| `0x0042c210` | `InitializeCharacterPreviewAmbientColor` | 100.00% | Verified exact |
| `0x0042c240` | `InitializeCharacterPreviewFirstAmbient` | 100.00% | Verified exact |
| `0x0042c280` | `InitializeCharacterPreviewFirstDiffuse` | 100.00% | Verified exact |
| `0x0042c2c0` | `InitializeCharacterPreviewFirstSpecular` | 100.00% | Verified exact |
| `0x0042c300` | `InitializeCharacterPreviewFirstDirection` | 100.00% | Verified exact |
| `0x0042c330` | `InitializeCharacterPreviewSecondAmbient` | 100.00% | Verified exact |
| `0x0042c370` | `InitializeCharacterPreviewSecondDiffuse` | 100.00% | Verified exact |
| `0x0042c3b0` | `InitializeCharacterPreviewSecondSpecular` | 100.00% | Verified exact |
| `0x0042c3f0` | `InitializeCharacterPreviewSecondDirection` | 100.00% | Verified exact |
| `0x0042c410` | `MenuCharacterPreviewSelector::MenuCharacterPreviewSelector` | 32.88% | Work in progress |
| `0x0042c4b0` | `MenuCharacterPreviewSelector::ReleasePreviewResources` | 78.43% | Work in progress |
| `0x0042c510` | `MenuCharacterPreviewSelector::Initialize` | 61.22% | Work in progress |
| `0x0042c670` | `MenuCharacterPreviewSelector::AddChoice` | 100.00% | Verified exact |
| `0x0042c6b0` | `MenuCharacterPreviewSelector::SelectChoice` | 100.00% | Verified exact |
| `0x0042c6d0` | `MenuCharacterPreviewSelector::HandleInput` | 54.41% | Work in progress |
| `0x0042c7a0` | `MenuCharacterPreviewSelector::Reset` | 52.38% | Work in progress |
| `0x0042c810` | `MenuCharacterPreviewSelector::ApplyChoice` | 0.00% | Work in progress |
| `0x0042c880` | `MenuCharacterPreviewSelector::SetClipRectangle` | 54.76% | Work in progress |
| `0x0042c910` | `MenuCharacterPreviewSelector::UpdateBounds` | 71.01% | Work in progress |
| `0x0042ca10` | `MenuCharacterPreviewSelector::GetChoice` | 100.00% | Verified exact |
| `0x0042ca50` | `MenuCharacterPreviewSelector::InitializeLighting` | 22.22% | Work in progress |
| `0x0042cc40` | `MenuCharacterPreviewSelector::ReleaseLighting` | 72.13% | Work in progress |
| `0x0042cca0` | `MenuCharacterPreviewSelector::ConfigureViewport` | 33.96% | Work in progress |
| `0x0042ce40` | `$CRT_CPP_Initializer(366)` | 100.00% | Verified exact |
| `0x0042ce50` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0042ce60` | `BitmapFontSet::BitmapFontSet` | 100.00% | Verified exact |
| `0x0042ce80` | `BitmapFontSet::~BitmapFontSet` | 0.00% | Work in progress |
| `0x0042cef0` | `BitmapFontSet::Initialize` | 19.67% | Work in progress |
| `0x0042d020` | `BitmapFontSet::Release` | 86.79% | Work in progress |
| `0x0042d0b0` | `$CRT_CPP_Initializer(368)` | 100.00% | Verified exact |
| `0x0042d0c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0042d0d0` | `$CRT_CPP_Initializer(370)` | 100.00% | Verified exact |
| `0x0042d0e0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0042d0f0` | `$CRT_CPP_Initializer(372)` | 100.00% | Verified exact |
| `0x0042d100` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0042d120` | `$CRT_CPP_Initializer(374)` | 100.00% | Verified exact |
| `0x0042d130` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0042d150` | `$CRT_CPP_Initializer(376)` | 100.00% | Verified exact |
| `0x0042d160` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0042d180` | `$CRT_CPP_Initializer(378)` | 100.00% | Verified exact |
| `0x0042d190` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0042d1b0` | `$CRT_CPP_Initializer(380)` | 100.00% | Verified exact |
| `0x0042d1c0` | `Static initializer for g_mapMarkerFactoryRegistration` | 100.00% | Verified exact |
| `0x0042d270` | `HUDManagerCalcMapParameters` | 40.65% | Work in progress |
| `0x0042d5f0` | `RaceHudManager::MapPosition` | 81.67% | Work in progress |
| `0x0042d6e0` | `RaceHud::UpdateMapDots` | 51.22% | Work in progress |
| `0x0042d960` | `$CRT_CPP_Initializer(384)` | 100.00% | Verified exact |
| `0x0042d970` | `Static initializer for g_raceHudSafeMargin` | 100.00% | Verified exact |
| `0x0042d990` | `$CRT_CPP_Initializer(386)` | 100.00% | Verified exact |
| `0x0042d9a0` | `Static initializer for g_raceHudSafeMargins` | 100.00% | Verified exact |
| `0x0042d9c0` | `InitializeRaceHudPositions` | 100.00% | Verified exact |
| `0x0042da00` | `RaceHudPositions::GetHUDPosFileName` | 92.09% | Work in progress |
| `0x0042db40` | `RaceHudPositions::ReadHUDPositionsFromFile` | 64.82% | Work in progress |
| `0x0042dcb0` | `RaceHudPositions::ParseRaceHudPositionNumber` | 80.85% | Work in progress |
| `0x0042dd40` | `GetSecondaryProgressLayoutPosition` | 100.00% | Verified exact |
| `0x0042dd50` | `$CRT_CPP_Initializer(388)` | 100.00% | Verified exact |
| `0x0042dd60` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0042dd70` | `$CRT_CPP_Initializer(390)` | 100.00% | Verified exact |
| `0x0042dd80` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0042dd90` | `$CRT_CPP_Initializer(392)` | 100.00% | Verified exact |
| `0x0042dda0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0042ddc0` | `$CRT_CPP_Initializer(394)` | 100.00% | Verified exact |
| `0x0042ddd0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0042ddf0` | `$CRT_CPP_Initializer(396)` | 100.00% | Verified exact |
| `0x0042de00` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0042de20` | `$CRT_CPP_Initializer(398)` | 100.00% | Verified exact |
| `0x0042de30` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0042de50` | `$CRT_CPP_Initializer(400)` | 100.00% | Verified exact |
| `0x0042de60` | `Static initializer for g_raceHudArrowOffset` | 100.00% | Verified exact |
| `0x0042de80` | `$CRT_CPP_Initializer(402)` | 100.00% | Verified exact |
| `0x0042de90` | `Static initializer for g_raceHudArrowOffsetHigh` | 100.00% | Verified exact |
| `0x0042deb0` | `$CRT_CPP_Initializer(404)` | 100.00% | Verified exact |
| `0x0042dec0` | `Static initializer for g_raceHudArrowOffsetLow` | 100.00% | Verified exact |
| `0x0042dee0` | `$CRT_CPP_Initializer(406)` | 100.00% | Verified exact |
| `0x0042def0` | `Static initializer for g_raceHudArrowRaceOffset` | 100.00% | Verified exact |
| `0x0042df10` | `$CRT_CPP_Initializer(408)` | 100.00% | Verified exact |
| `0x0042df20` | `Static initializer for g_raceHudArrowTargetOffset` | 100.00% | Verified exact |
| `0x0042df40` | `$CRT_CPP_Initializer(410)` | 100.00% | Verified exact |
| `0x0042df50` | `Static initializer for g_raceHudArrowTravelRate` | 100.00% | Verified exact |
| `0x0042df70` | `$CRT_CPP_Initializer(412)` | 100.00% | Verified exact |
| `0x0042df80` | `Static initializer for g_raceHudFadeRate` | 100.00% | Verified exact |
| `0x0042dfa0` | `ConstructRaceHud` | 42.11% | Work in progress |
| `0x0042e040` | `DestroyRaceHud` | 100.00% | Verified exact |
| `0x0042e060` | `RaceHud::Destruct` | 100.00% | Verified exact |
| `0x0042f140` | `ConstructRaceHudArrow` | 20.69% | Work in progress |
| `0x0042f190` | `CaptureLifecycleTransform` | 92.00% | Work in progress |
| `0x0042f1d0` | `GetCapturedLifecycleTransform` | 100.00% | Verified exact |
| `0x0042f210` | `IsLifecycleActive` | 100.00% | Verified exact |
| `0x0042f230` | `GetLifecycleParentValue` | 100.00% | Verified exact |
| `0x0042f240` | `ClearLifecycleMotion` | 9.09% | Work in progress |
| `0x0042f2b0` | `GetLifecyclePosition` | 100.00% | Verified exact |
| `0x0042f2d0` | `GetLifecycleRotation` | 100.00% | Verified exact |
| `0x0042f2f0` | `GetLifecycleOrientation` | 100.00% | Verified exact |
| `0x0042f310` | `SetLifecyclePosition` | 100.00% | Verified exact |
| `0x0042f350` | `SetLifecycleOrientation` | 100.00% | Verified exact |
| `0x0042f3a0` | `DestroyCharacterVisualHead` | 83.33% | Work in progress |
| `0x0042f3f0` | `HUDShutDownObject` | 100.00% | Verified exact |
| `0x0042f490` | `ConfigureFoyerSceneObjectForController` | 36.67% | Work in progress |
| `0x0042f600` | `ResetFoyerSceneObjectForExit` | 20.00% | Work in progress |
| `0x0042f620` | `RaceHud::ShowRaceHudDisplay` | 56.10% | Work in progress |
| `0x00430090` | `RefreshSecondaryProgressWidget` | 22.59% | Work in progress |
| `0x004302c0` | `SetFoyerSceneObjectLayer` | 100.00% | Verified exact |
| `0x00430300` | `HUDUpdateObject` | 42.93% | Work in progress |
| `0x004307a0` | `RaceHud::ShowRaceHudNetworkResults` | 35.67% | Work in progress |
| `0x004309c0` | `RaceHud::UpdateRaceHudLapText` | 74.29% | Work in progress |
| `0x00430ad0` | `RaceHud::UpdateRaceHudTimes` | 67.20% | Work in progress |
| `0x00430b80` | `RaceHud::UpdateRaceHudBonusTime` | 58.62% | Work in progress |
| `0x00430bf0` | `RaceHud::UpdateRaceHudBestLapMessage` | 90.80% | Work in progress |
| `0x00430d20` | `RaceHud::UpdateRecordText` | 50.38% | Work in progress |
| `0x00430ee0` | `RaceHud::UpdateRaceHudPlace` | 72.29% | Work in progress |
| `0x00430f60` | `RaceHud::UpdateRaceHudSpeed` | 51.89% | Work in progress |
| `0x004310a0` | `RaceHud::UpdateRaceHudArrow` | 26.29% | Work in progress |
| `0x00431ef0` | `Vector3::Dot` | 100.00% | Verified exact |
| `0x00431f10` | `RaceHud::UpdateRaceHudPowerBar` | 31.35% | Work in progress |
| `0x004321f0` | `RaceHud::UpdateRaceHudBrickCount` | 100.00% | Verified exact |
| `0x00432260` | `RaceHud::GetRaceHudWeaponFlashInterval` | 100.00% | Verified exact |
| `0x004322a0` | `RaceHud::GetRaceHudWeaponFlashPeriod` | 100.00% | Verified exact |
| `0x00432310` | `RaceHud::UpdateRaceHudWeapon` | 51.63% | Work in progress |
| `0x004328d0` | `RaceHud::UpdateRaceHudOpponentWeapons` | 51.05% | Work in progress |
| `0x00432ae0` | `RaceHud::UpdateRaceHudTarget` | 69.87% | Work in progress |
| `0x00432c30` | `RaceHud::ProjectRaceHudPoint` | 65.14% | Work in progress |
| `0x00432d90` | `ClearFoyerSceneObjectOverlays` | 74.36% | Work in progress |
| `0x00432e00` | `RaceHud::GetRaceHudPlaceStringIndex` | 52.94% | Work in progress |
| `0x00432e40` | `ConstructControllerHudManager` | 60.87% | Work in progress |
| `0x00432e90` | `DestroyRaceHudManager` | 100.00% | Verified exact |
| `0x00432eb0` | `RaceHudManager::Destruct` | 100.00% | Verified exact |
| `0x00433050` | `PrepareFoyerSceneSelection` | 62.22% | Work in progress |
| `0x00433090` | `ResetFoyerSceneStateObjects` | 19.51% | Work in progress |
| `0x004330c0` | `SetFoyerMenuSceneActive` | 56.52% | Work in progress |
| `0x00433130` | `RefreshSecondaryModeWidgets` | 54.55% | Work in progress |
| `0x004332b0` | `RemoveRaceHudArrow` | 100.00% | Verified exact |
| `0x00433400` | `SetRaceHudArrowOverlay` | 10.00% | Work in progress |
| `0x00433480` | `IntegrateFoyerLifecycleMotion` | 50.00% | Work in progress |
| `0x00433490` | `ApplyFoyerLifecycleForces` | 50.00% | Work in progress |
| `0x004334a0` | `$CRT_CPP_Initializer(414)` | 100.00% | Verified exact |
| `0x004334b0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004334c0` | `GlobalOverlayGlyphReplacementManagerView::Initialize` | 40.96% | Work in progress |
| `0x00433640` | `GlobalOverlayGlyphReplacementManagerView::Release` | 76.47% | Work in progress |
| `0x00433680` | `GlobalOverlayGlyphReplacementManagerView::LoadIconTextures` | 100.00% | Verified exact |
| `0x00433700` | `GlobalOverlayGlyphReplacementManagerView::ReleaseIconTextures` | 100.00% | Verified exact |
| `0x00433750` | `GlobalOverlayGlyphReplacementManagerView::SetPlayerName` | 100.00% | Verified exact |
| `0x004337b0` | `$CRT_CPP_Initializer(418)` | 100.00% | Verified exact |
| `0x004337c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004337d0` | `$CRT_CPP_Initializer(420)` | 100.00% | Verified exact |
| `0x004337e0` | `Static initializer for g_controllerLoadingProgressOrigin` | 100.00% | Verified exact |
| `0x00433800` | `$CRT_CPP_Initializer(422)` | 100.00% | Verified exact |
| `0x00433810` | `Static initializer for g_controllerLoadingProgressSize` | 100.00% | Verified exact |
| `0x00433830` | `$CRT_CPP_Initializer(424)` | 100.00% | Verified exact |
| `0x00433840` | `Static initializer for g_controllerLoadingEqualizerOrigin` | 100.00% | Verified exact |
| `0x00433860` | `$CRT_CPP_Initializer(426)` | 100.00% | Verified exact |
| `0x00433870` | `Static initializer for g_controllerLoadingEqualizerSize` | 100.00% | Verified exact |
| `0x00433890` | `$CRT_CPP_Initializer(428)` | 100.00% | Verified exact |
| `0x004338a0` | `Static initializer for g_controllerLoadingWordSize` | 100.00% | Verified exact |
| `0x004338c0` | `ControllerLoadingProgress::ConstructControllerSelectionState` | 100.00% | Verified exact |
| `0x004338f0` | `ControllerLoadingProgress::InitializeControllerSelectionProgress` | 81.82% | Work in progress |
| `0x004339a0` | `ControllerLoadingProgress::FinalizeControllerSelectionProgress` | 100.00% | Verified exact |
| `0x004339e0` | `ControllerLoadingProgress::UpdateControllerSelectionProgress` | 86.79% | Work in progress |
| `0x00433aa0` | `ControllerLoadingProgress::AdvanceControllerLoadingEqualizer` | 84.08% | Work in progress |
| `0x00433c50` | `ControllerLoadingProgress::CreateControllerLoadingSprites` | 35.05% | Work in progress |
| `0x00433fc0` | `ControllerLoadingProgress::UpdateControllerLoadingSprites` | 69.23% | Work in progress |
| `0x00434060` | `ControllerLoadingProgress::UpdateControllerLoadingEqualizerBar` | 40.00% | Work in progress |
| `0x00434150` | `ReadSignedClockSeconds` | 100.00% | Verified exact |
| `0x004341a0` | `$CRT_CPP_Initializer(430)` | 100.00% | Verified exact |
| `0x004341b0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004341c0` | `$CRT_CPP_Initializer(432)` | 100.00% | Verified exact |
| `0x004341d0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x004341e0` | `$CRT_CPP_Initializer(434)` | 100.00% | Verified exact |
| `0x004341f0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00434210` | `$CRT_CPP_Initializer(436)` | 100.00% | Verified exact |
| `0x00434220` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00434240` | `ControllerEventRecordTable::ConstructControllerEventRecords` | 18.18% | Work in progress |
| `0x004342a0` | `OverlayTextureManagerLoadHUDTextures` | 85.56% | Work in progress |
| `0x00434b00` | `ControllerEventRecord::SetFullRegion` | 100.00% | Verified exact |
| `0x00434b20` | `ReleaseRaceHudTextures` | 100.00% | Verified exact |
| `0x00434bc0` | `ControllerEventRecordTable::LoadTextBoxTextures` | 56.50% | Work in progress |
| `0x00434d90` | `ControllerEventRecordTable::SetPixelTextureRegion` | 100.00% | Verified exact |
| `0x00434e00` | `ControllerEventRecordTable::SetFullTextureRegion` | 100.00% | Verified exact |
| `0x00434e30` | `ControllerEventRecordTable::ReleaseHudTextures` | 100.00% | Verified exact |
| `0x00434e70` | `GetSecondaryPortraitAtlasMask` | 78.95% | Work in progress |
| `0x00434ed0` | `ControllerEventRecordTable::LoadCharacterFaceTextures` | 100.00% | Verified exact |
| `0x00435870` | `ControllerEventRecordTable::ReleaseSecondaryNpcPortraits` | 26.26% | Work in progress |
| `0x00435970` | `ControllerEventRecordTable::LoadPlayerFaceTextures` | 100.00% | Verified exact |
| `0x004359a0` | `GetNpcTextPlayerPortrait` | 73.33% | Work in progress |
| `0x00435a30` | `ControllerEventRecordTable::LoadSecondaryPortraitTexture` | 93.79% | Work in progress |
| `0x00435b40` | `ControllerEventRecordTable::LoadSecondaryControllerPreview` | 76.92% | Work in progress |
| `0x00435bc0` | `ControllerEventRecordTable::ReleaseSecondaryControllerPreview` | 50.00% | Work in progress |
| `0x00435c40` | `ControllerEventRecordTable::LoadMenuTextures` | 97.27% | Work in progress |
| `0x00436070` | `ControllerEventRecordTable::ReleaseControllerPauseMenuTextures` | 100.00% | Verified exact |
| `0x004360d0` | `ControllerEventRecordTable::LoadMenuBoxTextures` | 84.62% | Work in progress |
| `0x00436af0` | `ControllerEventRecordTable::ReleaseControllerBuilderTextures` | 15.14% | Work in progress |
| `0x00436e10` | `ControllerEventRecordTable::LoadSecondaryBackGroundTextures` | 61.74% | Work in progress |
| `0x00436f20` | `ControllerEventRecordTable::ReleaseBackgroundTextures` | 100.00% | Verified exact |
| `0x00436f50` | `ControllerEventRecordTable::LoadSecondaryCircularThingTextures` | 95.45% | Work in progress |
| `0x00437350` | `ControllerEventRecordTable::ReleaseMenuWheelTextures` | 100.00% | Verified exact |
| `0x00437380` | `ControllerEventRecordTable::LoadMouseCursorTextures` | 100.00% | Verified exact |
| `0x00437400` | `ControllerEventRecordTable::ReleaseCursorTextures` | 100.00% | Verified exact |
| `0x00437430` | `ControllerEventRecordTable::LoadLoadingScreenTextures` | 93.37% | Work in progress |
| `0x00437770` | `ControllerEventRecordTable::ReleaseLoadingTextures` | 100.00% | Verified exact |
| `0x00437860` | `InitializeNpcTextBorderSize` | 25.00% | Work in progress |
| `0x00437890` | `InitializeNpcTextPortraitSize` | 25.00% | Work in progress |
| `0x004378c0` | `InitializeNpcTextPosition` | 25.00% | Work in progress |
| `0x004378f0` | `InitializeNpcTextLineOffset` | 25.00% | Work in progress |
| `0x00437920` | `InitializeNpcTextContinueSize` | 100.00% | Verified exact |
| `0x00437950` | `InitializeNpcTextContinueOffset` | 100.00% | Verified exact |
| `0x00437970` | `NestedTextBoxManagerPrefix::NestedTextBoxManagerPrefix` | 50.00% | Work in progress |
| `0x004379f0` | `TextBoxGetObjectSize` | 100.00% | Verified exact |
| `0x00437a00` | `NestedTextBoxManagerDestroy` | 100.00% | Verified exact |
| `0x00437a20` | `NestedTextBoxManagerDestructor` | 100.00% | Verified exact |
| `0x00437a30` | `TextBoxInitialiseObject` | 76.92% | Work in progress |
| `0x00437a50` | `TextBoxShutDownObject` | 39.39% | Work in progress |
| `0x00437ac0` | `NestedTextBoxManagerUpdate` | 34.53% | Work in progress |
| `0x00437dc0` | `InitializeNestedNpcTextBox` | 29.60% | Work in progress |
| `0x00438540` | `ClearTextBoxManagerResources` | 39.39% | Work in progress |
| `0x004385c0` | `WrapNpcTextLines` | 35.56% | Work in progress |
| `0x00438940` | `NormalizeNpcTextChunk` | 30.25% | Work in progress |
| `0x00438ac0` | `ExpandNpcTextInputBinding` | 34.78% | Work in progress |
| `0x00438b50` | `SetNestedTextBoxFade` | 97.73% | Work in progress |
| `0x00438be0` | `NestedTextBoxManagerPrefix::HasActivePauseTarget` | 53.33% | Work in progress |
| `0x00438c40` | `StartNpcTextVoice` | 32.79% | Work in progress |
| `0x00438c90` | `ReleaseTextBoxManagerResource` | 100.00% | Verified exact |
| `0x00438cb0` | `NestedTextBoxManagerPrefix::UpdateVoiceResource` | 70.40% | Work in progress |
| `0x00438d60` | `SelectTextBoxVoice` | 44.03% | Work in progress |
| `0x00438e50` | `TextBoxManager::TextBoxManager` | 93.75% | Work in progress |
| `0x00438e80` | `TextBoxManagerGetObjectSize` | 100.00% | Verified exact |
| `0x00438e90` | `TextBoxManagerDestroy` | 86.96% | Work in progress |
| `0x00438ec0` | `TextBoxManager::Initialize` | 33.33% | Work in progress |
| `0x00438fa0` | `TextBoxManager::Remove` | 40.00% | Work in progress |
| `0x00438fd0` | `ConfigureNpcTextBox` | 43.08% | Work in progress |
| `0x00439030` | `TextBoxManager::ResetActive` | 100.00% | Verified exact |
| `0x00439040` | `TextBoxManager::UpdateFade` | 54.55% | Work in progress |
| `0x00439050` | `SetNpcTextCharacterInterval` | 100.00% | Verified exact |
| `0x00439060` | `GetNpcTextCharacterInterval` | 100.00% | Verified exact |
| `0x00439070` | `$CRT_CPP_Initializer(458)` | 100.00% | Verified exact |
| `0x00439080` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00439090` | `$CRT_CPP_Initializer(460)` | 100.00% | Verified exact |
| `0x004390a0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x004390c0` | `$CRT_CPP_Initializer(462)` | 100.00% | Verified exact |
| `0x004390d0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x004390f0` | `$CRT_CPP_Initializer(464)` | 100.00% | Verified exact |
| `0x00439100` | `$CRT_CPP_Initializer(465)` | 80.00% | Reviewed near match |
| `0x00439120` | `ConstructAwardDisplay` | 69.88% | Work in progress |
| `0x004391c0` | `CarDisplayModelDestroy` | 100.00% | Verified exact |
| `0x004391e0` | `InitializeAwardDisplay` | 95.38% | Work in progress |
| `0x00439250` | `RemoveAwardDisplay` | 91.89% | Work in progress |
| `0x00439290` | `UpdateAwardDisplay` | 70.27% | Work in progress |
| `0x004392d0` | `AwardDisplay::IsAwardEarned` | 39.60% | Work in progress |
| `0x00439380` | `$CRT_CPP_Initializer(466)` | 100.00% | Verified exact |
| `0x00439390` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004393a0` | `$CRT_CPP_Initializer(468)` | 100.00% | Verified exact |
| `0x004393b0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x004393d0` | `$CRT_CPP_Initializer(470)` | 100.00% | Verified exact |
| `0x004393e0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00439400` | `$CRT_CPP_Initializer(472)` | 100.00% | Verified exact |
| `0x00439410` | `Static initializer for g_bonusVortexBlueFunnel` | 100.00% | Verified exact |
| `0x00439430` | `$CRT_CPP_Initializer(474)` | 100.00% | Verified exact |
| `0x00439440` | `Static initializer for g_bonusVortexGreenFunnel` | 100.00% | Verified exact |
| `0x00439460` | `$CRT_CPP_Initializer(476)` | 100.00% | Verified exact |
| `0x00439470` | `Static initializer for g_bonusVortexRedFunnel` | 100.00% | Verified exact |
| `0x00439490` | `$CRT_CPP_Initializer(478)` | 100.00% | Verified exact |
| `0x004394a0` | `Static initializer for g_bonusVortexYellowWhisp` | 100.00% | Verified exact |
| `0x004394c0` | `$CRT_CPP_Initializer(480)` | 100.00% | Verified exact |
| `0x004394d0` | `Static initializer for g_bonusVortexMagentaWhisp` | 100.00% | Verified exact |
| `0x004394f0` | `$CRT_CPP_Initializer(482)` | 100.00% | Verified exact |
| `0x00439500` | `Static initializer for g_bonusVortexCyanWhisp` | 100.00% | Verified exact |
| `0x00439520` | `$CRT_CPP_Initializer(484)` | 100.00% | Verified exact |
| `0x00439530` | `Static initializer for g_bonusVortexPointStep` | 100.00% | Verified exact |
| `0x00439550` | `$CRT_CPP_Initializer(486)` | 100.00% | Verified exact |
| `0x00439560` | `Static initializer for g_bonusVortexFactoryRegistration` | 100.00% | Verified exact |
| `0x004395b0` | `ConstructBonusVortexObject` | 18.92% | Work in progress |
| `0x00439680` | `InitializeBonusVortex` | 37.05% | Work in progress |
| `0x004399d0` | `RemoveBonusVortex` | 100.00% | Verified exact |
| `0x00439b50` | `SetSecondaryObjectEnabled` | 62.07% | Work in progress |
| `0x0043a0d0` | `$CRT_CPP_Initializer(488)` | 100.00% | Verified exact |
| `0x0043a0e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0043a0f0` | `$CRT_CPP_Initializer(490)` | 100.00% | Verified exact |
| `0x0043a100` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0043a110` | `$CRT_CPP_Initializer(492)` | 100.00% | Verified exact |
| `0x0043a120` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0043a140` | `$CRT_CPP_Initializer(494)` | 100.00% | Verified exact |
| `0x0043a150` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0043a170` | `$CRT_CPP_Initializer(496)` | 100.00% | Verified exact |
| `0x0043a180` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0043a1a0` | `$CRT_CPP_Initializer(498)` | 100.00% | Verified exact |
| `0x0043a1b0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0043a1d0` | `$CRT_CPP_Initializer(500)` | 100.00% | Verified exact |
| `0x0043a1e0` | `$CRT_CPP_Initializer(501)` | 80.00% | Reviewed near match |
| `0x0043a2b0` | `InitializeFoyerStartPosition` | 80.00% | Work in progress |
| `0x0043a2d0` | `RemoveFoyerStartPosition` | 80.00% | Work in progress |
| `0x0043a2f0` | `FoyerManager::FoyerManager` | 35.56% | Work in progress |
| `0x0043a390` | `FoyerManagerDestroy` | 72.00% | Work in progress |
| `0x0043a3c0` | `FoyerManagerInitialize` | 100.00% | Work in progress |
| `0x0043a3d0` | `StartFoyerManager` | 63.64% | Work in progress |
| `0x0043a410` | `FUN_0043a410` | 100.00% | Verified exact |
| `0x0043a420` | `FUN_0043a420` | 100.00% | Verified exact |
| `0x0043a440` | `AddFoyerSceneObject` | 100.00% | Work in progress |
| `0x0043a460` | `RemoveFoyerSceneObject` | 100.00% | Work in progress |
| `0x0043a480` | `FoyerManagerUpdateObject` | 14.98% | Work in progress |
| `0x0043aa60` | `ExitFoyerScene` | 90.00% | Work in progress |
| `0x0043aab0` | `QuitFoyerManager` | 0.00% | Work in progress |
| `0x0043aac0` | `ApplyFoyerSceneOverlay` | 100.00% | Verified exact |
| `0x0043aaf0` | `ApplyFoyerSceneSelection` | 80.95% | Work in progress |
| `0x0043ab40` | `GoToFoyerBonusGame` | 80.00% | Work in progress |
| `0x0043ab70` | `StartFoyerSceneSelectionTransition` | 31.58% | Work in progress |
| `0x0043aba0` | `SetFoyerSceneTransition` | 40.58% | Work in progress |
| `0x0043abf0` | `GetCharacterRaceLookTarget` | 100.00% | Verified exact |
| `0x0043ac30` | `ResetFoyerInputMode` | 36.70% | Work in progress |
| `0x0043ad60` | `PreloadOtherFoyerSceneResources` | 21.54% | Work in progress |
| `0x0043ae20` | `ReleaseOtherFoyerSceneResources` | 56.60% | Work in progress |
| `0x0043aec0` | `FoyerManagerGetJumpPointScriptFileName` | 64.66% | Work in progress |
| `0x0043afb0` | `NotifyFoyerStorySceneStarted` | 85.11% | Work in progress |
| `0x0043b000` | `RedirectFoyerSceneMode` | 80.00% | Work in progress |
| `0x0043b070` | `FoyerManagerSetBossGate` | 34.34% | Work in progress |
| `0x0043b1d0` | `InitializeFoyerUnplacedPosition` | 100.00% | Verified exact |
| `0x0043b1f0` | `FoyerManagerSetChallengePositions` | 32.45% | Work in progress |
| `0x0043b370` | `$CRT_CPP_Initializer(504)` | 100.00% | Verified exact |
| `0x0043b380` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0043b390` | `$CRT_CPP_Initializer(506)` | 100.00% | Verified exact |
| `0x0043b3a0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0043b3c0` | `$CRT_CPP_Initializer(508)` | 100.00% | Verified exact |
| `0x0043b3d0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0043b3f0` | `$CRT_CPP_Initializer(510)` | 100.00% | Verified exact |
| `0x0043b400` | `Static initializer for g_goldenBrickFadeRate` | 100.00% | Verified exact |
| `0x0043b420` | `$CRT_CPP_Initializer(512)` | 100.00% | Verified exact |
| `0x0043b430` | `Static initializer for g_goldenBrickShardTilt` | 100.00% | Verified exact |
| `0x0043b450` | `$CRT_CPP_Initializer(514)` | 100.00% | Verified exact |
| `0x0043b460` | `Static initializer for g_goldenBrickBobRate` | 100.00% | Verified exact |
| `0x0043b480` | `$CRT_CPP_Initializer(516)` | 100.00% | Verified exact |
| `0x0043b490` | `Static initializer for g_goldenBrickFactoryRegistration` | 100.00% | Verified exact |
| `0x0043b4e0` | `ConstructGoldenBrickObject` | 83.33% | Work in progress |
| `0x0043b860` | `FUN_0043b860` | 100.00% | Verified exact |
| `0x0043b8a0` | `DestroyGameObjectModelBinding` | 100.00% | Verified exact |
| `0x0043b8c0` | `RemoveGoldenBrick` | 96.55% | Work in progress |
| `0x0043b980` | `UpdateGoldenBrick` | 33.77% | Work in progress |
| `0x0043bcb0` | `GetFoyerSceneRandomUnit` | 31.58% | Work in progress |
| `0x0043bee0` | `RenderGoldenBrickDust` | 32.20% | Work in progress |
| `0x0043c060` | `DrawGoldenBrickShard` | 42.70% | Work in progress |
| `0x0043c140` | `SetSecondaryBonusObjectState` | 100.00% | Verified exact |
| `0x0043c190` | `RestoreSecondaryBonusObject` | 100.00% | Verified exact |
| `0x0043c1a0` | `MakeGoldenBrickRotation` | 35.48% | Work in progress |
| `0x0043c230` | `$CRT_CPP_Initializer(518)` | 100.00% | Verified exact |
| `0x0043c240` | `$CRT_CPP_Initializer(519)` | 75.00% | Reviewed near match |
| `0x0043c250` | `$CRT_CPP_Initializer(520)` | 100.00% | Verified exact |
| `0x0043c260` | `$CRT_CPP_Initializer(521)` | 80.00% | Reviewed near match |
| `0x0043c2f0` | `InitializeFoyerHotSpot` | 64.00% | Work in progress |
| `0x0043c310` | `RemoveFoyerHotSpot` | 80.00% | Work in progress |
| `0x0043c330` | `CheckFoyerHotSpotActivation` | 60.32% | Work in progress |
| `0x0043c3a0` | `$CRT_CPP_Initializer(522)` | 100.00% | Verified exact |
| `0x0043c3b0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0043c3e0` | `$CRT_CPP_Initializer(526)` | 100.00% | Verified exact |
| `0x0043c3f0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0043c410` | `$CRT_CPP_Initializer(528)` | 100.00% | Verified exact |
| `0x0043c420` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0043c450` | `InitializeMiniFigTemplate` | 100.00% | Verified exact |
| `0x0043c470` | `ConstructMiniFig` | 77.22% | Work in progress |
| `0x0043c580` | `$CRT_CPP_Initializer(532)` | 100.00% | Verified exact |
| `0x0043c590` | `Static initializer for g_miniFigFactoryRegistration` | 100.00% | Verified exact |
| `0x0043c5b0` | `$CRT_CPP_Initializer(534)` | 100.00% | Verified exact |
| `0x0043c5c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0043c5d0` | `$CRT_CPP_Initializer(536)` | 100.00% | Verified exact |
| `0x0043c5e0` | `Static initializer for g_flareFactoryRegistration` | 100.00% | Verified exact |
| `0x0043c6e0` | `RemoveFlare` | 100.00% | Verified exact |
| `0x0043c720` | `$CRT_CPP_Initializer(538)` | 100.00% | Verified exact |
| `0x0043c730` | `Static initializer for g_flareCircleFactoryRegistration` | 100.00% | Verified exact |
| `0x0043c7a0` | `InitializeFlareCircle` | 68.54% | Work in progress |
| `0x0043c8d0` | `RemoveFlareCircle` | 100.00% | Verified exact |
| `0x0043c930` | `$CRT_CPP_Initializer(540)` | 100.00% | Verified exact |
| `0x0043c940` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0043c950` | `$CRT_CPP_Initializer(542)` | 100.00% | Verified exact |
| `0x0043c960` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0043c970` | `$CRT_CPP_Initializer(544)` | 100.00% | Verified exact |
| `0x0043c980` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0043c9a0` | `$CRT_CPP_Initializer(546)` | 100.00% | Verified exact |
| `0x0043c9b0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0043c9d0` | `CollisionSfxManager::CollisionSfxManager` | 100.00% | Verified exact |
| `0x0043cc80` | `CollisionSfxManager::Remove` | 100.00% | Verified exact |
| `0x0043ccc0` | `CollisionSfxManager::PlayImpact` | 74.42% | Work in progress |
| `0x0043cd30` | `CollisionSfxManager::GetImpactVolume` | 100.00% | Verified exact |
| `0x0043cd60` | `$CRT_CPP_Initializer(548)` | 100.00% | Verified exact |
| `0x0043cd70` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0043cd80` | `$CRT_CPP_Initializer(550)` | 100.00% | Verified exact |
| `0x0043cd90` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0043cda0` | `$CRT_CPP_Initializer(552)` | 100.00% | Verified exact |
| `0x0043cdb0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0043cdd0` | `$CRT_CPP_Initializer(554)` | 100.00% | Verified exact |
| `0x0043cde0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0043ce00` | `ReverbVolumeView::ConstructReverbAreaObject` | 93.94% | Work in progress |
| `0x0043ce60` | `DestroyReverbArea` | 61.54% | Work in progress |
| `0x0043cea0` | `$CRT_CPP_Initializer(556)` | 100.00% | Verified exact |
| `0x0043ceb0` | `Static initializer for g_reverbAreaFactoryRegistration` | 100.00% | Verified exact |
| `0x0043ced0` | `ConstructReverbArea` | 59.46% | Work in progress |
| `0x0043cf10` | `$CRT_CPP_Initializer(558)` | 100.00% | Verified exact |
| `0x0043cf20` | `Static initializer for g_reverbGatewayFactoryRegistration` | 100.00% | Verified exact |
| `0x0043cf40` | `ConstructReverbGateway` | 43.81% | Work in progress |
| `0x0043d1d0` | `Vector3::Scale` | 100.00% | Verified exact |
| `0x0043d200` | `Vector3::Add` | 100.00% | Verified exact |
| `0x0043d230` | `Vector3::Subtract` | 100.00% | Verified exact |
| `0x0043d290` | `DestroyReverbGateway` | 61.54% | Work in progress |
| `0x0043d2d0` | `ReverbBoundaryPlane::IntersectSegment` | 33.00% | Work in progress |
| `0x0043d5d0` | `ReverbBoundaryPlane::ContainsPoint` | 36.67% | Work in progress |
| `0x0043d660` | `ReverbVolumeView::ContainsPoint` | 71.43% | Work in progress |
| `0x0043d6c0` | `ReverbVolumeView::IntersectSegment` | 100.00% | Verified exact |
| `0x0043d720` | `ConstructReverbManager` | 88.89% | Work in progress |
| `0x0043d750` | `ReverbManager::Reset` | 95.00% | Reviewed near match |
| `0x0043d7b0` | `ReverbManager::Configure` | 96.00% | Work in progress |
| `0x0043d830` | `ReverbManager::CameraHasNoVolume` | 100.00% | Verified exact |
| `0x0043d870` | `ReverbManager::HasCameraMoved` | 80.70% | Work in progress |
| `0x0043d8d0` | `ReverbManager::Update` | 33.03% | Work in progress |
| `0x0043dad0` | `ReverbManager::SelectCameraVolume` | 70.18% | Work in progress |
| `0x0043db30` | `ReverbManager::ResetCameraVolume` | 77.42% | Work in progress |
| `0x0043dba0` | `ReverbManager::DisableOutput` | 100.00% | Verified exact |
| `0x0043dbc0` | `ReverbManager::RestoreOutput` | 100.00% | Verified exact |
| `0x0043dbf0` | `ReverbManager::RecomputeCameraVolume` | 100.00% | Verified exact |
| `0x0043dc30` | `MarkReverbStateDirty` | 100.00% | Verified exact |
| `0x0043dc40` | `ReverbManager::FindVolume` | 89.47% | Work in progress |
| `0x0043dcd0` | `GetConfiguredAudioServiceMode` | 100.00% | Verified exact |
| `0x0043dcf0` | `$CRT_CPP_Initializer(560)` | 100.00% | Verified exact |
| `0x0043dd00` | `Static initializer for g_reverbInitFactoryRegistration` | 100.00% | Verified exact |
| `0x0043dd20` | `ConstructReverbInit` | 77.27% | Work in progress |
| `0x0043dd60` | `InitializeReverbSettingsObject` | 100.00% | Verified exact |
| `0x0043dda0` | `RemoveReverbSettingsObject` | 100.00% | Verified exact |
| `0x0043ddd0` | `$CRT_CPP_Initializer(562)` | 100.00% | Verified exact |
| `0x0043dde0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0043ddf0` | `$CRT_CPP_Initializer(564)` | 100.00% | Verified exact |
| `0x0043de00` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0043de10` | `$CRT_CPP_Initializer(566)` | 100.00% | Verified exact |
| `0x0043de20` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0043de40` | `$CRT_CPP_Initializer(568)` | 100.00% | Verified exact |
| `0x0043de50` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0043de70` | `$CRT_CPP_Initializer(570)` | 100.00% | Verified exact |
| `0x0043de80` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0043dea0` | `$CRT_CPP_Initializer(572)` | 100.00% | Verified exact |
| `0x0043deb0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0043ded0` | `$CRT_CPP_Initializer(574)` | 100.00% | Verified exact |
| `0x0043dee0` | `Static initializer for g_bergRacerBodyTemplate` | 100.00% | Verified exact |
| `0x0043e0c0` | `ConstructBergWalkerBody` | 35.71% | Work in progress |
| `0x0043e0e0` | `ConstructLegoBergRacer` | 100.00% | Verified exact |
| `0x0043e330` | `RemoveLegoBergRacer` | 84.44% | Work in progress |
| `0x0043e370` | `UpdateLegoBergRacer` | 69.50% | Work in progress |
| `0x0043e480` | `SetLegoBergRacerAction` | 0.00% | Work in progress |
| `0x0043e500` | `FUN_0043e500` | 100.00% | Verified exact |
| `0x0043e510` | `UpdateLegoBergRacerStanding` | 56.25% | Work in progress |
| `0x0043e5b0` | `FUN_0043e5b0` | 100.00% | Verified exact |
| `0x0043e5c0` | `UpdateLegoBergRacerWalking` | 66.31% | Work in progress |
| `0x0043e770` | `LegoBergRacerSetupFootsteps` | 33.77% | Work in progress |
| `0x0043e980` | `ReleaseLegoBergRacerSounds` | 75.00% | Work in progress |
| `0x0043e9e0` | `ApplyCharacterBodyLifecycleForces` | 50.00% | Work in progress |
| `0x0043e9f0` | `$CRT_CPP_Initializer(576)` | 100.00% | Verified exact |
| `0x0043ea00` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0043ea10` | `$CRT_CPP_Initializer(578)` | 100.00% | Verified exact |
| `0x0043ea20` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0043ea30` | `$CRT_CPP_Initializer(580)` | 100.00% | Verified exact |
| `0x0043ea40` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0043ea60` | `$CRT_CPP_Initializer(582)` | 100.00% | Verified exact |
| `0x0043ea70` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0043ea90` | `$CRT_CPP_Initializer(584)` | 100.00% | Verified exact |
| `0x0043eaa0` | `Static initializer for g_looseBricks` | 100.00% | Verified exact |
| `0x0043eab0` | `LooseBrickRing::LooseBrickRing` | 100.00% | Verified exact |
| `0x0043eac0` | `LooseBrickRing::Reset` | 100.00% | Verified exact |
| `0x0043eae0` | `LooseBrickRing::Add` | 100.00% | Verified exact |
| `0x0043eb10` | `LooseBrickRing::Remove` | 78.79% | Work in progress |
| `0x0043eb40` | `CarBrickManager::CarBrickManager` | 100.00% | Verified exact |
| `0x0043f1c0` | `KeepVector3Minimum` | 85.71% | Work in progress |
| `0x0043f200` | `KeepVector3Maximum` | 85.71% | Work in progress |
| `0x0043f430` | `CarBrickManagerUpdateObject` | 55.07% | Work in progress |
| `0x0043f4a0` | `CarBrickManager::DetachAllBricks` | 76.00% | Work in progress |
| `0x0043f4e0` | `CarBrickManager::DetachFirstBrick` | 100.00% | Verified exact |
| `0x0043f520` | `CarBrickManager::ReattachLastBrick` | 100.00% | Verified exact |
| `0x0043f560` | `CarBrickManager::DetachBrick` | 49.45% | Work in progress |
| `0x0043f710` | `CarBrickManager::AttachBrick` | 63.16% | Work in progress |
| `0x0043f870` | `CarBrick::CarBrick` | 58.82% | Work in progress |
| `0x0043f8d0` | `CharacterVisualHeadInstance::CharacterVisualHeadInstance` | 44.44% | Work in progress |
| `0x0043f920` | `InitializeCarBrick` | 77.27% | Work in progress |
| `0x0043f970` | `RemoveCarBrick` | 100.00% | Verified exact |
| `0x0043ff70` | `GameObjectModelBinding::RefreshCharacterVisualModelFlags` | 100.00% | Verified exact |
| `0x0043ffc0` | `ApplyCarBrickForces` | 100.00% | Verified exact |
| `0x0043ffe0` | `CarBrick::ClearPendingMotion` | 0.00% | Work in progress |
| `0x00440060` | `FUN_00440060` | 100.00% | Verified exact |
| `0x00440070` | `CarBrick::GetOrientation` | 0.00% | Work in progress |
| `0x004401e0` | `MoveCarBrick` | 30.63% | Work in progress |
| `0x004403a0` | `Vector3::GetCharacterCollisionSpeed` | 20.00% | Work in progress |
| `0x004403d0` | `ReorderCharacterCollisionColor` | 100.00% | Verified exact |
| `0x004403f0` | `EmitCharacterCollisionDust` | 66.39% | Work in progress |
| `0x004405d0` | `RegisterCarBrickTextures` | 100.00% | Verified exact |
| `0x00440610` | `$CRT_CPP_Initializer(586)` | 100.00% | Verified exact |
| `0x00440620` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00440630` | `$CRT_CPP_Initializer(588)` | 100.00% | Verified exact |
| `0x00440640` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00440650` | `$CRT_CPP_Initializer(590)` | 100.00% | Verified exact |
| `0x00440660` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00440680` | `$CRT_CPP_Initializer(592)` | 100.00% | Verified exact |
| `0x00440690` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x004406b0` | `$CRT_CPP_Initializer(594)` | 100.00% | Verified exact |
| `0x004406c0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x004406e0` | `$CRT_CPP_Initializer(596)` | 100.00% | Verified exact |
| `0x004406f0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00440720` | `InitializeCarDisplayModelPaths` | 67.44% | Work in progress |
| `0x00440800` | `$CRT_CPP_Initializer(600)` | 100.00% | Verified exact |
| `0x00440810` | `Static initializer for g_legoCarFactoryRegistration` | 100.00% | Verified exact |
| `0x004408a0` | `LegoCar::LegoCar` | 83.33% | Work in progress |
| `0x00440960` | `DestroyLegoCar` | 100.00% | Verified exact |
| `0x00440980` | `LegoCar::~LegoCar` | 0.00% | Work in progress |
| `0x004425a0` | `RemoveLegoCar` | 95.56% | Work in progress |
| `0x00443360` | `LegoCar::CreateALegoCar` | 75.34% | Work in progress |
| `0x00443790` | `LegoCar::ApplyForwardImpulse` | 38.81% | Work in progress |
| `0x00443830` | `LegoCar::GetRearWheelsCentre` | 61.97% | Work in progress |
| `0x004438b0` | `LegoCar::GetRearWheelsLocalCentre` | 97.37% | Work in progress |
| `0x00443930` | `LegoCar::AddRearAxleOffset` | 79.31% | Work in progress |
| `0x004439f0` | `ProcessLegoCarMessage` | 29.01% | Work in progress |
| `0x00443cd0` | `LegoCar::UpdateGroundContact` | 43.27% | Work in progress |
| `0x00444280` | `LegoCar::UpdateMaxWheelSpin` | 83.12% | Work in progress |
| `0x00444310` | `LegoCar::UpdateMaxRearSlip` | 100.00% | Verified exact |
| `0x00444370` | `LegoCar::DisableCollisions` | 81.25% | Work in progress |
| `0x00444440` | `LegoCar::EnableCollisions` | 87.29% | Work in progress |
| `0x00444530` | `LegoCar::DamageChassis` | 100.00% | Verified exact |
| `0x00444580` | `LegoCar::AddHealth` | 100.00% | Verified exact |
| `0x004445a0` | `LegoCar::RestoreAllBricks` | 100.00% | Verified exact |
| `0x004445e0` | `LegoCar::StartPitHum` | 72.00% | Work in progress |
| `0x00444650` | `LegoCar::Repair` | 92.78% | Work in progress |
| `0x004447d0` | `FUN_004447d0` | 100.00% | Verified exact |
| `0x004447e0` | `FUN_004447e0` | 100.00% | Verified exact |
| `0x004447f0` | `LegoCar::Damage` | 84.66% | Work in progress |
| `0x00444960` | `LegoCar::RepairChassisDamage` | 100.00% | Verified exact |
| `0x004449a0` | `ClearLegoCarMotion` | 75.00% | Work in progress |
| `0x00444d70` | `LegoCar::GetGripScale` | 86.67% | Work in progress |
| `0x00444db0` | `LegoCar::UpdateEngineSounds` | 73.52% | Work in progress |
| `0x00445160` | `LegoCar::StopSounds` | 100.00% | Verified exact |
| `0x004451b0` | `CarShellManager::CarShellManager` | 100.00% | Verified exact |
| `0x004451e0` | `CarShellManager::~CarShellManager` | 100.00% | Verified exact |
| `0x00445210` | `CarShellManager::CheckInitialised` | 100.00% | Verified exact |
| `0x00445240` | `CarShellManager::CreateBrickProxies` | 35.20% | Work in progress |
| `0x004452e0` | `CarShellManager::FreeBrickProxies` | 100.00% | Verified exact |
| `0x004452f0` | `CarShellManager::Initialise` | 43.24% | Work in progress |
| `0x004453f0` | `CarShellManager::ShutDown` | 100.00% | Verified exact |
| `0x00445450` | `CarShellManager::RemoveBrick` | 59.02% | Work in progress |
| `0x004454b0` | `CarShellManager::AddBrick` | 73.91% | Work in progress |
| `0x00445560` | `CarShellManager::UpdateRadius` | 6.74% | Work in progress |
| `0x00445640` | `LegoCar::UpdateEffects` | 74.34% | Work in progress |
| `0x00445a80` | `LegoCar::RegisterTrackTextures` | 59.57% | Work in progress |
| `0x00445bd0` | `$CRT_CPP_Initializer(602)` | 100.00% | Verified exact |
| `0x00445be0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00445bf0` | `$CRT_CPP_Initializer(604)` | 100.00% | Verified exact |
| `0x00445c00` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00445c10` | `$CRT_CPP_Initializer(606)` | 100.00% | Verified exact |
| `0x00445c20` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00445c40` | `$CRT_CPP_Initializer(608)` | 100.00% | Verified exact |
| `0x00445c50` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00445c70` | `$CRT_CPP_Initializer(610)` | 100.00% | Verified exact |
| `0x00445c80` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00445ca0` | `$CRT_CPP_Initializer(612)` | 100.00% | Verified exact |
| `0x00445cb0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00445ce0` | `InitializeDefaultSizeFoyerTemplate` | 25.50% | Work in progress |
| `0x00445ec0` | `ConstructMechWalkerBody` | 35.71% | Work in progress |
| `0x00445ee0` | `GetCharacterVisualBodyObjectSize` | 100.00% | Verified exact |
| `0x00445ef0` | `LegoMechRacer::ConstructLegoMechRacer` | 100.00% | Verified exact |
| `0x00446180` | `RemoveLegoMechRacer` | 88.89% | Work in progress |
| `0x004461e0` | `UpdateLegoMechRacer` | 75.94% | Work in progress |
| `0x00446380` | `SetLegoMechRacerAction` | 19.35% | Work in progress |
| `0x00446410` | `FUN_00446410` | 100.00% | Verified exact |
| `0x00446420` | `UpdateLegoMechRacerStanding` | 56.25% | Work in progress |
| `0x004464c0` | `LegoMechRacerInitModeRunning` | 100.00% | Verified exact |
| `0x004464d0` | `UpdateLegoMechRacerWalking` | 68.89% | Work in progress |
| `0x00446620` | `LegoMechRacer::SetAction8` | 100.00% | Verified exact |
| `0x00446790` | `LoadLegoMechRacerSounds` | 11.90% | Work in progress |
| `0x00447120` | `ReleaseLegoMechRacerSounds` | 34.04% | Work in progress |
| `0x00447190` | `$CRT_CPP_Initializer(616)` | 100.00% | Verified exact |
| `0x004471a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004471b0` | `$CRT_CPP_Initializer(618)` | 100.00% | Verified exact |
| `0x004471c0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x004471d0` | `$CRT_CPP_Initializer(620)` | 100.00% | Verified exact |
| `0x004471e0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00447200` | `$CRT_CPP_Initializer(622)` | 100.00% | Verified exact |
| `0x00447210` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00447230` | `$CRT_CPP_Initializer(624)` | 100.00% | Verified exact |
| `0x00447240` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00447260` | `$CRT_CPP_Initializer(626)` | 100.00% | Verified exact |
| `0x00447270` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x004472c0` | `LegoNormalRacer::ConstructLegoNormalRacer` | 100.00% | Verified exact |
| `0x004474d0` | `RemoveLegoNormalRacer` | 100.00% | Verified exact |
| `0x00447930` | `EjectNormalRacerFromCar` | 100.00% | Verified exact |
| `0x00447990` | `SetFoyerControllerRunMenu` | 58.18% | Work in progress |
| `0x00447a00` | `SetFoyerControllerMenuLoop` | 58.82% | Work in progress |
| `0x00447a40` | `SetLegoNormalRacerPosition` | 35.71% | Work in progress |
| `0x00447ac0` | `SetLegoNormalRacerOrientation` | 73.02% | Work in progress |
| `0x00447b90` | `RepairLegoNormalRacer` | 100.00% | Verified exact |
| `0x00447c50` | `LegoNormalRacerStartWheelie` | 100.00% | Verified exact |
| `0x00447c60` | `AddNormalRacerLeanTime` | 100.00% | Verified exact |
| `0x00447c80` | `UpdateNormalRacerLean` | 59.91% | Work in progress |
| `0x00448330` | `SetRacerWeaponDelay` | 100.00% | Verified exact |
| `0x004483b0` | `$CRT_CPP_Initializer(630)` | 100.00% | Verified exact |
| `0x004483c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004483d0` | `$CRT_CPP_Initializer(632)` | 100.00% | Verified exact |
| `0x004483e0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00448400` | `$CRT_CPP_Initializer(634)` | 100.00% | Verified exact |
| `0x00448410` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00448430` | `$CRT_CPP_Initializer(636)` | 100.00% | Verified exact |
| `0x00448440` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00448450` | `$CRT_CPP_Initializer(638)` | 100.00% | Verified exact |
| `0x00448460` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00448480` | `$CRT_CPP_Initializer(640)` | 100.00% | Verified exact |
| `0x00448490` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x004484b0` | `LegoRacer::LegoRacer` | 44.76% | Work in progress |
| `0x00448750` | `RacerControlData::SetAxis` | 100.00% | Verified exact |
| `0x004487b0` | `LegoRacerCreateARacer` | 94.51% | Work in progress |
| `0x00448980` | `LegoRacer::Initialize` | 70.96% | Work in progress |
| `0x00448f40` | `LegoRacer::Remove` | 100.00% | Verified exact |
| `0x00448fc0` | `LegoRacer::Update` | 64.60% | Work in progress |
| `0x00449640` | `SetNetworkRacerState` | 100.00% | Verified exact |
| `0x004496a0` | `ApplyFoyerSceneStateMode` | 39.02% | Work in progress |
| `0x004496d0` | `ApplyFoyerControllerSceneAction` | 95.24% | Work in progress |
| `0x00449730` | `NotifyRacerStartSequence` | 100.00% | Verified exact |
| `0x00449750` | `LegoRacerProcessNormalRacerCamera` | 41.18% | Work in progress |
| `0x0044a160` | `LegoRacer::AddPower` | 100.00% | Verified exact |
| `0x0044a1b0` | `LegoRacer::UpdatePower` | 83.72% | Work in progress |
| `0x0044a4c0` | `SuspendFoyerControllerAction` | 100.00% | Verified exact |
| `0x0044a4e0` | `RestoreFoyerControllerActionState` | 100.00% | Verified exact |
| `0x0044a4f0` | `LegoRacer::GetCharacterControllerInput` | 34.78% | Work in progress |
| `0x0044a520` | `SelectPauseTargetData` | 72.73% | Work in progress |
| `0x0044a550` | `SetFoyerControllerActive` | 22.22% | Work in progress |
| `0x0044a590` | `RacerGhost::RacerGhost` | 100.00% | Verified exact |
| `0x0044a5c0` | `RacerGhost::Reset` | 100.00% | Verified exact |
| `0x0044a5f0` | `RacerGhost::Replay` | 87.31% | Work in progress |
| `0x0044a710` | `RacerGhost::Record` | 49.38% | Work in progress |
| `0x0044a780` | `RacerGhost::FinishLap` | 50.39% | Work in progress |
| `0x0044a870` | `GetControllerTaskTypeForTarget` | 84.30% | Work in progress |
| `0x0044a920` | `LegoRacer::LoadSounds` | 63.80% | Work in progress |
| `0x0044ab90` | `LegoRacer::ReleaseSounds` | 100.00% | Verified exact |
| `0x0044abd0` | `LegoRacer::PlaySoundEffect` | 90.57% | Work in progress |
| `0x0044ace0` | `LegoRacer::SetOverlay` | 100.00% | Verified exact |
| `0x0044ad00` | `LegoRacer::SetOverlayMaterial` | 100.00% | Verified exact |
| `0x0044ad10` | `LegoRacer::ClearOverlay` | 100.00% | Verified exact |
| `0x0044ad30` | `LegoRacer::ClearOverlayMaterial` | 100.00% | Verified exact |
| `0x0044ad40` | `LegoRacer::LoadShield` | 3.51% | Work in progress |
| `0x0044ae80` | `LegoRacer::ReleaseShield` | 100.00% | Verified exact |
| `0x0044aec0` | `LegoRacer::UpdateShield` | 100.00% | Verified exact |
| `0x0044afb0` | `LegoRacer::ActivateShield` | 70.33% | Work in progress |
| `0x0044b060` | `LegoRacer::CanUseShield` | 100.00% | Verified exact |
| `0x0044b0a0` | `LegoRacer::IsWeapon7Active` | 83.87% | Work in progress |
| `0x0044b0d0` | `$CRT_CPP_Initializer(642)` | 100.00% | Verified exact |
| `0x0044b0e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0044b0f0` | `$CRT_CPP_Initializer(644)` | 100.00% | Verified exact |
| `0x0044b100` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0044b110` | `$CRT_CPP_Initializer(646)` | 100.00% | Verified exact |
| `0x0044b120` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0044b140` | `$CRT_CPP_Initializer(648)` | 100.00% | Verified exact |
| `0x0044b150` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0044b170` | `ConstructLegoTerrain` | 17.39% | Work in progress |
| `0x0044b190` | `DestroyLegoTerrain` | 100.00% | Verified exact |
| `0x0044b1b0` | `InitializeLegoTerrain` | 100.00% | Verified exact |
| `0x0044b1f0` | `$CRT_CPP_Initializer(650)` | 100.00% | Verified exact |
| `0x0044b200` | `$CRT_CPP_Initializer(651)` | 100.00% | Verified exact |
| `0x0044b250` | `$CRT_CPP_Initializer(652)` | 100.00% | Verified exact |
| `0x0044b260` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0044b270` | `$CRT_CPP_Initializer(654)` | 100.00% | Verified exact |
| `0x0044b280` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0044b290` | `$CRT_CPP_Initializer(656)` | 100.00% | Verified exact |
| `0x0044b2a0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0044b2c0` | `$CRT_CPP_Initializer(658)` | 100.00% | Verified exact |
| `0x0044b2d0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0044b2f0` | `CarWheel::CarWheel` | 94.44% | Work in progress |
| `0x0044b360` | `DestroyWheel` | 20.00% | Work in progress |
| `0x0044b3b0` | `DeleteConstraint` | 78.26% | Work in progress |
| `0x0044b3d0` | `MoveCarWheel` | 46.35% | Work in progress |
| `0x0044bda0` | `CarWheelColor::CarWheelColor` | 100.00% | Verified exact |
| `0x0044bdc0` | `InitializeCarWheel` | 100.00% | Verified exact |
| `0x0044c050` | `ApplyCarWheelForces` | 100.00% | Verified exact |
| `0x0044c2d0` | `CarWheelSkid::CarWheelSkid` | 100.00% | Verified exact |
| `0x0044c300` | `CarWheelSkid::GetSlipIntensity` | 100.00% | Verified exact |
| `0x0044c340` | `CarWheelSkid::UpdateSkidMark` | 28.72% | Work in progress |
| `0x0044c4b0` | `CarWheelSkid::EndSkidMark` | 100.00% | Verified exact |
| `0x0044c4d0` | `CarWheelSkid::EndIceCrack` | 100.00% | Verified exact |
| `0x0044c4f0` | `CarWheelSkid::UpdateIceCrack` | 47.34% | Work in progress |
| `0x0044c750` | `CarWheel::UpdateSpin` | 82.32% | Work in progress |
| `0x0044ca50` | `$CRT_CPP_Initializer(660)` | 100.00% | Verified exact |
| `0x0044ca60` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0044ca70` | `$CRT_CPP_Initializer(662)` | 100.00% | Verified exact |
| `0x0044ca80` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0044ca90` | `$CRT_CPP_Initializer(664)` | 100.00% | Verified exact |
| `0x0044caa0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0044cac0` | `$CRT_CPP_Initializer(666)` | 100.00% | Verified exact |
| `0x0044cad0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0044caf0` | `$CRT_CPP_Initializer(668)` | 100.00% | Verified exact |
| `0x0044cb00` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0044cb20` | `$CRT_CPP_Initializer(670)` | 100.00% | Verified exact |
| `0x0044cb30` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0044cb50` | `$CRT_CPP_Initializer(672)` | 100.00% | Verified exact |
| `0x0044cb60` | `Static initializer for g_rageRate` | 100.00% | Verified exact |
| `0x0044cb80` | `RacerRage::RacerRage` | 100.00% | Verified exact |
| `0x0044cb90` | `RacerRage::Reset` | 0.00% | Work in progress |
| `0x0044cbe0` | `RacerRage::Update` | 100.00% | Verified exact |
| `0x0044cc60` | `$CRT_CPP_Initializer(674)` | 100.00% | Verified exact |
| `0x0044cc70` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0044cc80` | `$CRT_CPP_Initializer(676)` | 100.00% | Verified exact |
| `0x0044cc90` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0044cca0` | `$CRT_CPP_Initializer(678)` | 100.00% | Verified exact |
| `0x0044ccb0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0044ccd0` | `$CRT_CPP_Initializer(680)` | 100.00% | Verified exact |
| `0x0044cce0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0044cd00` | `BodypartManagerInitialiseObject` | 12.25% | Work in progress |
| `0x0044d870` | `BodypartManager::GetHeadModelPath` | 52.00% | Work in progress |
| `0x0044d8c0` | `BodypartManager::GetTorsoTexture` | 100.00% | Verified exact |
| `0x0044d920` | `BodypartManager::GetLegTexture` | 100.00% | Verified exact |
| `0x0044d940` | `BodypartManager::GetFaceTexture` | 100.00% | Verified exact |
| `0x0044d970` | `BodypartManager::LoadCharacterVisualHeadModels` | 64.79% | Work in progress |
| `0x0044d9e0` | `BodypartManager::ReleaseCharacterVisualHeadModels` | 55.42% | Work in progress |
| `0x0044da70` | `BodypartManager::GetLoadedHeadModel` | 100.00% | Verified exact |
| `0x0044daa0` | `StripBodypartPathAndExtension` | 78.87% | Work in progress |
| `0x0044db00` | `BodypartManager::FindHeadModel` | 100.00% | Verified exact |
| `0x0044dcf0` | `BodypartManager::GetTorsoID` | 100.00% | Verified exact |
| `0x0044dec0` | `BodypartManager::FindLegTexture` | 100.00% | Verified exact |
| `0x0044df70` | `BodypartManager::FindNamedCharacterBodyparts` | 66.67% | Work in progress |
| `0x0044dfe0` | `BodypartManager::SetBodypartLegTextureLoaded` | 71.23% | Work in progress |
| `0x0044e060` | `BodypartManager::SetBodypartTorsoTextureLoaded` | 20.14% | Work in progress |
| `0x0044e190` | `SetBodypartFaceTextureLoaded` | 29.41% | Work in progress |
| `0x0044e210` | `BodypartManager::InitializeSecondaryCharacterResources` | 100.00% | Verified exact |
| `0x0044e290` | `BodypartManager::ReleaseSecondaryCharacterResources` | 100.00% | Verified exact |
| `0x0044e320` | `$CRT_CPP_Initializer(682)` | 100.00% | Verified exact |
| `0x0044e330` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0044e340` | `$CRT_CPP_Initializer(684)` | 100.00% | Verified exact |
| `0x0044e350` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0044e360` | `$CRT_CPP_Initializer(686)` | 100.00% | Verified exact |
| `0x0044e370` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0044e390` | `$CRT_CPP_Initializer(688)` | 100.00% | Verified exact |
| `0x0044e3a0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0044e3c0` | `$CRT_CPP_Initializer(690)` | 100.00% | Verified exact |
| `0x0044e3d0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0044e3f0` | `$CRT_CPP_Initializer(692)` | 100.00% | Verified exact |
| `0x0044e400` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0044e420` | `CharacterVisualTemplate::Initialize` | 61.90% | Work in progress |
| `0x0044e4b0` | `$CRT_CPP_Initializer(694)` | 100.00% | Verified exact |
| `0x0044e4c0` | `Static initializer for g_humanCharacterVisualBodyTemplate` | 100.00% | Verified exact |
| `0x0044e6a0` | `$CRT_CPP_Initializer(696)` | 100.00% | Verified exact |
| `0x0044e6b0` | `Static initializer for g_characterVisualHeadTemplate` | 100.00% | Verified exact |
| `0x0044e840` | `$CRT_CPP_Initializer(698)` | 100.00% | Verified exact |
| `0x0044e850` | `Static initializer for g_alienCharacterVisualBodyTemplate` | 100.00% | Verified exact |
| `0x0044ea30` | `$CRT_CPP_Initializer(700)` | 100.00% | Verified exact |
| `0x0044ea40` | `Static initializer for g_ramaCharacterVisualBodyTemplate` | 100.00% | Verified exact |
| `0x0044ec20` | `CharacterVisualBodyInstance::CharacterVisualBodyInstance` | 100.00% | Verified exact |
| `0x0044ec50` | `LegoMiniFigInitialiseObject` | 51.51% | Work in progress |
| `0x0044f0d0` | `LegoMiniFigShutDownObject` | 54.55% | Work in progress |
| `0x0044f250` | `UpdateCharacterVisual` | 40.27% | Work in progress |
| `0x0044f450` | `CharacterVisual::CharacterVisual` | 18.35% | Work in progress |
| `0x0044f530` | `LegoMiniFigGetObjectSize` | 100.00% | Verified exact |
| `0x0044f540` | `DestroyCharacterVisual` | 90.91% | Work in progress |
| `0x0044f570` | `CharacterVisual::SetHeadModel` | 96.77% | Work in progress |
| `0x0044f5d0` | `CharacterVisual::SetTorsoTexture` | 52.38% | Work in progress |
| `0x0044f610` | `CharacterVisual::SetLegTexture` | 100.00% | Verified exact |
| `0x0044f650` | `CharacterVisual::SetFaceVariant` | 52.38% | Work in progress |
| `0x0044f690` | `CharacterVisual::SetFaceGroup` | 100.00% | Verified exact |
| `0x0044f6e0` | `SetCharacterVisualMode` | 48.68% | Work in progress |
| `0x0044f7c0` | `CharacterVisual::SetCharacterVisualPosition` | 44.44% | Work in progress |
| `0x0044f820` | `CharacterVisual::SynchronizeCharacterBody` | 36.99% | Work in progress |
| `0x0044f920` | `CharacterVisual::SynchronizeHead` | 48.00% | Work in progress |
| `0x0044f960` | `CharacterVisual::ModeInitDriving` | 65.37% | Work in progress |
| `0x0044fac0` | `CharacterVisual::UpdateCharacterDrivingAnimation` | 76.80% | Work in progress |
| `0x0044fe60` | `StartCharacterCollisionLean` | 100.00% | Verified exact |
| `0x0044fec0` | `CharacterVisual::EnterCharacterIdleMode` | 74.89% | Work in progress |
| `0x00450070` | `CharacterVisual::UpdateCharacterIdleAnimation` | 67.68% | Work in progress |
| `0x00450300` | `CharacterVisual::StartCharacterIdleAnimation` | 48.74% | Work in progress |
| `0x004503e0` | `CharacterVisual::EnterCharacterSelectionMode` | 48.15% | Work in progress |
| `0x004504a0` | `CharacterVisual::UpdateCharacterSelectionAnimation` | 86.79% | Work in progress |
| `0x00450500` | `CharacterVisual::EnterCharacterRunningMode` | 35.71% | Work in progress |
| `0x00450720` | `CharacterVisual::UpdateCharacterRunningAnimation` | 55.47% | Work in progress |
| `0x00450c10` | `CharacterVisual::EnterHiddenMode` | 100.00% | Verified exact |
| `0x00450c30` | `CharacterVisual::EnterIdlePreviewMode` | 80.00% | Work in progress |
| `0x00450d10` | `CharacterVisual::UpdateCharacterHiddenAnimation` | 66.67% | Work in progress |
| `0x00450d60` | `CharacterVisual::UpdateLookTarget` | 45.11% | Work in progress |
| `0x00450e40` | `LegoMiniFigSpecialCameraControl` | 100.00% | Verified exact |
| `0x00450e70` | `CharacterVisual::SetupLegodudeFootsteps` | 19.30% | Work in progress |
| `0x00451210` | `CharacterVisual::ReleaseCharacterVisualAudioSources` | 88.37% | Work in progress |
| `0x00451250` | `CharacterVisual::SetPreviewFrame` | 100.00% | Verified exact |
| `0x00451270` | `CharacterVisual::SetAnimationState` | 100.00% | Verified exact |
| `0x00451280` | `CharacterVisual::ResetPreviewFrame` | 100.00% | Verified exact |
| `0x00451290` | `CharacterVisual::ResetAnimationState` | 100.00% | Verified exact |
| `0x004512a0` | `CharacterVisual::InitializeCharacterVisualResources` | 34.21% | Work in progress |
| `0x004513f0` | `CharacterVisual::ReleaseCharacterVisualResources` | 100.00% | Verified exact |
| `0x00451440` | `CharacterVisual::UpdateCharacterVisualPreviewAnimation` | 70.15% | Work in progress |
| `0x00451540` | `CharacterVisual::BeginCharacterShieldEffect` | 82.35% | Work in progress |
| `0x00451600` | `DestroyCarDisplayBaseTransform` | 100.00% | Verified exact |
| `0x00451640` | `HandleCharacterBodyImpact` | 31.45% | Work in progress |
| `0x00451800` | `UpdateCharacterBodyFeedback` | 68.70% | Work in progress |
| `0x004518d0` | `UpdateCharacterBodyMotion` | 46.15% | Work in progress |
| `0x00451960` | `ForwardCharacterBodyEvent` | 18.56% | Work in progress |
| `0x00451a80` | `UpdateCharacterBodyLifecycleMotion` | 50.00% | Work in progress |
| `0x00451a90` | `$CRT_CPP_Initializer(705)` | 100.00% | Verified exact |
| `0x00451aa0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00451ab0` | `$CRT_CPP_Initializer(707)` | 100.00% | Verified exact |
| `0x00451ac0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00451ad0` | `$CRT_CPP_Initializer(709)` | 100.00% | Verified exact |
| `0x00451ae0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00451b00` | `$CRT_CPP_Initializer(711)` | 100.00% | Verified exact |
| `0x00451b10` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00451b30` | `ThePits::Construct` | 74.29% | Work in progress |
| `0x00451b70` | `DestroyThePits` | 100.00% | Verified exact |
| `0x00451b90` | `ThePits::Destruct` | 100.00% | Verified exact |
| `0x00451bb0` | `InitializeThePits` | 78.26% | Work in progress |
| `0x00451be0` | `RemoveThePits` | 100.00% | Verified exact |
| `0x00451c30` | `$CRT_CPP_Initializer(713)` | 100.00% | Verified exact |
| `0x00451c40` | `Static initializer for g_thePitsFactoryRegistration` | 100.00% | Verified exact |
| `0x00451c60` | `ConstructThePits` | 85.71% | Work in progress |
| `0x00451cb0` | `$CRT_CPP_Initializer(715)` | 100.00% | Verified exact |
| `0x00451cc0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00451cd0` | `ConstructThrusterMobile` | 94.55% | Work in progress |
| `0x00451d40` | `DestroyThrusterMobile` | 100.00% | Verified exact |
| `0x00451d60` | `ThrusterMobile::Destruct` | 100.00% | Verified exact |
| `0x004520d0` | `RemoveThrusterMobile` | 29.17% | Work in progress |
| `0x00452110` | `ThrusterMobile::FindMarkerPosition` | 46.36% | Work in progress |
| `0x00452320` | `$CRT_CPP_Initializer(717)` | 100.00% | Verified exact |
| `0x00452330` | `Static initializer for g_thrusterMobileFactoryRegistration` | 100.00% | Verified exact |
| `0x00452360` | `$CRT_CPP_Initializer(719)` | 100.00% | Verified exact |
| `0x00452370` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00452380` | `$CRT_CPP_Initializer(721)` | 100.00% | Verified exact |
| `0x00452390` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x004523a0` | `$CRT_CPP_Initializer(723)` | 100.00% | Verified exact |
| `0x004523b0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x004523d0` | `$CRT_CPP_Initializer(725)` | 100.00% | Verified exact |
| `0x004523e0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00452400` | `$CRT_CPP_Initializer(727)` | 100.00% | Verified exact |
| `0x00452410` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00452430` | `$CRT_CPP_Initializer(729)` | 100.00% | Verified exact |
| `0x00452440` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00452460` | `CharacterWalker::CharacterWalker` | 100.00% | Verified exact |
| `0x004524c0` | `BindCharacterVisualBodyTemplate` | 10.99% | Work in progress |
| `0x004525b0` | `ApplyCharacterBodyMotion` | 27.26% | Work in progress |
| `0x00452a40` | `GameAnimatedObject::UpdateFacing` | 62.50% | Work in progress |
| `0x00452a80` | `TurnCharacterBody` | 21.74% | Work in progress |
| `0x00452b30` | `RegisterCharacterBodyContact` | 48.43% | Work in progress |
| `0x00452dd0` | `ApplyCharacterBodyForces` | 20.34% | Work in progress |
| `0x00452fc0` | `FinishCharacterBodyMotion` | 25.78% | Work in progress |
| `0x00453210` | `UpdateCharacterFootstepAudio` | 61.54% | Work in progress |
| `0x00453320` | `$CRT_CPP_Initializer(731)` | 100.00% | Verified exact |
| `0x00453330` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00453340` | `$CRT_CPP_Initializer(733)` | 100.00% | Verified exact |
| `0x00453350` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00453360` | `$CRT_CPP_Initializer(735)` | 100.00% | Verified exact |
| `0x00453370` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00453390` | `$CRT_CPP_Initializer(737)` | 100.00% | Verified exact |
| `0x004533a0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x004533c0` | `$CRT_CPP_Initializer(739)` | 100.00% | Verified exact |
| `0x004533d0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x004533f0` | `$CRT_CPP_Initializer(741)` | 100.00% | Verified exact |
| `0x00453400` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00453420` | `$CRT_CPP_Initializer(743)` | 100.00% | Verified exact |
| `0x00453430` | `$CRT_CPP_Initializer(744)` | 100.00% | Verified exact |
| `0x00453480` | `BergAIObject::BergAIObject` | 42.11% | Work in progress |
| `0x004534e0` | `GameObjectBaseDestroy` | 100.00% | Verified exact |
| `0x00453a60` | `BergAIObject::Steer` | 54.27% | Work in progress |
| `0x00454070` | `BergAIObject::ChooseTarget` | 44.93% | Work in progress |
| `0x004541f0` | `BergAIObject::SwerveAroundTarget` | 49.48% | Work in progress |
| `0x004544a0` | `BergAIObject::PassTarget` | 38.07% | Work in progress |
| `0x00454990` | `BergAIObject::CheckDirection` | 97.50% | Work in progress |
| `0x00454b00` | `BergAIObject::ThrowIcicles` | 100.00% | Verified exact |
| `0x00454be0` | `$CRT_CPP_Initializer(745)` | 100.00% | Verified exact |
| `0x00454bf0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00454c00` | `$CRT_CPP_Initializer(747)` | 100.00% | Verified exact |
| `0x00454c10` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00454c20` | `$CRT_CPP_Initializer(749)` | 100.00% | Verified exact |
| `0x00454c30` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00454c50` | `$CRT_CPP_Initializer(751)` | 100.00% | Verified exact |
| `0x00454c60` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00454c80` | `$CRT_CPP_Initializer(753)` | 100.00% | Verified exact |
| `0x00454c90` | `$CRT_CPP_Initializer(754)` | 100.00% | Verified exact |
| `0x00454ce0` | `BonusAIObject::BonusAIObject` | 32.65% | Work in progress |
| `0x00454d40` | `DestroyBonusAIObject` | 100.00% | Verified exact |
| `0x00455070` | `BonusAIObject::Steer` | 34.32% | Work in progress |
| `0x004554e0` | `BonusAIObject::ReturnToRoute` | 54.65% | Work in progress |
| `0x00455610` | `BonusAIObject::ChasePlayer` | 44.34% | Work in progress |
| `0x004557a0` | `BonusAIObject::LookForPlayer` | 56.70% | Work in progress |
| `0x00455ae0` | `$CRT_CPP_Initializer(755)` | 100.00% | Verified exact |
| `0x00455af0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00455b00` | `$CRT_CPP_Initializer(757)` | 100.00% | Verified exact |
| `0x00455b10` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00455b20` | `$CRT_CPP_Initializer(759)` | 100.00% | Verified exact |
| `0x00455b30` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00455b50` | `$CRT_CPP_Initializer(761)` | 100.00% | Verified exact |
| `0x00455b60` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00455b80` | `$CRT_CPP_Initializer(763)` | 100.00% | Verified exact |
| `0x00455b90` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00455bb0` | `$CRT_CPP_Initializer(765)` | 100.00% | Verified exact |
| `0x00455bc0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00455be0` | `$CRT_CPP_Initializer(767)` | 100.00% | Verified exact |
| `0x00455bf0` | `Static initializer for g_carAILaneBlockDistanceSquared` | 100.00% | Verified exact |
| `0x00455c10` | `$CRT_CPP_Initializer(769)` | 100.00% | Verified exact |
| `0x00455c20` | `Static initializer for g_carAIAheadCosine` | 100.00% | Verified exact |
| `0x00455c40` | `$CRT_CPP_Initializer(771)` | 100.00% | Verified exact |
| `0x00455c50` | `$CRT_CPP_Initializer(772)` | 100.00% | Verified exact |
| `0x00455ca0` | `CarAIObject::CarAIObject` | 77.27% | Work in progress |
| `0x00455d20` | `DestroyCarAIObject` | 100.00% | Verified exact |
| `0x00455d60` | `CarAIObject::Initialize` | 100.00% | Verified exact |
| `0x00456a00` | `CarAIObject::Steer` | 54.28% | Work in progress |
| `0x00457260` | `CarAIObject::UpdateLane` | 53.48% | Work in progress |
| `0x00457430` | `CarAIObject::ReturnToRoute` | 44.38% | Work in progress |
| `0x00457670` | `CarAIObject::ChaseTarget` | 39.31% | Work in progress |
| `0x004577b0` | `CarAIObject::ChooseTarget` | 48.26% | Work in progress |
| `0x00457ab0` | `CarAIObject::SwerveAroundTarget` | 51.80% | Work in progress |
| `0x00457dd0` | `CarAIObject::OvertakeTarget` | 51.95% | Work in progress |
| `0x00458160` | `CarAIObject::PassTarget` | 46.51% | Work in progress |
| `0x00458340` | `CarAIObject::CollectTarget` | 41.41% | Work in progress |
| `0x00458540` | `CarAIObject::ResetToRoute` | 100.00% | Verified exact |
| `0x00458680` | `CarAIObject::IsResetAfterReversingTrack` | 100.00% | Verified exact |
| `0x00458a70` | `CarAIObject::CheckDirection` | 97.50% | Work in progress |
| `0x00458be0` | `CarAIObject::UpdatePower` | 80.56% | Work in progress |
| `0x00458cf0` | `CarAIObject::SwitchingToAIControl` | 62.07% | Work in progress |
| `0x00458d70` | `CarAIObject::CheckTarget` | 80.70% | Work in progress |
| `0x00458dc0` | `CarAIObject::UseWeapon` | 88.37% | Work in progress |
| `0x00458e60` | `CarAIObject::UseWeaponKind5` | 100.00% | Verified exact |
| `0x00458e70` | `CarAIObject::UseWeaponInTraffic` | 86.17% | Work in progress |
| `0x00458fc0` | `CarAIObject::FireWeapon` | 100.00% | Verified exact |
| `0x00458fe0` | `CarAIObject::UseWeaponKind4` | 66.67% | Work in progress |
| `0x00459040` | `CarAIObject::UseWeaponKind7` | 55.70% | Work in progress |
| `0x004590b0` | `CarAIObject::UseWeaponKind1` | 70.91% | Work in progress |
| `0x00459180` | `CarAIObject::FireAtRacerAhead` | 51.74% | Work in progress |
| `0x00459460` | `CarAIObject::UseBonusWeapon` | 100.00% | Verified exact |
| `0x004595c0` | `CarAIObject::Park` | 57.96% | Work in progress |
| `0x004597b0` | `$CRT_CPP_Initializer(773)` | 100.00% | Verified exact |
| `0x004597c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004597d0` | `$CRT_CPP_Initializer(775)` | 100.00% | Verified exact |
| `0x004597e0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x004597f0` | `$CRT_CPP_Initializer(777)` | 100.00% | Verified exact |
| `0x00459800` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00459820` | `$CRT_CPP_Initializer(779)` | 100.00% | Verified exact |
| `0x00459830` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00459850` | `$CRT_CPP_Initializer(781)` | 100.00% | Verified exact |
| `0x00459860` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00459880` | `$CRT_CPP_Initializer(783)` | 100.00% | Verified exact |
| `0x00459890` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x004598b0` | `$CRT_CPP_Initializer(785)` | 100.00% | Verified exact |
| `0x004598c0` | `$CRT_CPP_Initializer(786)` | 100.00% | Verified exact |
| `0x00459910` | `MechAIObject::MechAIObject` | 64.86% | Work in progress |
| `0x00459950` | `MechAIObject::Initialize` | 100.00% | Verified exact |
| `0x00459ed0` | `MechAIObject::Steer` | 54.27% | Work in progress |
| `0x0045a4e0` | `MechAIObject::ReturnToRoute` | 46.59% | Work in progress |
| `0x0045a740` | `MechAIObject::ChooseTarget` | 44.05% | Work in progress |
| `0x0045a8c0` | `MechAIObject::SwerveAroundTarget` | 49.48% | Work in progress |
| `0x0045b060` | `MechAIObject::CheckDirection` | 97.50% | Work in progress |
| `0x0045b1d0` | `$CRT_CPP_Initializer(787)` | 100.00% | Verified exact |
| `0x0045b1e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0045b1f0` | `$CRT_CPP_Initializer(789)` | 100.00% | Verified exact |
| `0x0045b200` | `$CRT_CPP_Initializer(790)` | 80.00% | Reviewed near match |
| `0x0045b250` | `$CRT_CPP_Initializer(791)` | 100.00% | Verified exact |
| `0x0045b260` | `$CRT_CPP_Initializer(792)` | 80.00% | Reviewed near match |
| `0x0045b2b0` | `FoyerSceneAudioTarget::FoyerSceneAudioTarget` | 35.53% | Work in progress |
| `0x0045b3c0` | `HasFoyerSceneTargetTrack` | 100.00% | Verified exact |
| `0x0045b3d0` | `InitializeFoyerSceneAudioTarget` | 70.20% | Work in progress |
| `0x0045b4a0` | `RemoveFoyerSceneAudioTarget` | 100.00% | Verified exact |
| `0x0045b4c0` | `TestFoyerSceneTargetPosition` | 63.64% | Work in progress |
| `0x0045b580` | `BindFoyerSceneTargetSpline` | 51.28% | Work in progress |
| `0x0045b5c0` | `GetFoyerSceneTargetSpline` | 100.00% | Verified exact |
| `0x0045b5d0` | `BindFoyerSceneTargetTrack` | 37.62% | Work in progress |
| `0x0045b660` | `GetSceneTargetProgress` | 64.71% | Work in progress |
| `0x0045b6f0` | `CinematicTarget::CinematicTarget` | 81.32% | Work in progress |
| `0x0045b780` | `ConstructDefaultFoyerSceneAudioTarget` | 33.68% | Work in progress |
| `0x0045b850` | `InitializeStaticFoyerSceneAudioTarget` | 100.00% | Verified exact |
| `0x0045b860` | `ConstructStaticFoyerSceneAudioTarget` | 100.00% | Verified exact |
| `0x0045b870` | `RegisterStaticFoyerSceneAudioTargetExit` | 100.00% | Verified exact |
| `0x0045b880` | `DestroyStaticFoyerSceneAudioTarget` | 100.00% | Verified exact |
| `0x0045b890` | `$CRT_CPP_Initializer(796)` | 100.00% | Verified exact |
| `0x0045b8a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0045b920` | `ConstructControllerTaskManager` | 41.24% | Work in progress |
| `0x0045b9b0` | `DestroyControllerTaskManager` | 100.00% | Verified exact |
| `0x0045b9d0` | `ReleaseControllerTaskManagerState` | 77.78% | Work in progress |
| `0x0045ba20` | `GetControllerTaskManager` | 47.62% | Work in progress |
| `0x0045ba70` | `ResetControllerTaskOverlayState` | 64.29% | Work in progress |
| `0x0045baa0` | `InitializeControllerTaskManager` | 25.29% | Work in progress |
| `0x0045bb20` | `RemoveControllerTaskManager` | 33.33% | Work in progress |
| `0x0045bb60` | `RegisterControllerFoyerSceneTarget` | 19.05% | Work in progress |
| `0x0045bb90` | `InitializeControllerTaskManagerSourceRecords` | 25.00% | Work in progress |
| `0x0045bc10` | `SetControllerTaskActionStatus` | 41.98% | Work in progress |
| `0x0045bca0` | `SetControllerTaskManagerModeValue` | 66.67% | Work in progress |
| `0x0045bcc0` | `SetControllerTaskActionRecord` | 42.11% | Work in progress |
| `0x0045bcf0` | `UpdateControllerTaskManager` | 34.15% | Work in progress |
| `0x0045bda0` | `IsControllerTaskSourceCompatible` | 100.00% | Work in progress |
| `0x0045bdd0` | `FindControllerTaskCandidateTarget` | 12.12% | Work in progress |
| `0x0045bfb0` | `SortControllerTaskSources` | 92.11% | Work in progress |
| `0x0045c010` | `SelectControllerTaskAction` | 61.29% | Work in progress |
| `0x0045c100` | `InitializeIdleControllerTaskAction` | 80.70% | Work in progress |
| `0x0045c160` | `RefreshControllerTaskRecord` | 73.97% | Work in progress |
| `0x0045c1d0` | `ClassifyControllerTaskTargetDistance` | 37.50% | Work in progress |
| `0x0045c210` | `GetControllerTaskActionStatus` | 100.00% | Verified exact |
| `0x0045c230` | `$CRT_CPP_Initializer(800)` | 100.00% | Verified exact |
| `0x0045c240` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0045c250` | `$CRT_CPP_Initializer(802)` | 100.00% | Verified exact |
| `0x0045c260` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0045c280` | `$CRT_CPP_Initializer(804)` | 100.00% | Verified exact |
| `0x0045c290` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0045c2b0` | `$CRT_CPP_Initializer(806)` | 100.00% | Verified exact |
| `0x0045c2c0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0045c2d0` | `$CRT_CPP_Initializer(808)` | 100.00% | Verified exact |
| `0x0045c2e0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0045c300` | `$CRT_CPP_Initializer(810)` | 100.00% | Verified exact |
| `0x0045c310` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0045c330` | `InitializeControllerTaskSource` | 100.00% | Verified exact |
| `0x0045c340` | `DestroyControllerTaskSource` | 40.00% | Work in progress |
| `0x0045c360` | `GetControllerTaskSourceCount` | 100.00% | Work in progress |
| `0x0045c370` | `GetControllerTaskSceneChild` | 100.00% | Verified exact |
| `0x0045c380` | `PrepareControllerTaskSource` | 48.48% | Work in progress |
| `0x0045c490` | `$CRT_CPP_Initializer(812)` | 100.00% | Verified exact |
| `0x0045c4a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0045c4b0` | `$CRT_CPP_Initializer(814)` | 100.00% | Verified exact |
| `0x0045c4c0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0045c4d0` | `$CRT_CPP_Initializer(816)` | 100.00% | Verified exact |
| `0x0045c4e0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0045c500` | `$CRT_CPP_Initializer(818)` | 100.00% | Verified exact |
| `0x0045c510` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0045c530` | `$CRT_CPP_Initializer(820)` | 100.00% | Verified exact |
| `0x0045c540` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0045c560` | `$CRT_CPP_Initializer(822)` | 100.00% | Verified exact |
| `0x0045c570` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0045c620` | `InitializeFoyerSceneActionDefaultsAtStartup` | 100.00% | Verified exact |
| `0x0045c630` | `InitializeFoyerSceneActionDefaults` | 100.00% | Verified exact |
| `0x0045c650` | `InitializeFoyerSceneDefaultTarget` | 100.00% | Work in progress |
| `0x0045c660` | `InitializeFoyerSceneActionDefaultRecord` | 4.65% | Work in progress |
| `0x0045c6b0` | `InitializeControllerTaskInputRecord` | 23.81% | Work in progress |
| `0x0045c920` | `InitializeScheduledActionPosition` | 100.00% | Work in progress |
| `0x0045c990` | `InitializeScheduledActionRotation` | 100.00% | Work in progress |
| `0x0045c9e0` | `InitializeScheduledActionPathProgress` | 47.46% | Work in progress |
| `0x0045ca30` | `InitializeFoyerSceneScheduledActionRecord` | 84.06% | Work in progress |
| `0x0045cab0` | `FoyerSceneScheduledAction::Dispatch` | 50.00% | Work in progress |
| `0x0045cad0` | `UpdateScheduledActionState` | 62.39% | Work in progress |
| `0x0045cb70` | `UpdateFoyerSceneScheduledActionProgress` | 81.82% | Work in progress |
| `0x0045cbf0` | `ProgressCurrentValue` | 100.00% | Verified exact |
| `0x0045cc00` | `ProgressEaseIn` | 63.41% | Work in progress |
| `0x0045cc50` | `ProgressEaseOut` | 63.41% | Work in progress |
| `0x0045cca0` | `ProgressEaseInOut` | 45.61% | Work in progress |
| `0x0045cd10` | `ProgressEaseOutIn` | 51.16% | Work in progress |
| `0x0045cd60` | `ProgressAngle` | 66.67% | Work in progress |
| `0x0045cdb0` | `ProgressElapsed` | 100.00% | Verified exact |
| `0x0045cdc0` | `ApplySceneTargetOffset` | 80.77% | Work in progress |
| `0x0045ce20` | `InterpolateSceneTargetOffset` | 76.03% | Work in progress |
| `0x0045ced0` | `ApplyTimedSceneTargetOffset` | 59.52% | Work in progress |
| `0x0045cf70` | `UpdateSceneTargetDistance` | 54.98% | Work in progress |
| `0x0045d0a0` | `UpdateSceneTargetDistanceFromSource` | 82.54% | Work in progress |
| `0x0045d160` | `InterpolateSceneTargetPosition` | 84.21% | Work in progress |
| `0x0045d270` | `GetFinalSceneActionState` | 100.00% | Verified exact |
| `0x0045d280` | `ApplyTimedSceneTargetPosition` | 56.12% | Work in progress |
| `0x0045d3b0` | `ComposeSceneTargetRotation` | 86.00% | Work in progress |
| `0x0045d460` | `GetScheduledActionContextValue` | 62.50% | Work in progress |
| `0x0045d480` | `UpdateScheduledActionTarget` | 24.47% | Work in progress |
| `0x0045d5c0` | `InitializeScheduledActionPathControl` | 55.00% | Work in progress |
| `0x0045d690` | `UpdateScheduledActionRotation` | 20.36% | Work in progress |
| `0x0045d920` | `UpdateScheduledActionFinalCamera` | 26.74% | Work in progress |
| `0x0045da90` | `IsScheduledActionOccluded` | 41.18% | Work in progress |
| `0x0045daf0` | `$CRT_CPP_Initializer(838)` | 100.00% | Verified exact |
| `0x0045db00` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0045db10` | `UpdateScheduledPathPoint` | 80.00% | Work in progress |
| `0x0045db50` | `UpdateScheduledPathControl` | 26.36% | Work in progress |
| `0x0045dc40` | `BindFoyerActionPath` | 100.00% | Verified exact |
| `0x0045dc70` | `EvaluateScheduledPathAtDistance` | 100.00% | Work in progress |
| `0x0045dc90` | `$CRT_CPP_Initializer(840)` | 100.00% | Verified exact |
| `0x0045dca0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0045dcb0` | `FUN_0045dcb0` | 100.00% | Verified exact |
| `0x0045dda0` | `IsTokenCharacter` | 100.00% | Verified exact |
| `0x0045de00` | `IsHorizontalSpace` | 100.00% | Verified exact |
| `0x0045de20` | `FUN_0045de20` | 57.94% | Work in progress |
| `0x0045df40` | `FUN_0045df40` | 100.00% | Verified exact |
| `0x0045dfd0` | `FUN_0045dfd0` | 100.00% | Verified exact |
| `0x0045e010` | `$CRT_CPP_Initializer(842)` | 100.00% | Verified exact |
| `0x0045e020` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0045e030` | `$CRT_CPP_Initializer(844)` | 100.00% | Verified exact |
| `0x0045e040` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0045e060` | `$CRT_CPP_Initializer(846)` | 100.00% | Verified exact |
| `0x0045e070` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0045e090` | `CrystalMaterialResourceCallback` | 41.18% | Work in progress |
| `0x0045e2b0` | `CrystalVariantMaterialResourceCallback` | 100.00% | Verified exact |
| `0x0045e2d0` | `SlowCrystalMaterialResourceCallback` | 42.35% | Work in progress |
| `0x0045e4f0` | `$CRT_CPP_Initializer(848)` | 100.00% | Verified exact |
| `0x0045e500` | `Static initializer for g_characterVisualBindingAssociations` | 100.00% | Verified exact |
| `0x0045e520` | `CharacterShieldResourceCallback` | 54.61% | Work in progress |
| `0x0045e7a0` | `CharacterSheenResourceCallback` | 62.25% | Work in progress |
| `0x0045e930` | `GameController::RegisterCharacterVisualBindingAssociation` | 9.09% | Work in progress |
| `0x0045e960` | `GameController::UnregisterCharacterVisualBindingAssociation` | 48.28% | Work in progress |
| `0x0045e9b0` | `GameController::SetCharacterVisualBindingAssociationValue` | 100.00% | Verified exact |
| `0x0045e9e0` | `LightShaftMaterialResourceCallback` | 52.68% | Work in progress |
| `0x0045ec40` | `TrackTextureResourceCallback` | 59.31% | Work in progress |
| `0x0045edf0` | `GameController::RegisterTrackTextureAnimation` | 100.00% | Verified exact |
| `0x0045ee30` | `GameController::UnregisterTrackTextureAnimation` | 67.47% | Work in progress |
| `0x0045ee90` | `PortalMaterialResourceCallback` | 40.84% | Work in progress |
| `0x0045f610` | `RegisterGameControllerCallbacks` | 100.00% | Verified exact |
| `0x0045f6c0` | `UnregisterGameControllerCallbacks` | 100.00% | Verified exact |
| `0x0045f750` | `$CRT_CPP_Initializer(852)` | 100.00% | Verified exact |
| `0x0045f760` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0045f770` | `ScreenPrinter::ScreenPrinter` | 100.00% | Verified exact |
| `0x0045f7a0` | `ScreenPrinter::Initialize` | 40.00% | Work in progress |
| `0x0045f870` | `ScreenPrinter::Remove` | 100.00% | Verified exact |
| `0x0045f8a0` | `ScreenPrinter::Update` | 100.00% | Verified exact |
| `0x0045f8d0` | `ScreenPrinter::ApplyFont` | 100.00% | Verified exact |
| `0x0045f900` | `ScreenPrinter::SetText` | 100.00% | Verified exact |
| `0x0045f930` | `ScreenPrinter::ClearText` | 100.00% | Verified exact |
| `0x0045f950` | `ScreenPrintPrintSpec` | 100.00% | Verified exact |
| `0x0045f9c0` | `$CRT_CPP_Initializer(854)` | 100.00% | Verified exact |
| `0x0045f9d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0045f9e0` | `NpcTextManager::NpcTextManager` | 88.89% | Work in progress |
| `0x0045fa20` | `GetNpcTextManagerSize` | 100.00% | Verified exact |
| `0x0045fa30` | `DestroyNpcTextManager` | 100.00% | Verified exact |
| `0x0045fa50` | `NpcTextManager::~NpcTextManager` | 100.00% | Verified exact |
| `0x0045fa60` | `NPCTextManagerInitialiseObject` | 100.00% | Verified exact |
| `0x0045fa80` | `UpdateNpcTextManager` | 80.85% | Work in progress |
| `0x0045fad0` | `SetNpcTextManagerFade` | 100.00% | Verified exact |
| `0x0045faf0` | `ShowNpcHelpText` | 36.76% | Work in progress |
| `0x0045fe80` | `CountNpcTextDisplayCharacters` | 52.17% | Work in progress |
| `0x0045feb0` | `SetNpcTextManagerTextByName` | 54.09% | Work in progress |
| `0x0045ffb0` | `SetNpcTextManagerText` | 48.35% | Work in progress |
| `0x00460050` | `ClearSecondaryNpcTextMode` | 76.92% | Work in progress |
| `0x00460070` | `ClearFoyerNpcText` | 77.42% | Work in progress |
| `0x004600a0` | `GetSecondaryWorldSpeakers` | 39.34% | Work in progress |
| `0x00460130` | `GetSecondaryVoiceMask` | 16.67% | Work in progress |
| `0x00460190` | `NPCTextManagerLoadNPCs` | 41.43% | Work in progress |
| `0x004603e0` | `ReleaseSecondaryVoiceResources` | 66.19% | Work in progress |
| `0x004604c0` | `$CRT_CPP_Initializer(858)` | 100.00% | Verified exact |
| `0x004604d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004604e0` | `$CRT_CPP_Initializer(860)` | 100.00% | Verified exact |
| `0x004604f0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00460500` | `$CRT_CPP_Initializer(862)` | 100.00% | Verified exact |
| `0x00460510` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00460530` | `$CRT_CPP_Initializer(864)` | 100.00% | Verified exact |
| `0x00460540` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00460560` | `$CRT_CPP_Initializer(866)` | 100.00% | Verified exact |
| `0x00460570` | `Static initializer for g_gridSceneCentre` | 100.00% | Verified exact |
| `0x00460590` | `$CRT_CPP_Initializer(868)` | 100.00% | Verified exact |
| `0x004605a0` | `Static initializer for g_gridCameraOffset` | 100.00% | Verified exact |
| `0x004605c0` | `$CRT_CPP_Initializer(870)` | 100.00% | Verified exact |
| `0x004605d0` | `Static initializer for g_gridOrigin` | 100.00% | Verified exact |
| `0x004605f0` | `$CRT_CPP_Initializer(872)` | 100.00% | Verified exact |
| `0x00460600` | `Static initializer for g_gridCameraUp` | 100.00% | Verified exact |
| `0x00460620` | `$CRT_CPP_Initializer(874)` | 100.00% | Verified exact |
| `0x00460630` | `Static initializer for g_gridViewportPosition` | 100.00% | Verified exact |
| `0x00460650` | `$CRT_CPP_Initializer(876)` | 100.00% | Verified exact |
| `0x00460660` | `Static initializer for g_gridViewportSize` | 100.00% | Verified exact |
| `0x00460680` | `ConstructFoyerSkeletonRecord` | 100.00% | Verified exact |
| `0x00460690` | `SecondarySpriteSet::InitializeSecondarySpriteSet` | 20.91% | Work in progress |
| `0x004608a0` | `SecondarySpriteSet::ShowSecondarySpriteSet` | 100.00% | Verified exact |
| `0x004608d0` | `SecondarySpriteSet::HideSecondarySpriteSet` | 100.00% | Verified exact |
| `0x00460900` | `SecondarySpriteSet::ReleaseSecondarySpriteSet` | 38.96% | Work in progress |
| `0x00460970` | `SecondarySpriteSet::FindSecondarySprite` | 100.00% | Verified exact |
| `0x004609e0` | `ConstructSecondarySelectionGrid` | 87.27% | Work in progress |
| `0x00460a50` | `DestroySecondarySelectionGrid` | 80.00% | Work in progress |
| `0x00460a60` | `SelectionGrid::BeginBuild` | 79.21% | Work in progress |
| `0x00460b10` | `DefineSecondarySelectionCategory` | 86.21% | Work in progress |
| `0x00460b60` | `SelectionGrid::AddSecondarySelectionItem` | 38.36% | Work in progress |
| `0x00460cd0` | `SelectionGrid::EndBuild` | 65.95% | Work in progress |
| `0x00460e20` | `SelectionGrid::ShowSelectionGrid` | 72.44% | Work in progress |
| `0x00460f10` | `SelectionGrid::HideSecondarySelectionGrid` | 67.20% | Work in progress |
| `0x00460fd0` | `SelectionGrid::SetUpSelectionGridCamera` | 62.89% | Work in progress |
| `0x00461110` | `SelectionGrid::ReleaseCamera` | 100.00% | Verified exact |
| `0x00461150` | `SelectionGrid::StartSelectionGridLabelFade` | 54.55% | Work in progress |
| `0x004611c0` | `SelectionGrid::ClearSelectionGridLabel` | 51.16% | Work in progress |
| `0x00461230` | `SelectionGrid::HideSelectionGridArrows` | 100.00% | Verified exact |
| `0x00461260` | `SelectionGrid::SetSecondarySelectionGridFont` | 81.25% | Work in progress |
| `0x004612a0` | `SelectionGrid::ReleaseSecondarySelectionGrid` | 53.62% | Work in progress |
| `0x00461410` | `SelectionGrid::SelectPreviousGridEntry` | 0.00% | Work in progress |
| `0x004615a0` | `SelectionGrid::SelectNextGridEntry` | 0.00% | Work in progress |
| `0x00461740` | `SelectionGrid::SelectParentGridCategory` | 51.69% | Work in progress |
| `0x004618d0` | `SelectionGrid::SelectChildCategory` | 48.34% | Work in progress |
| `0x00461aa0` | `SelectionGrid::EnsureEntryEnabled` | 50.00% | Work in progress |
| `0x00461b10` | `GetSelectionGridChoice` | 24.49% | Work in progress |
| `0x00461b80` | `SelectionGrid::SetSelectionGridDefault` | 37.14% | Work in progress |
| `0x00461be0` | `SelectionGrid::SetSelectionGridList` | 9.09% | Work in progress |
| `0x00461c20` | `SelectionGrid::SetItemEnabled` | 13.59% | Work in progress |
| `0x00461cc0` | `SelectionGrid::CheckSelectionGridPointer` | 86.27% | Work in progress |
| `0x00461de0` | `SelectionGrid::UpdateSelectionGrid` | 88.54% | Work in progress |
| `0x00462120` | `$CRT_CPP_Initializer(878)` | 100.00% | Verified exact |
| `0x00462130` | `Static initializer for g_gridGrowthScale` | 100.00% | Verified exact |
| `0x00462150` | `$CRT_CPP_Initializer(880)` | 100.00% | Verified exact |
| `0x00462160` | `Static initializer for g_gridInverseCentreZone` | 100.00% | Verified exact |
| `0x00462190` | `InitializeSelectionGridArrowSize` | 100.00% | Verified exact |
| `0x004621b0` | `SelectionGrid::AllocateEntry` | 100.00% | Verified exact |
| `0x004621e0` | `SelectionGrid::RegisterSelectionGridEntry` | 12.20% | Work in progress |
| `0x00462310` | `SelectionGrid::FindSelectionGridEntry` | 48.98% | Work in progress |
| `0x00462350` | `InitializeSelectionGridSprites` | 30.22% | Work in progress |
| `0x004624c0` | `ScrollingMenuInitIconObjects` | 19.05% | Work in progress |
| `0x00462680` | `InitializeSelectionGridCarDisplays` | 75.41% | Work in progress |
| `0x004626e0` | `SelectionGrid::DrawRow` | 20.86% | Work in progress |
| `0x00463060` | `SelectionGrid::AnimateSelectionGridPrevious` | 100.00% | Verified exact |
| `0x004630c0` | `SelectionGrid::AnimateSelectionGridNext` | 100.00% | Verified exact |
| `0x00463120` | `SelectionGrid::AnimateSelectionGridParent` | 29.36% | Work in progress |
| `0x00463200` | `SelectionGrid::AnimateSelectionGridChild` | 40.74% | Work in progress |
| `0x004632f0` | `SelectionGrid::AnimateLabelFade` | 100.00% | Verified exact |
| `0x00463310` | `SelectionGrid::FadeLabels` | 47.06% | Work in progress |
| `0x00463390` | `MeasureSelectionGridModel` | 27.01% | Work in progress |
| `0x00463550` | `SelectionGrid::GetSelectionGridCarCentre` | 0.00% | Work in progress |
| `0x004635c0` | `InitializeSelectionGridNavigationArrows` | 40.78% | Work in progress |
| `0x004637a0` | `ReleaseSelectionGridNavigationArrows` | 100.00% | Verified exact |
| `0x004637f0` | `SelectionGrid::MakeSelectionGridYaw` | 31.25% | Work in progress |
| `0x00463870` | `ConstructSecondarySelectionLabel` | 100.00% | Verified exact |
| `0x00463880` | `SecondarySelectionLabel::LoadSecondarySelectionLabel` | 28.57% | Work in progress |
| `0x00463900` | `SecondarySelectionLabel::ReleaseSecondarySelectionLabel` | 100.00% | Verified exact |
| `0x00463920` | `SecondarySelectionLabel::ScrollSecondarySelectionLabel` | 71.43% | Work in progress |
| `0x004639a0` | `SecondarySelectionLabel::SetSecondarySelectionLabelFont` | 100.00% | Verified exact |
| `0x004639d0` | `SecondarySelectionLabel::SetSecondarySelectionLabelText` | 68.29% | Work in progress |
| `0x00463a60` | `SecondarySelectionLabel::SetSecondarySelectionLabelString` | 85.71% | Work in progress |
| `0x00463af0` | `UpdateSecondarySelectionLabel` | 80.00% | Work in progress |
| `0x00463b60` | `$CRT_CPP_Initializer(888)` | 100.00% | Verified exact |
| `0x00463b70` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00463ba0` | `$CRT_CPP_Initializer(892)` | 100.00% | Verified exact |
| `0x00463bb0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00463bd0` | `$CRT_CPP_Initializer(894)` | 100.00% | Verified exact |
| `0x00463be0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00463c00` | `$CRT_CPP_Initializer(896)` | 100.00% | Verified exact |
| `0x00463c10` | `Static initializer for g_secondaryCharacterLabelLimit` | 100.00% | Verified exact |
| `0x00463c60` | `$CRT_CPP_Initializer(900)` | 100.00% | Verified exact |
| `0x00463c70` | `Static initializer for g_secondaryCharacterAmbient` | 100.00% | Verified exact |
| `0x00463ec0` | `SecondaryCharacterSelector::Construct` | 93.88% | Work in progress |
| `0x00463f20` | `SecondaryCharacterSelector::Destroy` | 75.00% | Work in progress |
| `0x00463f40` | `SecondaryCharacterSelector::Initialise` | 55.56% | Work in progress |
| `0x00464240` | `SecondaryCharacterSelector::UpdateSecondaryCharacterSelection` | 26.34% | Work in progress |
| `0x004644d0` | `SecondaryCharacterSelector::BeginSecondaryCharacterSelection` | 72.60% | Work in progress |
| `0x00464700` | `SecondaryCharacterSelector::FinishSecondaryCharacterSelection` | 67.37% | Work in progress |
| `0x004647c0` | `SecondaryCharacterSelector::ReleaseSecondaryCharacterSelector` | 43.64% | Work in progress |
| `0x00464840` | `SecondaryCharacterSelector::InitializeSecondaryCharacterSelectorGrid` | 100.00% | Verified exact |
| `0x004648c0` | `SecondaryCharacterSelector::SetUpSecondaryCharacterFigure` | 42.92% | Work in progress |
| `0x00464a60` | `SecondaryCharacterSelector::ReleaseSecondaryCharacterPreview` | 100.00% | Verified exact |
| `0x00464aa0` | `SecondaryCharacterSelector::SetUpSecondaryCharacterLighting` | 47.25% | Work in progress |
| `0x00464bb0` | `SecondaryCharacterSelector::ReleaseSecondaryCharacterLighting` | 100.00% | Verified exact |
| `0x00464c20` | `SecondaryCharacterSelector::SetUpCamera` | 61.43% | Work in progress |
| `0x00464d30` | `SecondaryCharacterSelector::ReleaseSecondaryCharacterCamera` | 100.00% | Verified exact |
| `0x00464d70` | `SecondaryCharacterSelector::UpdateSecondaryCharacterPartSlide` | 36.30% | Work in progress |
| `0x00464ff0` | `SecondaryCharacterSelector::ClipOverlayToViewport` | 65.00% | Work in progress |
| `0x00465210` | `SecondaryCharacterSelector::StartSecondaryCharacterPartSlide` | 14.29% | Work in progress |
| `0x00465240` | `SecondaryCharacterSelector::SelectBodyPart` | 37.27% | Work in progress |
| `0x004653b0` | `SecondaryCharacterSelector::ApplySecondaryCharacterPart` | 43.97% | Work in progress |
| `0x004654b0` | `$CRT_CPP_Initializer(904)` | 100.00% | Verified exact |
| `0x004654c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004654e0` | `InitializeSecondaryCarMenuItems` | 5.90% | Work in progress |
| `0x004658e0` | `$CRT_CPP_Initializer(910)` | 100.00% | Verified exact |
| `0x004658f0` | `Static initializer for g_carSelectorSpriteDefinitions` | 62.50% | Work in progress |
| `0x004663c0` | `$CRT_CPP_Initializer(912)` | 100.00% | Verified exact |
| `0x004663d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004663e0` | `$CRT_CPP_Initializer(914)` | 100.00% | Verified exact |
| `0x004663f0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00466400` | `$CRT_CPP_Initializer(916)` | 100.00% | Verified exact |
| `0x00466410` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00466430` | `$CRT_CPP_Initializer(918)` | 100.00% | Verified exact |
| `0x00466440` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00466460` | `$CRT_CPP_Initializer(920)` | 100.00% | Verified exact |
| `0x00466470` | `Static initializer for g_characterPartPresets` | 100.00% | Verified exact |
| `0x00467380` | `CharacterPartPreset::CharacterPartPreset(int, class Vector3Value const &, class Vector3Value const &, class Vector3Value const &)` | 100.00% | Verified exact |
| `0x004673e0` | `CharacterPartPreset::CharacterPartPreset(void)` | 53.85% | Work in progress |
| `0x00467410` | `$CRT_CPP_Initializer(922)` | 100.00% | Verified exact |
| `0x00467420` | `Static initializer for g_secondaryCarHeadingLimit` | 100.00% | Verified exact |
| `0x00467480` | `$CRT_CPP_Initializer(926)` | 100.00% | Verified exact |
| `0x00467490` | `Static initializer for g_secondaryCarBricksLeftPosition` | 100.00% | Verified exact |
| `0x004674c0` | `InitializeCharacterSelectionFallbackPosition` | 100.00% | Verified exact |
| `0x004674f0` | `InitializeCharacterBuilderPositionOffset` | 100.00% | Verified exact |
| `0x00467520` | `InitializeSecondaryBuilderGridDimensions` | 100.00% | Verified exact |
| `0x00467550` | `InitializeSecondaryBuilderCellDimensions` | 100.00% | Verified exact |
| `0x00467570` | `$CRT_CPP_Initializer(936)` | 100.00% | Verified exact |
| `0x00467580` | `Static initializer for g_carTopViewOffset` | 100.00% | Verified exact |
| `0x004675a0` | `$CRT_CPP_Initializer(938)` | 100.00% | Verified exact |
| `0x004675b0` | `Static initializer for g_carBuilderLook` | 100.00% | Verified exact |
| `0x004675d0` | `$CRT_CPP_Initializer(940)` | 100.00% | Verified exact |
| `0x004675e0` | `Static initializer for g_carDefaultLook` | 100.00% | Verified exact |
| `0x00467600` | `$CRT_CPP_Initializer(942)` | 100.00% | Verified exact |
| `0x00467610` | `Static initializer for g_carTopViewUp` | 100.00% | Verified exact |
| `0x00467630` | `$CRT_CPP_Initializer(944)` | 100.00% | Verified exact |
| `0x00467640` | `Static initializer for g_carTurningOffset` | 100.00% | Verified exact |
| `0x00467660` | `$CRT_CPP_Initializer(946)` | 100.00% | Verified exact |
| `0x00467670` | `Static initializer for g_carTurningTarget` | 100.00% | Verified exact |
| `0x00467690` | `$CRT_CPP_Initializer(948)` | 100.00% | Verified exact |
| `0x004676a0` | `Static initializer for g_carCameraTurnRate` | 100.00% | Verified exact |
| `0x004676c0` | `$CRT_CPP_Initializer(950)` | 100.00% | Verified exact |
| `0x004676d0` | `Static initializer for g_carCameraAngle0x5714ac` | 100.00% | Verified exact |
| `0x004676f0` | `$CRT_CPP_Initializer(952)` | 100.00% | Verified exact |
| `0x00467700` | `Static initializer for g_carCameraAngle0x5715f4` | 100.00% | Verified exact |
| `0x00467720` | `$CRT_CPP_Initializer(954)` | 100.00% | Verified exact |
| `0x00467730` | `Static initializer for g_carTurningUp` | 100.00% | Verified exact |
| `0x00467760` | `InitializeCharacterSelectionPositionOffset` | 100.00% | Verified exact |
| `0x00467780` | `$CRT_CPP_Initializer(958)` | 100.00% | Verified exact |
| `0x00467790` | `Static initializer for g_secondaryCarAmbient` | 100.00% | Verified exact |
| `0x00467af0` | `SecondaryCarSelector::Construct` | 70.97% | Work in progress |
| `0x00467b80` | `SecondaryCarSelector::Destroy` | 75.00% | Work in progress |
| `0x00467ba0` | `SecondaryCarSelector::Initialise` | 40.00% | Work in progress |
| `0x00467da0` | `GetSecondaryBrickBuilderSize` | 100.00% | Verified exact |
| `0x00467db0` | `DestroySecondaryBrickBuilder` | 100.00% | Verified exact |
| `0x00467de0` | `SecondaryCarSelector::LoadWheelModels` | 76.92% | Work in progress |
| `0x00467e50` | `SecondaryCarSelector::ReleaseWheelModels` | 50.00% | Work in progress |
| `0x00467ea0` | `FUN_00467ea0` | 100.00% | Verified exact |
| `0x00467eb0` | `SecondaryCarSelector::LoadSecondaryPrebuiltCars` | 56.57% | Work in progress |
| `0x00467f50` | `SecondaryCarSelector::ClearPrebuiltCars` | 44.44% | Work in progress |
| `0x00467f80` | `SecondaryCarSelector::SaveSecondaryBuiltCar` | 21.18% | Work in progress |
| `0x00467ff0` | `SecondaryCarSelector::BeginSecondaryCarSelection` | 50.89% | Work in progress |
| `0x00468350` | `SecondaryCarSelector::UpdateSecondaryCarSelection` | 24.51% | Work in progress |
| `0x00468e30` | `SecondaryCarSelector::FinishSecondaryCarSelection` | 50.00% | Work in progress |
| `0x00468ee0` | `SecondaryCarSelector::ReleaseSecondaryCarSelector` | 76.19% | Work in progress |
| `0x00468f40` | `SecondaryCarSelector::BuildSecondaryCarSelectorGrid` | 34.07% | Work in progress |
| `0x00469450` | `DefineSecondaryGridRowMarker` | 78.26% | Work in progress |
| `0x004694b0` | `DefineSecondaryCarSelectionItem` | 34.38% | Work in progress |
| `0x00469530` | `DefineSecondarySavedCarSelectionItem` | 80.77% | Work in progress |
| `0x00469590` | `DefineSecondaryBrickSelectionItem` | 54.55% | Work in progress |
| `0x00469630` | `SecondaryCarSelector::ReturnToSecondaryCarPicker` | 63.93% | Work in progress |
| `0x004696e0` | `SecondaryCarSelector::UpdateBrickItems` | 76.92% | Work in progress |
| `0x004697a0` | `SecondaryCarSelector::SetUpSecondaryCarFigure` | 31.06% | Work in progress |
| `0x004698e0` | `SecondaryCarSelector::ReleaseSecondaryCarFigure` | 100.00% | Verified exact |
| `0x00469920` | `SecondaryCarSelector::SetUpSecondaryCarLighting` | 47.25% | Work in progress |
| `0x00469a30` | `SecondaryCarSelector::ReleaseSecondaryCarLighting` | 58.97% | Work in progress |
| `0x00469aa0` | `SecondaryCarSelector::SetUpSecondaryCarCameras` | 42.21% | Work in progress |
| `0x00469c10` | `SecondaryCarSelector::ReleaseSecondaryCarCameras` | 100.00% | Verified exact |
| `0x00469c50` | `SecondaryCarSelector::UpdateSecondaryCarCameras` | 29.59% | Work in progress |
| `0x00469fc0` | `SecondaryCarSelector::SetSecondaryBricksLeftText` | 100.00% | Verified exact |
| `0x0046a000` | `GetSecondaryCarBuilderHelpStep` | 40.00% | Work in progress |
| `0x0046a040` | `SecondaryCarSelector::GetSecondaryCarPickerHelpStep` | 43.64% | Work in progress |
| `0x0046a100` | `SecondaryCarSelector::GetCharacterSelectionPosition` | 34.29% | Work in progress |
| `0x0046a200` | `FindSecondaryChassisTag` | 100.00% | Verified exact |
| `0x0046a260` | `$CRT_CPP_Initializer(964)` | 100.00% | Verified exact |
| `0x0046a270` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0046a280` | `$CRT_CPP_Initializer(966)` | 100.00% | Verified exact |
| `0x0046a290` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0046a2b0` | `$CRT_CPP_Initializer(968)` | 100.00% | Verified exact |
| `0x0046a2c0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0046a2e0` | `InitializeCarDisplay` | 40.19% | Work in progress |
| `0x0046a4a0` | `ReleaseCarDisplay` | 44.74% | Work in progress |
| `0x0046a500` | `CarDisplay::UpdateCarDisplayChoice` | 12.52% | Work in progress |
| `0x0046a880` | `ResetCarDisplay` | 25.35% | Work in progress |
| `0x0046a8e0` | `CarDisplay::ApplyCarDisplayChoice` | 90.91% | Work in progress |
| `0x0046a920` | `$CRT_CPP_Initializer(970)` | 100.00% | Verified exact |
| `0x0046a930` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0046a940` | `Clouds::Clouds` | 41.89% | Work in progress |
| `0x0046aa80` | `DestroyClouds` | 100.00% | Verified exact |
| `0x0046aaa0` | `Clouds::Destruct` | 100.00% | Verified exact |
| `0x0046ae60` | `CloudsQuad::CloudsQuad` | 0.00% | Work in progress |
| `0x0046aea0` | `RemoveClouds` | 100.00% | Verified exact |
| `0x0046afd0` | `DrawClouds` | 60.73% | Work in progress |
| `0x0046b290` | `$CRT_CPP_Initializer(972)` | 100.00% | Verified exact |
| `0x0046b2a0` | `Static initializer for g_cloudsFactoryRegistration` | 100.00% | Verified exact |
| `0x0046b2f0` | `$CRT_CPP_Initializer(974)` | 100.00% | Verified exact |
| `0x0046b300` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0046b310` | `WorldRainLensDrop::Start` | 76.47% | Work in progress |
| `0x0046b470` | `WorldRainSystem::WorldRainSystem` | 100.00% | Verified exact |
| `0x0046c360` | `WorldRainUpdate` | 60.54% | Work in progress |
| `0x0046cad0` | `WorldRainRender` | 74.81% | Work in progress |
| `0x0046d2d0` | `WorldRainShutdown` | 87.67% | Work in progress |
| `0x0046d3c0` | `WorldRainSystem::ScatterDrops` | 65.05% | Work in progress |
| `0x0046d540` | `WorldRain::WorldRain` | 47.06% | Work in progress |
| `0x0046d5d0` | `InitializeWorldRain` | 96.17% | Work in progress |
| `0x0046d770` | `$CRT_CPP_Initializer(976)` | 100.00% | Verified exact |
| `0x0046d780` | `$CRT_CPP_Initializer(977)` | 100.00% | Verified exact |
| `0x0046d7d0` | `$CRT_CPP_Initializer(978)` | 100.00% | Verified exact |
| `0x0046d7e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0046d7f0` | `WorldSnowLensFlake::RandomPosition` | 85.71% | Work in progress |
| `0x0046d830` | `WorldSnowSystem::WorldSnowSystem` | 100.00% | Verified exact |
| `0x0046d880` | `WorldSnowLensFlake::Start` | 79.82% | Work in progress |
| `0x0046d9e0` | `WorldSnowSystem::RandomOffset` | 85.71% | Work in progress |
| `0x0046dcd0` | `UpdateWorldSnowSystem` | 48.50% | Work in progress |
| `0x0046e5c0` | `ShutdownWorldSnowSystem` | 78.72% | Work in progress |
| `0x0046e650` | `WorldSnowSystem::RandomVelocity` | 68.25% | Work in progress |
| `0x0046e770` | `WorldSnowSystem::ScatterFlakes` | 20.69% | Work in progress |
| `0x0046e920` | `WorldSnow::WorldSnow` | 47.06% | Work in progress |
| `0x0046e9b0` | `InitializeWorldSnow` | 96.17% | Work in progress |
| `0x0046eb40` | `$CRT_CPP_Initializer(980)` | 100.00% | Verified exact |
| `0x0046eb50` | `Static initializer for g_worldSnowFactoryRegistration` | 100.00% | Verified exact |
| `0x0046eba0` | `$CRT_CPP_Initializer(982)` | 100.00% | Verified exact |
| `0x0046ebb0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0046ebc0` | `SunFlare::SunFlare` | 100.00% | Verified exact |
| `0x0046f130` | `DrawSunFlare` | 29.80% | Work in progress |
| `0x0046f6c0` | `$CRT_CPP_Initializer(984)` | 100.00% | Verified exact |
| `0x0046f6d0` | `Static initializer for g_sunFlareFactoryRegistration` | 100.00% | Verified exact |
| `0x0046f720` | `$CRT_CPP_Initializer(986)` | 100.00% | Verified exact |
| `0x0046f730` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0046f740` | `BoulderSpitter::BoulderSpitter` | 44.90% | Work in progress |
| `0x0046fa20` | `RemoveBoulderSpitter` | 100.00% | Verified exact |
| `0x0046fa50` | `$CRT_CPP_Initializer(988)` | 100.00% | Verified exact |
| `0x0046fa60` | `Static initializer for g_boulderSpitterFactoryRegistration` | 100.00% | Verified exact |
| `0x0046fab0` | `$CRT_CPP_Initializer(990)` | 100.00% | Verified exact |
| `0x0046fac0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0046fad0` | `$CRT_CPP_Initializer(992)` | 100.00% | Verified exact |
| `0x0046fae0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0046faf0` | `$CRT_CPP_Initializer(994)` | 100.00% | Verified exact |
| `0x0046fb00` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0046fb20` | `$CRT_CPP_Initializer(996)` | 100.00% | Verified exact |
| `0x0046fb30` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0046fb50` | `EffectUnk0x684::UpdateEffectUnk0x684` | 42.93% | Work in progress |
| `0x0046ff90` | `InitializeFoyerSceneSecondaryFxTransition` | 16.33% | Work in progress |
| `0x00470000` | `EffectUnk0x684::AddEffectCameraShake` | 100.00% | Verified exact |
| `0x00470090` | `EffectUnk0x684::AllocateEffectCameraShake` | 100.00% | Verified exact |
| `0x004700b0` | `EffectUnk0x684::RemoveEffectCameraShake` | 100.00% | Verified exact |
| `0x004700f0` | `$CRT_CPP_Initializer(998)` | 100.00% | Verified exact |
| `0x00470100` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00470110` | `EffectSmoke::Initialize` | 100.00% | Verified exact |
| `0x00470190` | `EffectSmokeUpdate` | 82.39% | Work in progress |
| `0x004703b0` | `EffectSmokeRender` | 94.51% | Work in progress |
| `0x00470430` | `AddFoyerSceneSecondaryFxCircle` | 18.57% | Work in progress |
| `0x00470630` | `DrawFoyerSceneCircles` | 46.34% | Work in progress |
| `0x004706d0` | `AddEffectSmokePuff` | 100.00% | Verified exact |
| `0x004706f0` | `$CRT_CPP_Initializer(1000)` | 100.00% | Verified exact |
| `0x00470700` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00470710` | `EffectDustPuffs::EffectDustPuffs` | 100.00% | Verified exact |
| `0x00470740` | `EffectDustPuffs::Initialize` | 100.00% | Verified exact |
| `0x004707b0` | `EffectDustPuffs::IsInitialized` | 100.00% | Verified exact |
| `0x004707c0` | `ClearCharacterCollisionParticles` | 80.00% | Work in progress |
| `0x00470810` | `EffectDustPuffsShutdown` | 92.86% | Work in progress |
| `0x004708c0` | `StepEffectDustPuff` | 57.93% | Work in progress |
| `0x00470a00` | `EffectDustPuffsRender` | 74.29% | Work in progress |
| `0x00470ad0` | `AddCharacterCollisionParticle` | 33.66% | Work in progress |
| `0x00470ba0` | `IsCharacterCollisionParticleActive` | 100.00% | Verified exact |
| `0x00470bb0` | `RemoveCharacterCollisionParticle` | 97.96% | Reviewed near match |
| `0x00470c00` | `CharacterCollisionParticleManager::AllocateCharacterCollisionParticle` | 100.00% | Verified exact |
| `0x00470c60` | `$CRT_CPP_Initializer(1002)` | 100.00% | Verified exact |
| `0x00470c70` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00470c80` | `EffectsManager::EffectsManager` | 100.00% | Verified exact |
| `0x00470cb0` | `EffectsManagerDestroy` | 100.00% | Verified exact |
| `0x00470cd0` | `EffectsManager::~EffectsManager` | 100.00% | Verified exact |
| `0x00470ce0` | `EffectsManager::Initialize` | 100.00% | Verified exact |
| `0x00470f50` | `EffectsManager::Remove` | 100.00% | Verified exact |
| `0x00471080` | `EffectsManager::Update` | 100.00% | Verified exact |
| `0x00471100` | `EffectsManager::Draw` | 100.00% | Verified exact |
| `0x00471160` | `$CRT_CPP_Initializer(1004)` | 100.00% | Verified exact |
| `0x00471170` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00471180` | `FUN_00471180` | 100.00% | Verified exact |
| `0x00471190` | `ExplosionSpriteReset` | 100.00% | Verified exact |
| `0x00471280` | `ExplosionSpriteDraw` | 100.00% | Verified exact |
| `0x004712c0` | `ExplosionSprite::Start` | 49.14% | Work in progress |
| `0x00471450` | `ExplosionParticleBurst::Initialize` | 68.75% | Work in progress |
| `0x00471480` | `ExplosionParticleBurstReset` | 36.92% | Work in progress |
| `0x004714d0` | `ExplosionParticleBurstUpdate` | 51.47% | Work in progress |
| `0x004716e0` | `ExplosionParticleBurstRender` | 56.94% | Work in progress |
| `0x004718d0` | `ExplosionParticleBurst::Start` | 42.46% | Work in progress |
| `0x00471c30` | `ExplosionRingDraw` | 39.62% | Work in progress |
| `0x00471f40` | `ExplosionRing::Start` | 66.67% | Work in progress |
| `0x00472120` | `ExplosionBoulderReset` | 73.42% | Work in progress |
| `0x00472490` | `ExplosionBoulderDraw` | 75.00% | Work in progress |
| `0x004725d0` | `ExplosionBoulder::Launch` | 64.24% | Work in progress |
| `0x00472900` | `ExplosionBoulder::EmitParticle` | 46.63% | Work in progress |
| `0x00472b70` | `ExplosionBoulder::SetParticleFrame` | 41.12% | Work in progress |
| `0x00472c80` | `ExplosionBoulder::SetActive` | 44.96% | Work in progress |
| `0x00472f80` | `ExplosionFlashUpdate` | 100.00% | Verified exact |
| `0x00472ff0` | `ExplosionFlashDraw` | 92.72% | Work in progress |
| `0x004730e0` | `ExplosionFlash::Start` | 78.57% | Work in progress |
| `0x00473150` | `$CRT_CPP_Initializer(1006)` | 100.00% | Verified exact |
| `0x00473160` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00473170` | `$CRT_CPP_Initializer(1008)` | 100.00% | Verified exact |
| `0x00473180` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00473190` | `$CRT_CPP_Initializer(1010)` | 100.00% | Verified exact |
| `0x004731a0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x004731c0` | `$CRT_CPP_Initializer(1012)` | 100.00% | Verified exact |
| `0x004731d0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x004731f0` | `EffectExplosions::EffectExplosions` | 100.00% | Verified exact |
| `0x00473210` | `EffectExplosions::ResetPool` | 15.00% | Work in progress |
| `0x00473250` | `EffectExplosions::Initialize` | 49.10% | Work in progress |
| `0x00473aa0` | `ExplosionElement::ExplosionElement` | 100.00% | Verified exact |
| `0x00473ab0` | `ConstructExplosionBoulderObject` | 84.62% | Work in progress |
| `0x00473ae0` | `OnExplosionBoulderContact` | 46.67% | Work in progress |
| `0x00473b10` | `DestroyFoyerModelRenderObject` | 100.00% | Verified exact |
| `0x00473b30` | `ExplosionPool::Get` | 100.00% | Verified exact |
| `0x00473b80` | `ExplosionRing::ExplosionRing` | 7.14% | Work in progress |
| `0x00473be0` | `ExplosionBoulder::ExplosionBoulder` | 16.67% | Work in progress |
| `0x00473bf0` | `EffectExplosions::Update` | 76.29% | Work in progress |
| `0x00473c60` | `EffectExplosions::Draw` | 100.00% | Verified exact |
| `0x00473c80` | `EffectExplosions::Shutdown` | 51.53% | Work in progress |
| `0x00473ec0` | `ExplosionPool::Shutdown` | 12.50% | Work in progress |
| `0x00473f00` | `EffectExplosions::AcquireElement` | 61.82% | Work in progress |
| `0x00473f80` | `EffectExplosions::AddFireball` | 100.00% | Verified exact |
| `0x00473fb0` | `EffectExplosions::AddSparks` | 100.00% | Verified exact |
| `0x00474010` | `EffectExplosions::AddRing` | 100.00% | Verified exact |
| `0x00474070` | `EffectExplosions::AddBoulders` | 91.38% | Work in progress |
| `0x00474120` | `EffectExplosions::AddFlash` | 72.00% | Work in progress |
| `0x00474170` | `EffectExplosions::LaunchBoulder` | 100.00% | Verified exact |
| `0x004741d0` | `EffectExplosions::Spawn` | 77.48% | Work in progress |
| `0x004742b0` | `$CRT_CPP_Initializer(1014)` | 100.00% | Verified exact |
| `0x004742c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004742d0` | `$CRT_CPP_Initializer(1016)` | 100.00% | Verified exact |
| `0x004742e0` | `Static initializer for g_fireWorkFactoryRegistration` | 100.00% | Verified exact |
| `0x00474330` | `FireWork::FireWork` | 40.00% | Work in progress |
| `0x00474db0` | `FireWork::SpawnTrailSpark` | 65.93% | Work in progress |
| `0x004758d0` | `FireWorkDraw` | 94.74% | Work in progress |
| `0x004759a0` | `FireWork::Place` | 100.00% | Verified exact |
| `0x00475a50` | `EffectFireworks::EffectFireworks` | 100.00% | Verified exact |
| `0x00475a90` | `EffectFireworks::Free` | 100.00% | Verified exact |
| `0x00475ab0` | `EffectFireworks::Initialize` | 85.71% | Work in progress |
| `0x00475ad0` | `EffectFireworks::Shutdown` | 100.00% | Verified exact |
| `0x00475af0` | `EffectFireworks::Update` | 84.21% | Work in progress |
| `0x00475b20` | `EffectFireworks::Draw` | 100.00% | Verified exact |
| `0x00475b40` | `EffectFireworks::Add` | 40.00% | Work in progress |
| `0x00475b80` | `SetControllerBodyInputEnabled` | 48.28% | Work in progress |
| `0x00475bb0` | `$CRT_CPP_Initializer(1018)` | 100.00% | Verified exact |
| `0x00475bc0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00475bd0` | `$CRT_CPP_Initializer(1020)` | 100.00% | Verified exact |
| `0x00475be0` | `Static initializer for g_characterTrailFadeStart` | 100.00% | Verified exact |
| `0x00475c00` | `$CRT_CPP_Initializer(1022)` | 100.00% | Verified exact |
| `0x00475c10` | `Static initializer for g_flameTrailFadeTime` | 100.00% | Verified exact |
| `0x00475c30` | `$CRT_CPP_Initializer(1024)` | 100.00% | Verified exact |
| `0x00475c40` | `Static initializer for g_characterTrailInverseSegment` | 100.00% | Verified exact |
| `0x00475c60` | `$CRT_CPP_Initializer(1026)` | 100.00% | Verified exact |
| `0x00475c70` | `Static initializer for g_characterTrailSegmentSquared` | 100.00% | Verified exact |
| `0x00475c90` | `EffectFlameTrails::EffectFlameTrails` | 6.90% | Work in progress |
| `0x00476040` | `EffectFlameTrails::Reset` | 81.08% | Work in progress |
| `0x004761e0` | `EffectFlameTrailsDraw` | 22.73% | Work in progress |
| `0x00476220` | `EffectFlameTrailsRender` | 28.77% | Work in progress |
| `0x004766c0` | `AddCharacterFootstepTrail` | 15.66% | Work in progress |
| `0x004767c0` | `CharacterTrailManager::StartCharacterFootstepTrail` | 44.00% | Work in progress |
| `0x00476a90` | `CharacterTrailManager::ExtendCharacterFootstepTrail` | 41.15% | Work in progress |
| `0x00476d40` | `CharacterTrailManager::IsDirectionTooSteep` | 67.65% | Work in progress |
| `0x00476dd0` | `CharacterTrailManager::UpdateCharacterTrailEdge` | 16.56% | Work in progress |
| `0x00476f10` | `$CRT_CPP_Initializer(1028)` | 100.00% | Verified exact |
| `0x00476f20` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00476f30` | `EffectFlares::Initialize` | 92.31% | Work in progress |
| `0x00476ff0` | `EffectFlaresDraw` | 46.72% | Work in progress |
| `0x004770d0` | `EffectFlares::SetTextureLoaded` | 100.00% | Verified exact |
| `0x00477170` | `AddEffectFlare` | 62.50% | Work in progress |
| `0x00477350` | `EffectFlares::RemoveEffectFlare` | 100.00% | Verified exact |
| `0x004773a0` | `EffectFlares::SetEffectFlareBrightness` | 32.43% | Work in progress |
| `0x00477440` | `EffectFlares::UpdateEntryPosition` | 74.42% | Work in progress |
| `0x004774d0` | `$CRT_CPP_Initializer(1030)` | 100.00% | Verified exact |
| `0x004774e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004774f0` | `$CRT_CPP_Initializer(1032)` | 100.00% | Verified exact |
| `0x00477500` | `Static initializer for g_geyserFactoryRegistration` | 100.00% | Verified exact |
| `0x00477550` | `GeyserObject::GeyserObject` | 12.24% | Work in progress |
| `0x004777a0` | `GeyserObjectShutdown` | 50.00% | Work in progress |
| `0x00477e70` | `GeyserObject::StartGeyserObject` | 94.23% | Work in progress |
| `0x00477f20` | `GeyserObjectDraw` | 94.74% | Work in progress |
| `0x00477fd0` | `EffectGeysers::EffectGeysers` | 100.00% | Verified exact |
| `0x00478010` | `EffectGeysers::Free` | 100.00% | Verified exact |
| `0x00478030` | `EffectGeysers::Initialize` | 92.86% | Work in progress |
| `0x00478050` | `EffectGeysers::Shutdown` | 100.00% | Verified exact |
| `0x00478070` | `EffectGeysers::Update` | 100.00% | Verified exact |
| `0x00478090` | `EffectGeysers::Draw` | 100.00% | Verified exact |
| `0x004780b0` | `RegisterGeyserMakeGameObj` | 100.00% | Verified exact |
| `0x004780f0` | `$CRT_CPP_Initializer(1034)` | 100.00% | Verified exact |
| `0x00478100` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00478110` | `ConstructLaser` | 55.11% | Work in progress |
| `0x00478270` | `DestroyLaser` | 100.00% | Verified exact |
| `0x00478290` | `Laser::Destruct` | 100.00% | Verified exact |
| `0x00478620` | `RemoveLaser` | 84.85% | Work in progress |
| `0x00478650` | `UpdateLaser` | 74.07% | Work in progress |
| `0x004787b0` | `LaserSegment::SetLaserSegmentAlpha` | 100.00% | Verified exact |
| `0x004787e0` | `DrawLaserSegment` | 70.59% | Work in progress |
| `0x00478890` | `SetLaserSegmentQuads` | 100.00% | Verified exact |
| `0x004789b0` | `BuildLaserRing` | 80.85% | Work in progress |
| `0x00478a70` | `MakeLaserPerpendicular` | 43.17% | Work in progress |
| `0x00478b90` | `$CRT_CPP_Initializer(1038)` | 100.00% | Verified exact |
| `0x00478ba0` | `Static initializer for g_laserFactoryRegistration` | 100.00% | Verified exact |
| `0x00478bc0` | `$CRT_CPP_Initializer(1040)` | 100.00% | Verified exact |
| `0x00478bd0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00478bf0` | `SecondaryFxState::EnsureSprite` | 13.21% | Work in progress |
| `0x00478d00` | `SecondaryFxState::ReleaseSprite` | 100.00% | Verified exact |
| `0x00478d20` | `SecondaryFxState::Update` | 92.86% | Work in progress |
| `0x00478dd0` | `SecondaryFxState::SetMode` | 47.14% | Work in progress |
| `0x00478f30` | `SecondaryFxManager::SecondaryFxManager` | 100.00% | Verified exact |
| `0x00478f60` | `SecondaryFxManagerDestroy` | 100.00% | Verified exact |
| `0x00478f80` | `SecondaryFxManager::~SecondaryFxManager` | 100.00% | Verified exact |
| `0x00478f90` | `SecondaryFxManager::Initialize` | 50.00% | Work in progress |
| `0x00478fe0` | `SecondaryFxManager::Remove` | 92.86% | Work in progress |
| `0x00479010` | `SecondaryFxManagerUpdate` | 100.00% | Verified exact |
| `0x00479030` | `SecondaryFxManagerDraw` | 100.00% | Verified exact |
| `0x00479040` | `$CRT_CPP_Initializer(1044)` | 100.00% | Verified exact |
| `0x00479050` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00479060` | `ShootingStars::ShootingStars` | 42.86% | Work in progress |
| `0x00479100` | `InitializeShootingStars` | 47.09% | Work in progress |
| `0x00479490` | `RendererDefaultRecord::RendererDefaultRecord` | 45.71% | Work in progress |
| `0x004794d0` | `RemoveShootingStars` | 100.00% | Verified exact |
| `0x00479540` | `ShootingStarsUpdateObject` | 34.74% | Work in progress |
| `0x00479a90` | `DrawShootingStars` | 27.78% | Work in progress |
| `0x00479b40` | `$CRT_CPP_Initializer(1046)` | 100.00% | Verified exact |
| `0x00479b50` | `$CRT_CPP_Initializer(1047)` | 100.00% | Verified exact |
| `0x00479ba0` | `$CRT_CPP_Initializer(1048)` | 100.00% | Verified exact |
| `0x00479bb0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00479bc0` | `SkidQuadVertices::WriteSkidQuad` | 83.52% | Work in progress |
| `0x00479ca0` | `EffectSkidmarkQuad::ComputeSkidSegment` | 68.47% | Work in progress |
| `0x00479e80` | `EffectSkidmarkQuad::EffectSkidmarkQuad` | 9.30% | Work in progress |
| `0x00479f30` | `StartSkidTrail` | 68.24% | Work in progress |
| `0x0047a000` | `ExtendSkidTrail` | 29.17% | Work in progress |
| `0x0047a200` | `EffectSkidmarkQuad::ResetSkidTrail` | 5.13% | Work in progress |
| `0x0047a2b0` | `IsEffectQuadCountPowerOfTwo` | 100.00% | Verified exact |
| `0x0047a2d0` | `EffectSkidmarks::EffectSkidmarks` | 82.14% | Work in progress |
| `0x0047a330` | `EffectSkidmarks::Reset` | 69.49% | Work in progress |
| `0x0047a3f0` | `EffectSkidmarks::Initialize` | 62.07% | Work in progress |
| `0x0047a6d0` | `EffectSkidmarksShutdown` | 62.86% | Work in progress |
| `0x0047a770` | `EffectSkidmarks::NextSkidQuad` | 57.14% | Work in progress |
| `0x0047a780` | `EffectSkidmarks::StartSkidmark` | 100.00% | Verified exact |
| `0x0047a810` | `EffectSkidmarks::GetSkidQuadCount` | 100.00% | Verified exact |
| `0x0047a820` | `EffectSkidmarks::ContinueSkidmark` | 82.76% | Work in progress |
| `0x0047a8a0` | `EffectSkidmarks::EndSkidmark` | 100.00% | Verified exact |
| `0x0047a8e0` | `EffectSkidmarksDraw` | 27.91% | Work in progress |
| `0x0047a920` | `EffectSkidmarksRender` | 78.87% | Work in progress |
| `0x0047a990` | `EffectSkidmarks::GetSkidTextureScale` | 31.58% | Work in progress |
| `0x0047a9b0` | `EffectSkidmarks::IsInitialized` | 100.00% | Verified exact |
| `0x0047a9e0` | `EffectSparkles::Initialize` | 100.00% | Verified exact |
| `0x0047aa10` | `EffectSparklesShutdown` | 100.00% | Verified exact |
| `0x0047aa60` | `EffectSparklesUpdate` | 59.60% | Work in progress |
| `0x0047abc0` | `EffectSparklesRender` | 71.43% | Work in progress |
| `0x0047ac40` | `AddEffectsBrickSparkle` | 25.88% | Work in progress |
| `0x0047ad60` | `$CRT_CPP_Initializer(1052)` | 100.00% | Verified exact |
| `0x0047ad70` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0047ad80` | `CreateWaveform` | 44.19% | Work in progress |
| `0x0047aef0` | `EvaluateSineWaveform` | 63.64% | Work in progress |
| `0x0047af50` | `EvaluateHalfTriangleWaveform` | 84.38% | Work in progress |
| `0x0047aff0` | `EvaluateSquareWaveform` | 67.92% | Work in progress |
| `0x0047b090` | `EvaluateRisingWaveform` | 81.82% | Work in progress |
| `0x0047b0f0` | `EvaluateFallingWaveform` | 81.82% | Work in progress |
| `0x0047b150` | `EvaluateNoisySineWaveform` | 65.71% | Work in progress |
| `0x0047b210` | `$CRT_CPP_Initializer(1054)` | 100.00% | Verified exact |
| `0x0047b220` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0047b230` | `EffectRandomVectors::EffectRandomVectors` | 100.00% | Verified exact |
| `0x0047b260` | `EffectRandomVectors::Update` | 39.81% | Work in progress |
| `0x0047b400` | `GenerateFoyerSceneRandomVector` | 11.01% | Work in progress |
| `0x0047b4f0` | `$CRT_CPP_Initializer(1056)` | 100.00% | Verified exact |
| `0x0047b500` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0047b520` | `InitializeFoyerDefaultBodypartName` | 54.55% | Work in progress |
| `0x0047b530` | `$CRT_CPP_Initializer(1060)` | 100.00% | Verified exact |
| `0x0047b540` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0047b560` | `$CRT_CPP_Initializer(1062)` | 100.00% | Verified exact |
| `0x0047b570` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0047b590` | `GetFoyerAssetCache` | 89.66% | Work in progress |
| `0x0047b5d0` | `FoyerAssetCacheExitCallback` | 100.00% | Verified exact |
| `0x0047b5e0` | `ResetFoyerAssetCache` | 9.09% | Work in progress |
| `0x0047b610` | `AcquireFoyerAsset` | 55.56% | Work in progress |
| `0x0047b670` | `ReleaseFoyerAsset` | 11.76% | Work in progress |
| `0x0047b7b0` | `InitializeSparkyCharacterVisualTemplate` | 100.00% | Verified exact |
| `0x0047b7d0` | `LoadSparkyFoyerAsset` | 14.14% | Work in progress |
| `0x0047b8f0` | `LoadDefaultSizeFoyerAsset` | 16.00% | Work in progress |
| `0x0047b970` | `InitializeRigelCharacterVisualTemplate` | 100.00% | Verified exact |
| `0x0047b990` | `LoadRigelFoyerAsset` | 24.78% | Work in progress |
| `0x0047bac0` | `InitializeRocketRacerCharacterVisualTemplate` | 100.00% | Verified exact |
| `0x0047bae0` | `ActorFactoryNewRocketRacer` | 15.84% | Work in progress |
| `0x0047bc10` | `InitializePlayerFoyerTemplate` | 25.50% | Work in progress |
| `0x0047bdf0` | `LoadPlayerFoyerAsset` | 19.51% | Work in progress |
| `0x0047be50` | `InitializeIntroCharacterVisualTemplate` | 100.00% | Verified exact |
| `0x0047be70` | `ActorFactoryNewSanister` | 15.84% | Work in progress |
| `0x0047bf90` | `$CRT_CPP_Initializer(1074)` | 100.00% | Verified exact |
| `0x0047bfa0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0047bfb0` | `$CRT_CPP_Initializer(1076)` | 100.00% | Verified exact |
| `0x0047bfc0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0047bfd0` | `$CRT_CPP_Initializer(1078)` | 100.00% | Verified exact |
| `0x0047bfe0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0047c000` | `$CRT_CPP_Initializer(1080)` | 100.00% | Verified exact |
| `0x0047c010` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0047c030` | `$CRT_CPP_Initializer(1082)` | 100.00% | Verified exact |
| `0x0047c040` | `Static initializer for g_foyerAnimationTickScale` | 100.00% | Verified exact |
| `0x0047c060` | `InitializeFoyerSceneEvent` | 85.71% | Work in progress |
| `0x0047c090` | `InitializeFoyerSceneEventState` | 44.98% | Work in progress |
| `0x0047c1f0` | `ReleaseFoyerSceneEventState` | 31.91% | Work in progress |
| `0x0047c260` | `SetFoyerSceneEventTarget` | 100.00% | Verified exact |
| `0x0047c270` | `SetFoyerSceneEventReady` | 100.00% | Verified exact |
| `0x0047c280` | `StartFoyerSceneActor` | 67.05% | Work in progress |
| `0x0047c370` | `ResetFoyerSceneEvent` | 62.50% | Work in progress |
| `0x0047c3d0` | `UpdateFoyerSceneEntry` | 24.71% | Work in progress |
| `0x0047c780` | `SetFoyerSceneEventAnimation` | 38.93% | Work in progress |
| `0x0047c870` | `SetFoyerSceneEventFaceState` | 100.00% | Verified exact |
| `0x0047c900` | `ClearFoyerSceneEventAttachment` | 70.97% | Work in progress |
| `0x0047c930` | `ResetFoyerSceneEventResetTarget` | 100.00% | Verified exact |
| `0x0047c940` | `SetFoyerSceneEventPosition` | 28.57% | Work in progress |
| `0x0047c970` | `SetFoyerSceneEventOrientation` | 57.78% | Work in progress |
| `0x0047c9c0` | `AttachFoyerSceneEventTarget` | 35.71% | Work in progress |
| `0x0047ca00` | `BindFoyerScenePodiumActor` | 93.83% | Work in progress |
| `0x0047ca60` | `$CRT_CPP_Initializer(1084)` | 100.00% | Verified exact |
| `0x0047ca70` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0047ca80` | `$CRT_CPP_Initializer(1086)` | 100.00% | Verified exact |
| `0x0047ca90` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0047caa0` | `$CRT_CPP_Initializer(1088)` | 100.00% | Verified exact |
| `0x0047cab0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0047cad0` | `$CRT_CPP_Initializer(1090)` | 100.00% | Verified exact |
| `0x0047cae0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0047cb00` | `$CRT_CPP_Initializer(1092)` | 100.00% | Verified exact |
| `0x0047cb10` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0047cb30` | `$CRT_CPP_Initializer(1094)` | 100.00% | Verified exact |
| `0x0047cb40` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0047cb60` | `GetFoyerSceneTokenId` | 52.63% | Work in progress |
| `0x0047cc30` | `$CRT_CPP_Initializer(1096)` | 100.00% | Verified exact |
| `0x0047cc40` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0047cc50` | `$CRT_CPP_Initializer(1098)` | 100.00% | Verified exact |
| `0x0047cc60` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0047cc70` | `$CRT_CPP_Initializer(1100)` | 100.00% | Verified exact |
| `0x0047cc80` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0047cca0` | `$CRT_CPP_Initializer(1102)` | 100.00% | Verified exact |
| `0x0047ccb0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0047ccd0` | `AppendFoyerSceneAction` | 100.00% | Verified exact |
| `0x0047cd00` | `EventListBuild` | 37.89% | Work in progress |
| `0x0047cee0` | `IsFoyerSceneParserAtEnd` | 88.10% | Work in progress |
| `0x0047cf50` | `ParseFoyerSceneObjectReference` | 42.42% | Work in progress |
| `0x0047cfa0` | `ParseFoyerSceneNumber` | 35.29% | Work in progress |
| `0x0047cfd0` | `ParseFoyerSceneInteger` | 23.53% | Work in progress |
| `0x0047d000` | `ParseFoyerSceneAssetType` | 44.44% | Work in progress |
| `0x0047d040` | `ParseFoyerSceneVector3` | 100.00% | Verified exact |
| `0x0047d070` | `FindFoyerSceneEventIndex` | 60.47% | Work in progress |
| `0x0047d0b0` | `FindNextFoyerActionTime` | 33.85% | Work in progress |
| `0x0047d100` | `ParseFoyerSceneActorBlock` | 11.24% | Work in progress |
| `0x0047d420` | `ParseFoyerSceneCinematicBlock` | 28.65% | Work in progress |
| `0x0047d650` | `ParseFoyerSceneGlobalBlock` | 16.09% | Work in progress |
| `0x0047d8e0` | `ParseFoyerSceneSetSoundBlock` | 66.26% | Work in progress |
| `0x0047db60` | `ParseFoyerSceneSoundBlock` | 33.78% | Work in progress |
| `0x0047dc30` | `ParseFoyerSceneSubtitleBlock` | 20.75% | Work in progress |
| `0x0047dce0` | `ParseFoyerSceneTimeBlock` | 100.00% | Verified exact |
| `0x0047dcf0` | `ParseFoyerSceneYesNoBlock` | 25.00% | Work in progress |
| `0x0047dd40` | `ParseFoyerSceneSavePositionsBlock` | 25.00% | Work in progress |
| `0x0047de80` | `ParseFoyerSceneEffectBlock` | 36.92% | Work in progress |
| `0x0047dee0` | `ParseFoyerSceneMobileBlock` | 17.65% | Work in progress |
| `0x0047e020` | `ParseFoyerSceneJibberBlock` | 42.31% | Work in progress |
| `0x0047e080` | `ParseFoyerSceneRenderSleepBlock` | 45.90% | Work in progress |
| `0x0047e0e0` | `ParseFoyerSceneSparkyMenuBlock` | 25.00% | Work in progress |
| `0x0047e140` | `InitializeControllerSceneAngularFrequency` | 100.00% | Verified exact |
| `0x0047e150` | `$CRT_CPP_Initializer(1106)` | 100.00% | Verified exact |
| `0x0047e160` | `Static initializer for g_controllerSceneSoundTemplate` | 100.00% | Verified exact |
| `0x0047e280` | `$CRT_CPP_Initializer(1108)` | 100.00% | Verified exact |
| `0x0047e290` | `Static initializer for g_controllerSceneObjectTemplate` | 100.00% | Verified exact |
| `0x0047e2f0` | `ControllerSceneObject::ControllerSceneObject` | 100.00% | Verified exact |
| `0x0047e330` | `DestroyControllerSceneObject` | 100.00% | Verified exact |
| `0x0047e350` | `ControllerSceneObject::Destruct` | 100.00% | Verified exact |
| `0x0047e360` | `GetControllerSceneObject` | 100.00% | Verified exact |
| `0x0047e3b0` | `ResetControllerInputState` | 92.31% | Work in progress |
| `0x0047e3e0` | `InitializeControllerSceneObject` | 23.26% | Work in progress |
| `0x0047e620` | `RemoveControllerSceneObject` | 100.00% | Verified exact |
| `0x0047e680` | `UpdateControllerSceneObject` | 33.93% | Work in progress |
| `0x0047e770` | `SetFoyerSceneInputAnimationState` | 46.15% | Work in progress |
| `0x0047e7d0` | `$CRT_CPP_Initializer(1110)` | 100.00% | Verified exact |
| `0x0047e7e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0047e7f0` | `$CRT_CPP_Initializer(1112)` | 100.00% | Verified exact |
| `0x0047e800` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0047e810` | `$CRT_CPP_Initializer(1114)` | 100.00% | Verified exact |
| `0x0047e820` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0047e840` | `$CRT_CPP_Initializer(1116)` | 100.00% | Verified exact |
| `0x0047e850` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0047e870` | `$CRT_CPP_Initializer(1118)` | 100.00% | Verified exact |
| `0x0047e880` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x0047e8a0` | `$CRT_CPP_Initializer(1120)` | 100.00% | Verified exact |
| `0x0047e8b0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0047e8d0` | `ScriptTrigger::ScriptTrigger` | 82.02% | Work in progress |
| `0x0047e9d0` | `InitializeScriptTrigger` | 62.50% | Work in progress |
| `0x0047ea80` | `RemoveScriptTrigger` | 100.00% | Work in progress |
| `0x0047ec70` | `ScriptTrigger::Activate` | 49.28% | Work in progress |
| `0x0047edd0` | `$CRT_CPP_Initializer(1122)` | 100.00% | Verified exact |
| `0x0047ede0` | `$CRT_CPP_Initializer(1123)` | 80.00% | Reviewed near match |
| `0x0047ef00` | `$CRT_CPP_Initializer(1134)` | 100.00% | Verified exact |
| `0x0047ef10` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x0047ef30` | `$CRT_CPP_Initializer(1136)` | 100.00% | Verified exact |
| `0x0047ef40` | `$CRT_CPP_Initializer(1137)` | 42.42% | Reviewed near match |
| `0x0047efa0` | `FoyerSceneResource::FoyerSceneResource` | 26.98% | Work in progress |
| `0x0047f080` | `FoyerSceneResourceDestroy` | 86.96% | Work in progress |
| `0x0047f0b0` | `FoyerSceneResourceInitialize` | 40.37% | Work in progress |
| `0x0047f320` | `FoyerSceneResourceExitCallback` | 100.00% | Verified exact |
| `0x0047f330` | `EventListShutDownObject` | 66.27% | Work in progress |
| `0x0047f420` | `FoyerSceneResourceUpdate` | 81.82% | Work in progress |
| `0x0047f4b0` | `UpdateFoyerSceneTransition` | 15.26% | Work in progress |
| `0x0047f630` | `UpdateFoyerSceneFade` | 61.02% | Work in progress |
| `0x0047f6a0` | `UpdateFoyerSceneHold` | 85.71% | Work in progress |
| `0x0047f6e0` | `CompletePendingFoyerSceneActions` | 74.42% | Work in progress |
| `0x0047f730` | `DispatchDueFoyerSceneActions` | 73.97% | Work in progress |
| `0x0047f820` | `FindOrCreateFoyerSceneResource` | 38.04% | Work in progress |
| `0x0047f910` | `ReleaseFoyerSceneResource` | 31.17% | Work in progress |
| `0x0047f990` | `FindFoyerSceneResource` | 20.00% | Work in progress |
| `0x0047fa00` | `LoadFoyerScene` | 67.28% | Work in progress |
| `0x0047fb70` | `CompleteFoyerSceneTransition` | 42.15% | Work in progress |
| `0x0047fd10` | `ActivateFoyerSceneEvents` | 65.26% | Work in progress |
| `0x0047fda0` | `ResetFoyerSceneSelection` | 26.09% | Work in progress |
| `0x0047fe00` | `UpdateFoyerSceneEvents` | 89.80% | Work in progress |
| `0x0047fe40` | `InvokeFoyerSceneInputAction` | 70.59% | Work in progress |
| `0x0047fe60` | `UpdateFoyerSceneInputMode` | 40.74% | Work in progress |
| `0x0047ff90` | `SetFoyerSceneAnimationMode` | 29.23% | Work in progress |
| `0x00480060` | `StartFoyerSceneQuestion` | 80.95% | Work in progress |
| `0x004800f0` | `SetSparkyMenuMode` | 80.95% | Work in progress |
| `0x00480140` | `ApplyFoyerSceneActionParameters` | 50.85% | Work in progress |
| `0x004801a0` | `GetFoyerSceneEventObject` | 100.00% | Verified exact |
| `0x004801c0` | `IsFoyerSceneRunning` | 45.45% | Work in progress |
| `0x004801e0` | `GetFoyerSceneTriggerObject` | 100.00% | Work in progress |
| `0x00480210` | `ShiftFoyerActionTimes` | 44.00% | Work in progress |
| `0x00480270` | `ScaleFoyerActionTimes` | 80.00% | Work in progress |
| `0x00480300` | `FindFoyerActionAtOrAfter` | 100.00% | Verified exact |
| `0x00480340` | `StartFoyerControllerRunLoop` | 50.00% | Work in progress |
| `0x00480360` | `$CRT_CPP_Initializer(1138)` | 100.00% | Verified exact |
| `0x00480370` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00480380` | `$CRT_CPP_Initializer(1140)` | 100.00% | Verified exact |
| `0x00480390` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x004803a0` | `$CRT_CPP_Initializer(1142)` | 100.00% | Verified exact |
| `0x004803b0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x004803d0` | `$CRT_CPP_Initializer(1144)` | 100.00% | Verified exact |
| `0x004803e0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00480400` | `InitializeFoyerSceneAction0` | 7.41% | Work in progress |
| `0x00480430` | `UpdateFoyerSceneInputAction` | 100.00% | Verified exact |
| `0x00480440` | `InitializeFoyerCinematicRecord` | 0.00% | Work in progress |
| `0x00480480` | `InitializeFoyerSceneAction1` | 16.13% | Work in progress |
| `0x00480540` | `UpdateFoyerSceneTaskSourceAction` | 22.86% | Work in progress |
| `0x004805d0` | `PrepareFoyerSceneTaskSourceAction` | 35.90% | Work in progress |
| `0x004806f0` | `CreateFoyerActionFixedTarget` | 37.24% | Work in progress |
| `0x004807d0` | `CreateFoyerActionPath` | 62.50% | Work in progress |
| `0x00480800` | `CinematicEventShutdown` | 59.46% | Work in progress |
| `0x00480860` | `CinematicEventStretch` | 100.00% | Verified exact |
| `0x00480880` | `InitializeFoyerSceneAction2` | 29.79% | Work in progress |
| `0x004808d0` | `PrepareFoyerSceneSubtitleAction` | 75.32% | Work in progress |
| `0x004809b0` | `UpdateFoyerSceneSubtitleAction` | 96.30% | Work in progress |
| `0x004809e0` | `InitializeFoyerSceneAction3` | 27.45% | Work in progress |
| `0x00480a30` | `UpdateFoyerSceneAnimationAction` | 94.74% | Work in progress |
| `0x00480a50` | `ScaleFoyerSceneAction3` | 100.00% | Verified exact |
| `0x00480a70` | `InitializeFoyerSceneAction4` | 5.41% | Work in progress |
| `0x00480ab0` | `UpdateFoyerSceneFaceAction` | 93.33% | Work in progress |
| `0x00480ad0` | `ScaleFoyerSceneAction4` | 100.00% | Verified exact |
| `0x00480ae0` | `InitializeFoyerSceneAction5` | 6.45% | Work in progress |
| `0x00480b20` | `UpdateFoyerScenePositionAction` | 58.06% | Work in progress |
| `0x00480b50` | `InitializeFoyerSceneAction6` | 6.45% | Work in progress |
| `0x00480b90` | `UpdateFoyerSceneAttachmentAction` | 100.00% | Verified exact |
| `0x00480ba0` | `InitializeFoyerSceneAction7` | 14.63% | Work in progress |
| `0x00480bf0` | `UpdateFoyerSceneTargetOffsetAction` | 93.33% | Work in progress |
| `0x00480c10` | `InitializeFoyerSceneAction8` | 11.76% | Work in progress |
| `0x00480c50` | `InitializeFoyerSceneAction9` | 7.41% | Work in progress |
| `0x00480ca0` | `InitializeFoyerSceneAction10` | 11.76% | Work in progress |
| `0x00480cf0` | `InitializeFoyerSceneAction12` | 6.45% | Work in progress |
| `0x00480d40` | `InitializeFoyerSceneAction14` | 5.41% | Work in progress |
| `0x00480db0` | `ScaleFoyerSceneAction14` | 100.00% | Verified exact |
| `0x00480dc0` | `InitializeFoyerSceneAction13` | 6.45% | Work in progress |
| `0x00480e50` | `InitializeFoyerSceneAction17` | 7.41% | Work in progress |
| `0x00480e90` | `InitializeFoyerSceneAction18` | 6.45% | Work in progress |
| `0x00480f40` | `InitializeFoyerSceneAction11` | 7.41% | Work in progress |
| `0x00480f90` | `InitializeFoyerSceneAction19` | 11.76% | Work in progress |
| `0x00480fd0` | `InitializeFoyerSceneAction15` | 6.45% | Work in progress |
| `0x00481020` | `$CRT_CPP_Initializer(1146)` | 100.00% | Verified exact |
| `0x00481030` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00481040` | `$CRT_CPP_Initializer(1148)` | 100.00% | Verified exact |
| `0x00481050` | `Static initializer for g_weaponTemplate` | 100.00% | Verified exact |
| `0x004813c0` | `LegoWeapon::ConstructWeapon` | 91.43% | Work in progress |
| `0x00481410` | `InitializeWeapon` | 100.00% | Verified exact |
| `0x00481450` | `LegoWeapon::SleepWeaponCollision` | 100.00% | Verified exact |
| `0x00481460` | `LegoWeapon::WakeWeaponCollision` | 100.00% | Verified exact |
| `0x00481470` | `UpdateWeapon` | 85.71% | Work in progress |
| `0x004814b0` | `FireWeapon` | 70.59% | Work in progress |
| `0x004814f0` | `FUN_004814f0` | 100.00% | Verified exact |
| `0x00481500` | `StopWeapon` | 100.00% | Verified exact |
| `0x00481540` | `TakeWeaponFromOwner` | 73.68% | Work in progress |
| `0x00481570` | `GiveWeaponToOwner` | 100.00% | Verified exact |
| `0x004815a0` | `$CRT_CPP_Initializer(1152)` | 100.00% | Verified exact |
| `0x004815b0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004815c0` | `$CRT_CPP_Initializer(1154)` | 100.00% | Verified exact |
| `0x004815d0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x004815e0` | `$CRT_CPP_Initializer(1156)` | 100.00% | Verified exact |
| `0x004815f0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00481610` | `$CRT_CPP_Initializer(1158)` | 100.00% | Verified exact |
| `0x00481620` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00481640` | `$CRT_CPP_Initializer(1160)` | 100.00% | Verified exact |
| `0x00481650` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00481670` | `$CRT_CPP_Initializer(1162)` | 100.00% | Verified exact |
| `0x00481680` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x004816a0` | `$CRT_CPP_Initializer(1164)` | 100.00% | Verified exact |
| `0x004816b0` | `Static initializer for g_bloodhoundLiftDeceleration` | 100.00% | Verified exact |
| `0x004816d0` | `$CRT_CPP_Initializer(1166)` | 100.00% | Verified exact |
| `0x004816e0` | `Static initializer for g_bloodhoundVolumeDelay` | 100.00% | Verified exact |
| `0x00481700` | `$CRT_CPP_Initializer(1168)` | 100.00% | Verified exact |
| `0x00481710` | `Static initializer for g_bloodhoundFlareOffset` | 100.00% | Verified exact |
| `0x00481730` | `$CRT_CPP_Initializer(1170)` | 100.00% | Verified exact |
| `0x00481740` | `Static initializer for g_bloodhoundBurstColor` | 100.00% | Verified exact |
| `0x00481750` | `$CRT_CPP_Initializer(1172)` | 100.00% | Verified exact |
| `0x00481760` | `Static initializer for g_weaponTemplate0x4f0` | 100.00% | Verified exact |
| `0x00481910` | `ConstructWeapon0x4f0` | 20.00% | Work in progress |
| `0x004819f0` | `WeaponBloodhoundInitialiseObject` | 51.26% | Work in progress |
| `0x00482100` | `RemoveWeaponBloodhound` | 47.37% | Work in progress |
| `0x00482380` | `StopWeaponBloodhound` | 84.38% | Work in progress |
| `0x004827c0` | `SelectBloodhoundTarget` | 57.89% | Work in progress |
| `0x004828f0` | `ApplyWeaponBloodhoundForces` | 100.00% | Verified exact |
| `0x004829a0` | `IntegrateWeaponBloodhoundMotion` | 46.96% | Work in progress |
| `0x00482b00` | `DrawWeaponBloodhound` | 30.93% | Work in progress |
| `0x00482de0` | `FollowBloodhoundRoute` | 54.14% | Work in progress |
| `0x00483030` | `HomeBloodhound` | 65.52% | Work in progress |
| `0x00483110` | `WeaponBloodhound::SteerBloodhound` | 48.43% | Work in progress |
| `0x00483530` | `$CRT_CPP_Initializer(1174)` | 100.00% | Verified exact |
| `0x00483540` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00483550` | `$CRT_CPP_Initializer(1176)` | 100.00% | Verified exact |
| `0x00483560` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00483570` | `$CRT_CPP_Initializer(1178)` | 100.00% | Verified exact |
| `0x00483580` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x004835a0` | `$CRT_CPP_Initializer(1180)` | 100.00% | Verified exact |
| `0x004835b0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x004835d0` | `$CRT_CPP_Initializer(1182)` | 100.00% | Verified exact |
| `0x004835e0` | `Static initializer for g_corkscrewSpinnerTemplate` | 100.00% | Verified exact |
| `0x004836d0` | `$CRT_CPP_Initializer(1184)` | 100.00% | Verified exact |
| `0x004836e0` | `Static initializer for g_corkscrewDrillTemplate` | 100.00% | Verified exact |
| `0x00483870` | `$CRT_CPP_Initializer(1186)` | 100.00% | Verified exact |
| `0x00483880` | `Static initializer for g_weaponCorkscrewTemplate` | 100.00% | Verified exact |
| `0x00483a50` | `ConstructWeaponCorkscrew` | 17.78% | Work in progress |
| `0x00483ae0` | `DestroyWeaponCorkscrew` | 100.00% | Verified exact |
| `0x00483b00` | `WeaponCorkscrew::Destruct` | 100.00% | Verified exact |
| `0x004845b0` | `RemoveWeaponCorkscrew` | 66.14% | Work in progress |
| `0x00484960` | `StopWeaponCorkscrew` | 56.74% | Work in progress |
| `0x00485110` | `DrawWeaponCorkscrew` | 50.00% | Work in progress |
| `0x00485160` | `UpdateCorkscrewFurrow` | 47.52% | Work in progress |
| `0x00485240` | `EndCorkscrewFurrow` | 100.00% | Verified exact |
| `0x00485270` | `ResetCorkscrewTrail` | 61.82% | Work in progress |
| `0x004852e0` | `UpdateCorkscrewTrail` | 60.19% | Work in progress |
| `0x00485a10` | `$CRT_CPP_Initializer(1188)` | 100.00% | Verified exact |
| `0x00485a20` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00485a30` | `$CRT_CPP_Initializer(1190)` | 100.00% | Verified exact |
| `0x00485a40` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00485a50` | `$CRT_CPP_Initializer(1192)` | 100.00% | Verified exact |
| `0x00485a60` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00485a80` | `$CRT_CPP_Initializer(1194)` | 100.00% | Verified exact |
| `0x00485a90` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00485ac0` | `FUN_00485ac0` | 100.00% | Verified exact |
| `0x00485ad0` | `$CRT_CPP_Initializer(1198)` | 100.00% | Verified exact |
| `0x00485ae0` | `Static initializer for g_weaponTemplate0x9f8` | 100.00% | Verified exact |
| `0x00485c90` | `ConstructWeapon0x9f8` | 18.18% | Work in progress |
| `0x00485d40` | `WeaponIcespikesInitialiseObject` | 30.22% | Work in progress |
| `0x00485f90` | `RemoveWeaponWithTexture` | 100.00% | Verified exact |
| `0x00485fb0` | `FireIceSpikes` | 97.37% | Work in progress |
| `0x00486030` | `StopIceSpikes` | 100.00% | Verified exact |
| `0x00486080` | `UpdateIceSpikes` | 41.30% | Work in progress |
| `0x00486510` | `WeaponIcespikes::PlaceIceSpikes` | 51.14% | Work in progress |
| `0x00486700` | `ShatterIceSpikes` | 29.53% | Work in progress |
| `0x00486a90` | `$CRT_CPP_Initializer(1200)` | 100.00% | Verified exact |
| `0x00486aa0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00486ab0` | `$CRT_CPP_Initializer(1202)` | 100.00% | Verified exact |
| `0x00486ac0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00486ad0` | `$CRT_CPP_Initializer(1204)` | 100.00% | Verified exact |
| `0x00486ae0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00486b00` | `$CRT_CPP_Initializer(1206)` | 100.00% | Verified exact |
| `0x00486b10` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00486b30` | `$CRT_CPP_Initializer(1208)` | 100.00% | Verified exact |
| `0x00486b40` | `Static initializer for g_nemesisInverseReach` | 100.00% | Verified exact |
| `0x00486b60` | `$CRT_CPP_Initializer(1210)` | 100.00% | Verified exact |
| `0x00486b70` | `Static initializer for g_nemesisRingStep` | 100.00% | Verified exact |
| `0x00486b90` | `ConstructWeapon0x45a8` | 10.53% | Work in progress |
| `0x00486c60` | `WeaponNemesisInitialiseObject` | 38.57% | Work in progress |
| `0x00487690` | `RemoveWeaponNemesis` | 32.94% | Work in progress |
| `0x00487860` | `StopWeaponNemesis` | 100.00% | Verified exact |
| `0x004888a0` | `$CRT_CPP_Initializer(1212)` | 100.00% | Verified exact |
| `0x004888b0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004888c0` | `$CRT_CPP_Initializer(1214)` | 100.00% | Verified exact |
| `0x004888d0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x004888e0` | `$CRT_CPP_Initializer(1216)` | 100.00% | Verified exact |
| `0x004888f0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00488910` | `$CRT_CPP_Initializer(1218)` | 100.00% | Verified exact |
| `0x00488920` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00488950` | `InitializeOilslickRadiusSquared` | 100.00% | Verified exact |
| `0x00488970` | `ConstructWeapon0x220` | 27.59% | Work in progress |
| `0x004889f0` | `WeaponOilslickInitialiseObject` | 55.36% | Work in progress |
| `0x00488b20` | `FireOilslick` | 92.59% | Work in progress |
| `0x00488b70` | `StopOilslick` | 100.00% | Verified exact |
| `0x00488bb0` | `UpdateOilslick` | 60.34% | Work in progress |
| `0x00488d90` | `WeaponOilslick::PlaceOilslick` | 56.72% | Work in progress |
| `0x00489080` | `$CRT_CPP_Initializer(1224)` | 100.00% | Verified exact |
| `0x00489090` | `Static initializer for g_powerupBrickTemplate` | 100.00% | Verified exact |
| `0x00489220` | `ConstructWeaponPickupObject` | 90.91% | Work in progress |
| `0x00489260` | `DestroyWeaponPickup` | 100.00% | Verified exact |
| `0x00489280` | `DestructWeaponPickup` | 100.00% | Verified exact |
| `0x004895b0` | `RemoveWeaponPickup` | 96.30% | Work in progress |
| `0x00489600` | `UpdateWeaponPickup` | 77.06% | Work in progress |
| `0x004896e0` | `SetWeaponPickupState` | 57.92% | Work in progress |
| `0x00489850` | `PlayWeaponPickupSound` | 100.00% | Verified exact |
| `0x004898a0` | `WeaponPickup::MoveWeaponPickupBrick` | 35.79% | Work in progress |
| `0x00489970` | `IgnoreAIObjectSleeping` | 100.00% | Verified exact |
| `0x00489980` | `DrawWeaponPickup` | 100.00% | Verified exact |
| `0x004899a0` | `$CRT_CPP_Initializer(1226)` | 100.00% | Verified exact |
| `0x004899b0` | `Static initializer for g_weaponPickupFactoryRegistration` | 100.00% | Verified exact |
| `0x00489a10` | `$CRT_CPP_Initializer(1228)` | 100.00% | Verified exact |
| `0x00489a20` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00489a30` | `$CRT_CPP_Initializer(1230)` | 100.00% | Verified exact |
| `0x00489a40` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00489a50` | `$CRT_CPP_Initializer(1232)` | 100.00% | Verified exact |
| `0x00489a60` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00489a80` | `$CRT_CPP_Initializer(1234)` | 100.00% | Verified exact |
| `0x00489a90` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00489ab0` | `$CRT_CPP_Initializer(1236)` | 100.00% | Verified exact |
| `0x00489ac0` | `Static initializer for g_shockwaveHitInterval` | 100.00% | Verified exact |
| `0x00489ae0` | `ConstructWeaponShockwave` | 100.00% | Verified exact |
| `0x0048a1e0` | `RemoveWeaponShockwave` | 100.00% | Verified exact |
| `0x0048a2b0` | `StopWeaponShockwave` | 100.00% | Verified exact |
| `0x0048a730` | `HitRacersWithShockwave` | 45.78% | Work in progress |
| `0x0048ab40` | `ShutdownShockwaveRing` | 89.80% | Work in progress |
| `0x0048ab80` | `ShockwaveRing::FillVertices` | 89.09% | Work in progress |
| `0x0048ad00` | `QueueShockwaveRingDraw` | 67.29% | Work in progress |
| `0x0048ada0` | `GetShockwaveRingFade` | 100.00% | Verified exact |
| `0x0048ae20` | `StartShockwaveSnowCloud` | 24.03% | Work in progress |
| `0x0048b0c0` | `FUN_0048b0c0` | 100.00% | Verified exact |
| `0x0048b0d0` | `UpdateShockwaveSnowCloud` | 45.73% | Work in progress |
| `0x0048b2e0` | `QueueShockwaveSnowCloudDraw` | 92.31% | Work in progress |
| `0x0048b440` | `ShutdownShockwaveSnowCloud` | 100.00% | Verified exact |
| `0x0048b490` | `$CRT_CPP_Initializer(1238)` | 100.00% | Verified exact |
| `0x0048b4a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0048b4b0` | `$CRT_CPP_Initializer(1240)` | 100.00% | Verified exact |
| `0x0048b4c0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0048b4d0` | `$CRT_CPP_Initializer(1242)` | 100.00% | Verified exact |
| `0x0048b4e0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0048b500` | `$CRT_CPP_Initializer(1244)` | 100.00% | Verified exact |
| `0x0048b510` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0048b530` | `$CRT_CPP_Initializer(1246)` | 100.00% | Verified exact |
| `0x0048b540` | `Static initializer for g_weaponSlizerTemplate` | 100.00% | Verified exact |
| `0x0048b710` | `$CRT_CPP_Initializer(1248)` | 100.00% | Verified exact |
| `0x0048b720` | `Static initializer for g_slizerSpinRate` | 100.00% | Verified exact |
| `0x0048b740` | `$CRT_CPP_Initializer(1250)` | 100.00% | Verified exact |
| `0x0048b750` | `Static initializer for g_slizerLaunchOffset` | 100.00% | Verified exact |
| `0x0048b770` | `$CRT_CPP_Initializer(1252)` | 100.00% | Verified exact |
| `0x0048b780` | `Static initializer for g_slizerSparkColor` | 100.00% | Verified exact |
| `0x0048b790` | `$CRT_CPP_Initializer(1254)` | 100.00% | Verified exact |
| `0x0048b7a0` | `Static initializer for g_slizerSpeedDrop` | 100.00% | Verified exact |
| `0x0048b7c0` | `$CRT_CPP_Initializer(1256)` | 100.00% | Verified exact |
| `0x0048b7d0` | `Static initializer for g_slizerSlowdownTime` | 100.00% | Verified exact |
| `0x0048b7f0` | `$CRT_CPP_Initializer(1258)` | 100.00% | Verified exact |
| `0x0048b800` | `Static initializer for g_slizerSlowdownRate` | 100.00% | Verified exact |
| `0x0048b820` | `$CRT_CPP_Initializer(1260)` | 100.00% | Verified exact |
| `0x0048b830` | `Static initializer for g_slizerLaunchImpulse` | 100.00% | Verified exact |
| `0x0048b850` | `ConstructWeaponSlizer` | 14.29% | Work in progress |
| `0x0048ba20` | `RemoveWeaponSlizer` | 37.29% | Work in progress |
| `0x0048bb00` | `LaunchWeaponSlizer` | 54.39% | Work in progress |
| `0x0048bee0` | `GetWeaponSlizerLaunchAngle` | 100.00% | Verified exact |
| `0x0048c540` | `ApplyWeaponSlizerForces` | 17.91% | Work in progress |
| `0x0048c740` | `IntegrateWeaponSlizerMotion` | 51.95% | Work in progress |
| `0x0048c880` | `WeaponSlizerLifecycleContact` | 37.97% | Work in progress |
| `0x0048c910` | `AllocateWeaponSlizerParticles` | 29.27% | Work in progress |
| `0x0048c9f0` | `ResetWeaponSlizerTrail` | 100.00% | Verified exact |
| `0x0048ca20` | `FreeWeaponSlizerParticles` | 100.00% | Verified exact |
| `0x0048ca50` | `UpdateWeaponSlizerTrail` | 45.01% | Work in progress |
| `0x0048ce50` | `$CRT_CPP_Initializer(1264)` | 100.00% | Verified exact |
| `0x0048ce60` | `Static initializer for g_slizerFlySound` | 100.00% | Verified exact |
| `0x0048cf80` | `$CRT_CPP_Initializer(1266)` | 100.00% | Verified exact |
| `0x0048cf90` | `Static initializer for g_slizerBounceSound` | 100.00% | Verified exact |
| `0x0048d0b0` | `$CRT_CPP_Initializer(1268)` | 100.00% | Verified exact |
| `0x0048d0c0` | `Static initializer for g_slizerFireSound` | 100.00% | Verified exact |
| `0x0048d1e0` | `$CRT_CPP_Initializer(1270)` | 100.00% | Verified exact |
| `0x0048d1f0` | `Static initializer for g_slizerExplodeSound` | 100.00% | Verified exact |
| `0x0048d310` | `WeaponSlizerLoadSounds` | 64.15% | Work in progress |
| `0x0048d3e0` | `RemoveWeaponSlizerSounds` | 100.00% | Verified exact |
| `0x0048d400` | `$CRT_CPP_Initializer(1272)` | 100.00% | Verified exact |
| `0x0048d410` | `Static initializer for g_diskSensorTemplate` | 100.00% | Verified exact |
| `0x0048d590` | `ConstructDiskSensor` | 90.32% | Work in progress |
| `0x0048d5c0` | `DestroyDiskSensor` | 100.00% | Verified exact |
| `0x0048d5e0` | `DiskSensor::Destruct` | 100.00% | Verified exact |
| `0x0048d830` | `DiskSensor::ResetDiskSensorHit` | 100.00% | Verified exact |
| `0x0048d880` | `GetDiskSensorHit` | 86.36% | Work in progress |
| `0x0048d8d0` | `PlaceDiskSensor` | 57.50% | Work in progress |
| `0x0048da40` | `DestroyFoyerLifecycleOwner` | 0.00% | Work in progress |
| `0x0048da50` | `$CRT_CPP_Initializer(1274)` | 100.00% | Verified exact |
| `0x0048da60` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0048da70` | `$CRT_CPP_Initializer(1276)` | 100.00% | Verified exact |
| `0x0048da80` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0048da90` | `$CRT_CPP_Initializer(1278)` | 100.00% | Verified exact |
| `0x0048daa0` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0048dac0` | `$CRT_CPP_Initializer(1280)` | 100.00% | Verified exact |
| `0x0048dad0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0048daf0` | `$CRT_CPP_Initializer(1282)` | 100.00% | Verified exact |
| `0x0048db00` | `Static initializer for g_stealthFadeInRate` | 100.00% | Verified exact |
| `0x0048db20` | `$CRT_CPP_Initializer(1284)` | 100.00% | Verified exact |
| `0x0048db30` | `Static initializer for g_stealthFadeOutRate` | 100.00% | Verified exact |
| `0x0048db50` | `ConstructWeapon0x1b0` | 100.00% | Verified exact |
| `0x0048dbb0` | `DestroyWeaponStealth` | 100.00% | Verified exact |
| `0x0048dbd0` | `DestructWeaponStealth` | 100.00% | Verified exact |
| `0x0048dfe0` | `RemoveWeaponStealth` | 100.00% | Verified exact |
| `0x0048e090` | `StopWeaponStealth` | 100.00% | Verified exact |
| `0x0048e360` | `BlendStealthAlpha` | 100.00% | Verified exact |
| `0x0048e3a0` | `WeaponStealthProcessMessage` | 58.06% | Work in progress |
| `0x0048e470` | `$CRT_CPP_Initializer(1286)` | 100.00% | Verified exact |
| `0x0048e480` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0048e490` | `$CRT_CPP_Initializer(1288)` | 100.00% | Verified exact |
| `0x0048e4a0` | `Static initializer for g_thunderBallSliceStep` | 100.00% | Verified exact |
| `0x0048e4c0` | `$CRT_CPP_Initializer(1290)` | 100.00% | Verified exact |
| `0x0048e4d0` | `Static initializer for g_thunderBallStackStep` | 100.00% | Verified exact |
| `0x0048e4f0` | `ConstructWeapon0x258` | 100.00% | Verified exact |
| `0x0048e510` | `KillSphereSupervisorAllocationSize` | 100.00% | Verified exact |
| `0x0048e530` | `DestroyWeaponThunderBall` | 100.00% | Verified exact |
| `0x0048e550` | `DestructWeaponThunderBall` | 100.00% | Verified exact |
| `0x0048e570` | `WeaponThunderBallInitialiseObject` | 42.28% | Work in progress |
| `0x0048efc0` | `RemoveWeaponThunderBall` | 100.00% | Verified exact |
| `0x0048f0d0` | `DeployWeaponThunderBall` | 53.06% | Work in progress |
| `0x0048f190` | `StopWeaponThunderBall` | 100.00% | Verified exact |
| `0x0048f1d0` | `UpdateWeaponThunderBall` | 52.66% | Work in progress |
| `0x0048f710` | `HitRacersInThunderBall` | 44.81% | Work in progress |
| `0x0048f850` | `FillThunderBallVertices` | 27.27% | Work in progress |
| `0x0048fd30` | `$CRT_CPP_Initializer(1292)` | 100.00% | Verified exact |
| `0x0048fd40` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0048fd50` | `$CRT_CPP_Initializer(1294)` | 100.00% | Verified exact |
| `0x0048fd60` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x0048fd70` | `$CRT_CPP_Initializer(1296)` | 100.00% | Verified exact |
| `0x0048fd80` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x0048fda0` | `$CRT_CPP_Initializer(1298)` | 100.00% | Verified exact |
| `0x0048fdb0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x0048fdd0` | `WeaponsManager::WeaponsManager` | 90.91% | Work in progress |
| `0x0048fe70` | `WeaponsManagerDestroy` | 100.00% | Verified exact |
| `0x0048fe90` | `WeaponsManager::~WeaponsManager` | 50.00% | Work in progress |
| `0x0048ff80` | `WeaponsManagerUpdate` | 64.29% | Work in progress |
| `0x004900a0` | `RegisterWeaponPickup` | 100.00% | Verified exact |
| `0x004900d0` | `WeaponsManager::GiveRacerRandomWeapon` | 100.00% | Verified exact |
| `0x00490100` | `WeaponsManager::GiveRacerWeapon` | 100.00% | Verified exact |
| `0x00490130` | `WeaponsManager::FindRacerWeapon` | 53.06% | Work in progress |
| `0x00490170` | `WeaponsManager::AddActiveWeapon` | 100.00% | Verified exact |
| `0x004901b0` | `WeaponsManager::RemoveActiveWeapon` | 75.41% | Work in progress |
| `0x00490210` | `WeaponsManager::ClearWeaponOwnerEntry` | 90.48% | Work in progress |
| `0x00490250` | `WeaponsManager::SetWeaponOwnerEntry` | 100.00% | Verified exact |
| `0x00490290` | `WeaponsManager::CreateAllWeapons` | 90.72% | Work in progress |
| `0x00490570` | `WeaponsManager::DestroyAllWeapons` | 100.00% | Verified exact |
| `0x004905a0` | `WeaponsManager::PickRandomWeaponForRacer` | 89.47% | Work in progress |
| `0x004906a0` | `WeaponsManager::GiveWeaponOfKind` | 100.00% | Verified exact |
| `0x004906f0` | `WeaponsManager::GetWeaponChances` | 97.56% | Work in progress |
| `0x004907f0` | `WeaponsManager::DeactivateAllWeapons` | 100.00% | Verified exact |
| `0x00490830` | `WeaponPickupBandRenderer::Initialize` | 35.29% | Work in progress |
| `0x00490dc0` | `WeaponPickupBandRenderer::Shutdown` | 100.00% | Verified exact |
| `0x004911e0` | `WeaponsManager::QueueWeaponPickupDraw` | 70.37% | Work in progress |
| `0x00491460` | `BonusPickupRenderer::Shutdown` | 100.00% | Verified exact |
| `0x004917c0` | `WeaponsManager::QueueBonusPickupDraw` | 74.51% | Work in progress |
| `0x00491800` | `$CRT_CPP_Initializer(1300)` | 100.00% | Verified exact |
| `0x00491810` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00491820` | `$CRT_CPP_Initializer(1302)` | 100.00% | Verified exact |
| `0x00491830` | `Static initializer for g_pitSurfaceContactEventName` | 100.00% | Verified exact |
| `0x00491840` | `$CRT_CPP_Initializer(1304)` | 100.00% | Verified exact |
| `0x00491850` | `Static initializer for g_hitPickupEventName` | 100.00% | Verified exact |
| `0x00491860` | `$CRT_CPP_Initializer(1306)` | 100.00% | Verified exact |
| `0x00491870` | `Static initializer for g_hitGoldenBrickEventName` | 100.00% | Verified exact |
| `0x00491880` | `$CRT_CPP_Initializer(1308)` | 100.00% | Verified exact |
| `0x00491890` | `Static initializer for g_hitBonusVortexEventName` | 100.00% | Verified exact |
| `0x004918a0` | `$CRT_CPP_Initializer(1310)` | 100.00% | Verified exact |
| `0x004918b0` | `Static initializer for g_playerWantsWeaponEventName` | 100.00% | Verified exact |
| `0x004918c0` | `$CRT_CPP_Initializer(1312)` | 100.00% | Verified exact |
| `0x004918d0` | `Static initializer for g_playerDemandsWeaponEventName` | 100.00% | Verified exact |
| `0x004918e0` | `$CRT_CPP_Initializer(1314)` | 100.00% | Verified exact |
| `0x004918f0` | `Static initializer for g_playerFiresWeaponEventName` | 100.00% | Verified exact |
| `0x00491900` | `$CRT_CPP_Initializer(1316)` | 100.00% | Verified exact |
| `0x00491910` | `Static initializer for g_hitByCorkScrewEventName` | 100.00% | Verified exact |
| `0x00491920` | `$CRT_CPP_Initializer(1318)` | 100.00% | Verified exact |
| `0x00491930` | `Static initializer for g_hitBySlizerEventName` | 100.00% | Verified exact |
| `0x00491940` | `$CRT_CPP_Initializer(1320)` | 100.00% | Verified exact |
| `0x00491950` | `Static initializer for g_hitByBloodhoundEventName` | 100.00% | Verified exact |
| `0x00491960` | `$CRT_CPP_Initializer(1322)` | 100.00% | Verified exact |
| `0x00491970` | `Static initializer for g_hitBonusPickupEventName` | 100.00% | Verified exact |
| `0x00491980` | `$CRT_CPP_Initializer(1324)` | 100.00% | Verified exact |
| `0x00491990` | `Static initializer for g_hitRacerEventName` | 100.00% | Verified exact |
| `0x004919a0` | `$CRT_CPP_Initializer(1326)` | 100.00% | Verified exact |
| `0x004919b0` | `Static initializer for g_hitIceSpikeEventName` | 100.00% | Verified exact |
| `0x004919c0` | `$CRT_CPP_Initializer(1328)` | 100.00% | Verified exact |
| `0x004919d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004919e0` | `$CRT_CPP_Initializer(1330)` | 100.00% | Verified exact |
| `0x004919f0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00491a00` | `$CRT_CPP_Initializer(1332)` | 100.00% | Verified exact |
| `0x00491a10` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00491a30` | `$CRT_CPP_Initializer(1334)` | 100.00% | Verified exact |
| `0x00491a40` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00491a60` | `LegoStomperMech::LegoStomperMech` | 100.00% | Verified exact |
| `0x00493240` | `RemoveLegoStomperMech` | 100.00% | Verified exact |
| `0x00493260` | `UpdateLegoStomperMech` | 73.68% | Work in progress |
| `0x004933c0` | `$CRT_CPP_Initializer(1336)` | 100.00% | Verified exact |
| `0x004933d0` | `Static initializer for g_legoStomperMechFactoryRegistration` | 100.00% | Verified exact |
| `0x00493420` | `IntegrateFoyerTemplateLifecycle` | 50.00% | Work in progress |
| `0x00493430` | `ApplyFoyerTemplateLifecycleForces` | 50.00% | Work in progress |
| `0x00493440` | `DestroyCharacterVisualHeadLifecycle` | 0.00% | Work in progress |
| `0x00493450` | `$CRT_CPP_Initializer(1338)` | 100.00% | Verified exact |
| `0x00493460` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00493470` | `$CRT_CPP_Initializer(1340)` | 100.00% | Verified exact |
| `0x00493480` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x004934a0` | `$CRT_CPP_Initializer(1342)` | 100.00% | Verified exact |
| `0x004934b0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x004934d0` | `$CRT_CPP_Initializer(1344)` | 100.00% | Verified exact |
| `0x004934e0` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x004934f0` | `$CRT_CPP_Initializer(1346)` | 100.00% | Verified exact |
| `0x00493500` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00493520` | `$CRT_CPP_Initializer(1348)` | 100.00% | Verified exact |
| `0x00493530` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00493550` | `FilterApplicationWindowMessage` | 100.00% | Verified exact |
| `0x004935b0` | `NetworkAppLayer::NetworkAppLayer` | 38.26% | Work in progress |
| `0x00493680` | `NetworkControlGetObjectSize` | 100.00% | Verified exact |
| `0x00493690` | `DestroyNetworkAppLayer` | 88.89% | Work in progress |
| `0x004936d0` | `NetworkAppLayer::ResetNetworkPlayers` | 21.05% | Work in progress |
| `0x00493740` | `OnNetworkPeerDeparture` | 100.00% | Verified exact |
| `0x00493760` | `NetworkAppLayer::ScheduleNetworkPeerDeparture` | 84.78% | Work in progress |
| `0x004937f0` | `NetworkAppLayer::StartServer` | 49.12% | Work in progress |
| `0x004938b0` | `NetworkAppLayer::LeaveMenuNetworkHost` | 42.86% | Work in progress |
| `0x004938f0` | `BeginMenuNetworkDiscovery` | 100.00% | Verified exact |
| `0x00493930` | `NetworkAppLayer::LeaveMenuNetworkBrowser` | 39.02% | Work in progress |
| `0x00493970` | `BeginMenuNetworkHostSetup` | 100.00% | Verified exact |
| `0x00493990` | `RefreshMenuDiscoveredNetworkSessions` | 100.00% | Verified exact |
| `0x004939c0` | `NetworkAppLayer::JoinMenuNetworkSession` | 54.79% | Work in progress |
| `0x00493a40` | `UpdateNetworkAppLayer` | 36.76% | Work in progress |
| `0x00493c40` | `NetworkAppLayer::UpdateNetworkHost` | 73.25% | Work in progress |
| `0x00493dd0` | `NetworkAppLayer::UpdateNetworkClient` | 63.96% | Work in progress |
| `0x004940c0` | `NetworkAppLayer::SendNetworkPlayerName` | 75.68% | Work in progress |
| `0x00494170` | `NetworkAppLayer::SendNetworkPlayerCar` | 51.79% | Work in progress |
| `0x00494220` | `NetworkAppLayer::SendNetworkPlayerCharacter` | 32.31% | Work in progress |
| `0x004942f0` | `NetworkAppLayer::RequestNetworkPlayerName` | 100.00% | Verified exact |
| `0x00494330` | `NetworkAppLayer::RequestNetworkPlayerCar` | 100.00% | Verified exact |
| `0x00494370` | `NetworkAppLayer::RequestNetworkPlayerCharacter` | 100.00% | Verified exact |
| `0x004943b0` | `NetworkAppLayer::StartMenuNetworkGame` | 95.38% | Work in progress |
| `0x00494420` | `NetworkAppLayer::BroadcastNetworkRaceSetup` | 56.91% | Work in progress |
| `0x00494670` | `NetworkAppLayer::MaintainNetworkPlayers` | 32.27% | Work in progress |
| `0x004949a0` | `NetworkAppLayer::PrepareNetworkGame` | 54.55% | Work in progress |
| `0x00494a50` | `CompleteNetworkLoading` | 79.45% | Work in progress |
| `0x00494ae0` | `NetworkAppLayer::BroadcastNetworkGo` | 63.16% | Work in progress |
| `0x00494b20` | `NetworkControlGetMyDataFromGameManager` | 42.65% | Work in progress |
| `0x00494cd0` | `NetworkApplicationMenuView::GetProviderLabel` | 32.26% | Work in progress |
| `0x00494d10` | `NetworkAppLayer::MarkNetworkRacerFinished` | 85.71% | Work in progress |
| `0x00494d80` | `NetworkAppLayer::CanEndNetworkRace` | 100.00% | Verified exact |
| `0x00494de0` | `NetworkAppLayer::SendSecondaryNetworkRestart` | 97.44% | Work in progress |
| `0x00494e20` | `NetworkAppLayer::SendSecondaryNetworkNextRace` | 97.44% | Work in progress |
| `0x00494e60` | `NetworkAppLayer::SendSecondaryNetworkContinue` | 97.44% | Work in progress |
| `0x00494ea0` | `$CRT_CPP_Initializer(1350)` | 100.00% | Verified exact |
| `0x00494eb0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00494ec0` | `$CRT_CPP_Initializer(1352)` | 100.00% | Verified exact |
| `0x00494ed0` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x00494ef0` | `$CRT_CPP_Initializer(1354)` | 100.00% | Verified exact |
| `0x00494f00` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x00494f20` | `InitializeNetworkTextQueue` | 80.00% | Work in progress |
| `0x00494f40` | `ApplicationCharacterQueue::QueueCharacter` | 100.00% | Verified exact |
| `0x00494fb0` | `DequeueNetworkTextCharacter` | 73.68% | Work in progress |
| `0x00495010` | `ClearNetworkTextQueue` | 100.00% | Verified exact |
| `0x00495020` | `NetworkChatState::InitializeNetworkChat` | 100.00% | Verified exact |
| `0x00495060` | `NetworkChatState::ClearInput` | 100.00% | Verified exact |
| `0x00495080` | `NetworkChatState::ClearNetworkChatHistory` | 100.00% | Verified exact |
| `0x004950c0` | `NetworkChatState::AdvanceNetworkChatHistory` | 19.51% | Work in progress |
| `0x00495100` | `NetworkLobbyStateView::GetLobbyText` | 100.00% | Verified exact |
| `0x00495130` | `NetworkLobbyStateView::GetLobbyStatus` | 100.00% | Verified exact |
| `0x00495150` | `NetworkChatState::SendNetworkChatInput` | 40.22% | Work in progress |
| `0x004952b0` | `NetworkChatState::UpdateNetworkChat` | 49.09% | Work in progress |
| `0x00495360` | `NetworkPayloadTracker::AllocateNetworkPayloadKey` | 100.00% | Verified exact |
| `0x00495390` | `NetworkPayloadTracker::PruneNetworkPayloadKeys` | 47.76% | Work in progress |
| `0x004953e0` | `$CRT_CPP_Initializer(1356)` | 100.00% | Verified exact |
| `0x004953f0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00495400` | `$CRT_CPP_Initializer(1358)` | 100.00% | Verified exact |
| `0x00495410` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00495420` | `$CRT_CPP_Initializer(1360)` | 100.00% | Verified exact |
| `0x00495430` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00495450` | `$CRT_CPP_Initializer(1362)` | 100.00% | Verified exact |
| `0x00495460` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00495480` | `ConstructDinoBonusGame` | 28.57% | Work in progress |
| `0x004954a0` | `FoyerManagerGetObjectSize` | 100.00% | Verified exact |
| `0x00495540` | `RestartDinoBonusGame` | 100.00% | Verified exact |
| `0x00495590` | `LoadDinoBonusTextures` | 90.48% | Work in progress |
| `0x00495680` | `ConstructArcticBonusGame` | 28.57% | Work in progress |
| `0x00495730` | `ArcticBonusGameRestart` | 100.00% | Verified exact |
| `0x00495780` | `ArcticBonusGameLoadTextures` | 90.48% | Work in progress |
| `0x004957d0` | `ArcticBonusGameProcessPickup` | 100.00% | Verified exact |
| `0x00495a10` | `$CRT_CPP_Initializer(1372)` | 100.00% | Verified exact |
| `0x00495a20` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00495a30` | `$CRT_CPP_Initializer(1374)` | 100.00% | Verified exact |
| `0x00495a40` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00495a50` | `$CRT_CPP_Initializer(1376)` | 100.00% | Verified exact |
| `0x00495a60` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00495a80` | `$CRT_CPP_Initializer(1378)` | 100.00% | Verified exact |
| `0x00495a90` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00495ab0` | `$CRT_CPP_Initializer(1380)` | 100.00% | Verified exact |
| `0x00495ac0` | `Static initializer for g_bonusPickupBobRate` | 100.00% | Verified exact |
| `0x00495ae0` | `$CRT_CPP_Initializer(1382)` | 100.00% | Verified exact |
| `0x00495af0` | `Static initializer for g_bonusPickupFlightRate` | 100.00% | Verified exact |
| `0x00495b10` | `ConstructBonusPickup` | 92.31% | Work in progress |
| `0x00495b50` | `DestroyBonusPickup` | 100.00% | Verified exact |
| `0x00495b70` | `BonusPickup::Destruct` | 100.00% | Verified exact |
| `0x00495b90` | `$CRT_CPP_Initializer(1384)` | 100.00% | Verified exact |
| `0x00495ba0` | `Static initializer for g_bonusPickupModelTemplate` | 100.00% | Verified exact |
| `0x00495e80` | `RemoveBonusPickup` | 92.86% | Work in progress |
| `0x00495ef0` | `BobBonusPickupModel` | 96.97% | Work in progress |
| `0x00495ff0` | `FlyBonusPickupModel` | 36.36% | Work in progress |
| `0x00496120` | `GetLifecycleParent` | 100.00% | Verified exact |
| `0x00496130` | `FUN_00496130` | 100.00% | Verified exact |
| `0x00496140` | `DrawBonusPickup` | 100.00% | Verified exact |
| `0x004961b0` | `MoveBonusPickup` | 58.59% | Work in progress |
| `0x00496250` | `BonusPickup::SetState` | 80.58% | Work in progress |
| `0x00496430` | `BonusPickup::IsReturning` | 100.00% | Verified exact |
| `0x00496480` | `$CRT_CPP_Initializer(1386)` | 100.00% | Verified exact |
| `0x00496490` | `Static initializer for g_bonusPickupFactoryRegistration` | 100.00% | Verified exact |
| `0x004964d0` | `$CRT_CPP_Initializer(1388)` | 100.00% | Verified exact |
| `0x004964e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004964f0` | `$CRT_CPP_Initializer(1390)` | 100.00% | Verified exact |
| `0x00496500` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00496510` | `$CRT_CPP_Initializer(1392)` | 100.00% | Verified exact |
| `0x00496520` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x00496540` | `$CRT_CPP_Initializer(1394)` | 100.00% | Verified exact |
| `0x00496550` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x00496570` | `$CRT_CPP_Initializer(1396)` | 100.00% | Verified exact |
| `0x00496580` | `Static initializer for g_raceStartLightBestTime` | 100.00% | Verified exact |
| `0x004965a0` | `$CRT_CPP_Initializer(1398)` | 100.00% | Verified exact |
| `0x004965b0` | `Static initializer for g_raceStartPowerScale` | 100.00% | Verified exact |
| `0x004965d0` | `$CRT_CPP_Initializer(1400)` | 100.00% | Verified exact |
| `0x004965e0` | `Static initializer for g_bonusMarkerSize` | 100.00% | Verified exact |
| `0x00496600` | `$CRT_CPP_Initializer(1402)` | 100.00% | Verified exact |
| `0x00496610` | `Static initializer for g_bonusArrowColor` | 100.00% | Verified exact |
| `0x00496630` | `$CRT_CPP_Initializer(1404)` | 100.00% | Verified exact |
| `0x00496640` | `Static initializer for g_bonusPickupColor` | 100.00% | Verified exact |
| `0x00496660` | `$CRT_CPP_Initializer(1406)` | 100.00% | Verified exact |
| `0x00496670` | `Static initializer for g_bonusTargetColor` | 100.00% | Verified exact |
| `0x00496690` | `$CRT_CPP_Initializer(1408)` | 100.00% | Verified exact |
| `0x004966a0` | `Static initializer for g_bonusGameTemplate` | 100.00% | Verified exact |
| `0x00496700` | `ConstructBonusGameManager` | 55.81% | Work in progress |
| `0x00496760` | `CreateBonusGameManager` | 70.72% | Work in progress |
| `0x00496e10` | `RemoveBonusGameManager` | 100.00% | Verified exact |
| `0x00496f00` | `BonusGameManagerBegin` | 95.50% | Work in progress |
| `0x00497090` | `RestartBonusGame` | 96.55% | Work in progress |
| `0x004971d0` | `QuitBonusGame` | 86.96% | Work in progress |
| `0x00497280` | `BonusGameManager::NotifyBonusGameAwarded` | 100.00% | Verified exact |
| `0x004972a0` | `UpdateBonusIntro` | 89.80% | Work in progress |
| `0x00497300` | `WaitForBonusStart` | 74.29% | Work in progress |
| `0x00497780` | `BonusGameManager::RecordBonusBestTime` | 50.47% | Work in progress |
| `0x00497820` | `EndBonusGame` | 83.33% | Work in progress |
| `0x004978b0` | `BonusGameManagerStateEndPause` | 89.61% | Work in progress |
| `0x004979d0` | `UpdateBonusOutro` | 76.32% | Work in progress |
| `0x00497a50` | `UpdateBonusAfterAward` | 100.00% | Verified exact |
| `0x00497a90` | `SetBonusGameHudObjects` | 100.00% | Verified exact |
| `0x00497b10` | `BonusGameManager::SetUpMap` | 82.26% | Work in progress |
| `0x00497be0` | `BonusGameManager::SetUpCounter` | 53.21% | Work in progress |
| `0x00497d20` | `BonusGameManager::UpdateCounter` | 100.00% | Verified exact |
| `0x00497ee0` | `UpdateBonusCarriedIcons` | 100.00% | Verified exact |
| `0x00497f50` | `BonusGameManagerLoadTextures` | 90.28% | Work in progress |
| `0x00498070` | `ReleaseBonusGameTextures` | 100.00% | Verified exact |
| `0x00498100` | `BonusGameManager::UpdateBonusGameHud` | 100.00% | Verified exact |
| `0x004981d0` | `GetBonusMapPosition` | 76.67% | Work in progress |
| `0x00498270` | `GetSecondaryWorldRacerCount` | 100.00% | Verified exact |
| `0x004982c0` | `ConstructXalaxBonusGame` | 28.57% | Work in progress |
| `0x00498360` | `RestartXalaxBonusGame` | 100.00% | Verified exact |
| `0x004983b0` | `LoadCrystalBonusTextures` | 90.48% | Work in progress |
| `0x00498420` | `ConstructMarsBonusGame` | 28.57% | Work in progress |
| `0x004984c0` | `RestartMarsBonusGame` | 63.16% | Work in progress |
| `0x004984f0` | `CollectBonusPickup` | 100.00% | Verified exact |
| `0x00498540` | `$CRT_CPP_Initializer(1414)` | 100.00% | Verified exact |
| `0x00498550` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00498560` | `$CRT_CPP_Initializer(1416)` | 100.00% | Verified exact |
| `0x00498570` | `Static initializer for g_defaultBodypartName` | 100.00% | Verified exact |
| `0x00498580` | `$CRT_CPP_Initializer(1418)` | 100.00% | Verified exact |
| `0x00498590` | `Static initializer for g_animationBlendRate` | 100.00% | Verified exact |
| `0x004985b0` | `$CRT_CPP_Initializer(1420)` | 100.00% | Verified exact |
| `0x004985c0` | `Static initializer for g_animationShortBlendRate` | 100.00% | Verified exact |
| `0x004985e0` | `ConstructSandyBonusGame` | 25.00% | Work in progress |
| `0x004986b0` | `SandyBonusGameRestart` | 100.00% | Verified exact |
| `0x00498720` | `SandyBonusGameLoadTextures` | 90.48% | Work in progress |
| `0x004988d0` | `UpdateSandyTaxiEmpty` | 70.09% | Work in progress |
| `0x00498a70` | `SandyBonusGameStateDrivingWithPassenger` | 77.14% | Work in progress |
| `0x00498b60` | `UpdateSandyPickupScene` | 85.14% | Work in progress |
| `0x00498c80` | `UpdateSandyDropOffScene` | 85.19% | Work in progress |
| `0x00498fe0` | `SandyBonusGame::SeatPassenger` | 54.55% | Work in progress |
| `0x00499100` | `SandyBonusGame::PlayPassengerRide` | 100.00% | Verified exact |
| `0x00499140` | `SandyBonusGame::StandSandyPassengerUp` | 95.24% | Work in progress |
| `0x004991c0` | `SandyBonusGame::PlacePassengerAtTarget` | 61.02% | Work in progress |
| `0x00499280` | `SandyBonusGame::FinishDelivery` | 82.93% | Work in progress |
| `0x004992e0` | `SandyBonusGame::EjectSandyPassenger` | 81.14% | Work in progress |
| `0x00499410` | `SandyBonusGameDropAllPickups` | 100.00% | Verified exact |
| `0x004994e0` | `$CRT_CPP_Initializer(1422)` | 100.00% | Verified exact |
| `0x004994f0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00499500` | `PlayMpegMovie` | 39.95% | Work in progress |
| `0x00499920` | `MovieTextureRenderer::MovieTextureRenderer` | 100.00% | Verified exact |
| `0x00499a00` | `MovieTextureRenderer::~MovieTextureRenderer` | 100.00% | Verified exact |
| `0x00499a70` | `MovieTextureRenderer::CheckMediaType` | 30.00% | Work in progress |
| `0x00499ac0` | `MovieTextureRenderer::SetMediaType` | 100.00% | Verified exact |
| `0x00499d30` | `MovieTextureRenderer::DoRenderSample` | 16.99% | Work in progress |
| `0x0049a1e0` | `IsMoviePlaybackIncomplete` | 61.11% | Work in progress |
| `0x0049a210` | `MovieTextureRenderer::ClearMovieTextures` | 100.00% | Verified exact |
| `0x0049a370` | `$CRT_CPP_Initializer(1424)` | 100.00% | Verified exact |
| `0x0049a380` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0049a390` | `GetMoviePlayer` | 92.31% | Work in progress |
| `0x0049a3d0` | `MoviePlayerStaticDestructor` | 100.00% | Verified exact |
| `0x0049a3e0` | `MoviePlayerPlay` | 74.36% | Work in progress |
| `0x0049a5f0` | `$CRT_CPP_Initializer(1428)` | 100.00% | Verified exact |
| `0x0049a600` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x0049a610` | `Application::Application` | 100.00% | Verified exact |
| `0x0049a640` | `AcceptFoyerSceneTargetPosition` | 100.00% | Verified exact |
| `0x0049a6a0` | `Application::GetUnknownFlag` | 100.00% | Verified exact |
| `0x0049a760` | `GetApplication` | 77.42% | Work in progress |
| `0x0049a7a0` | `ResetApplicationAtExit` | 50.00% | Work in progress |
| `0x0049a7e0` | `GetApplicationHeapReserve` | 100.00% | Verified exact |
| `0x0049a7f0` | `GetApplicationIconResourceId` | 100.00% | Verified exact |
| `0x0049a800` | `ShowApplicationSettingsDialog` | 100.00% | Verified exact |
| `0x0049a820` | `ApplicationSettingsDialogProc` | 13.63% | Work in progress |
| `0x0049ada0` | `GetFileStorageMode` | 100.00% | Verified exact |
| `0x0049adc0` | `TimeBar_UserFunc_SetParams` | 70.27% | Work in progress |
| `0x0049ae10` | `LegoWorld::LegoWorld` | 65.79% | Work in progress |
| `0x0049ae80` | `LegoWorldInitialiseObject` | 32.04% | Work in progress |
| `0x0049b120` | `RemoveLegoWorld` | 81.25% | Work in progress |
| `0x0049b190` | `LoadWorldLayer` | 40.22% | Work in progress |
| `0x0049b2e0` | `PopControllerSceneStack` | 73.02% | Work in progress |
| `0x0049b340` | `LegoWorld::InitializeWorldObjects` | 75.29% | Work in progress |
| `0x0049b4d0` | `RemoveControllerSceneStackObjects` | 33.33% | Work in progress |
| `0x0049b5d0` | `Application::LoadDisplayConfig` | 70.63% | Work in progress |
| `0x0049b780` | `Application::SaveDisplayConfig` | 100.00% | Verified exact |
| `0x0049b930` | `OnSavedDisplayConfigExit` | 100.00% | Verified exact |
| `0x0049c460` | `FUN_0049c460` | 100.00% | Verified exact |
| `0x004a2110` | `$CRT_CPP_Initializer(1430)` | 100.00% | Verified exact |
| `0x004a2120` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004a2130` | `CharBuffer24::CharBuffer24(char const *)` | 100.00% | Verified exact |
| `0x004a2170` | `CharBuffer24::CharBuffer24(void)` | 100.00% | Verified exact |
| `0x004a2190` | `$CRT_CPP_Initializer(1432)` | 100.00% | Verified exact |
| `0x004a21a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004a21b0` | `WinFile::WinFile` | 100.00% | Verified exact |
| `0x004a21f0` | `WinFile::Open` | 26.79% | Work in progress |
| `0x004a2290` | `WinFile::Read` | 95.24% | Reviewed near match |
| `0x004a22b0` | `WinFile::CloseManaged` | 100.00% | Verified exact |
| `0x004a22c0` | `WinFile::GetManagedSize` | 100.00% | Verified exact |
| `0x004a22d0` | `WinFile::~WinFile` | 100.00% | Verified exact |
| `0x004a22e0` | `WinFile::SeekManagedCurrent` | 100.00% | Verified exact |
| `0x004a2300` | `ManagedPathExists` | 100.00% | Verified exact |
| `0x004a2320` | `CharBuffer128::CharBuffer128(char const *)` | 100.00% | Verified exact |
| `0x004a2360` | `CharBuffer128::CharBuffer128(void)` | 100.00% | Verified exact |
| `0x004a2380` | `CharBuffer128::AppendTilde` | 100.00% | Verified exact |
| `0x004a23c0` | `CharBuffer128::FindAfterDot` | 100.00% | Verified exact |
| `0x004a23e0` | `CharBuffer128::SetText` | 100.00% | Verified exact |
| `0x004a2420` | `CharBuffer128::CopyBasenameTo` | 100.00% | Verified exact |
| `0x004a2460` | `CharBuffer128::Uppercase` | 100.00% | Verified exact |
| `0x004a2480` | `CharBuffer128::CopyPathWithSeparatorTo` | 100.00% | Verified exact |
| `0x004a2500` | `GetFileManager` | 83.33% | Work in progress |
| `0x004a2560` | `FileManager::FileManager` | 100.00% | Verified exact |
| `0x004a25c0` | `FileManager::Initialize` | 9.09% | Work in progress |
| `0x004a2810` | `FileManager::RegisterFileForReading` | 3.45% | Work in progress |
| `0x004a2a30` | `FileManager::FindArchiveEntry` | 100.00% | Verified exact |
| `0x004a2ba0` | `FileManager::Read` | 100.00% | Verified exact |
| `0x004a2c20` | `FileManager::Close` | 100.00% | Verified exact |
| `0x004a2c40` | `FileManager::GetSize` | 100.00% | Verified exact |
| `0x004a2c60` | `FileManager::Exists` | 62.30% | Work in progress |
| `0x004a2d20` | `FileManager::SeekCurrent` | 79.49% | Work in progress |
| `0x004a2d80` | `FileManager::SetFlags` | 100.00% | Verified exact |
| `0x004a2db0` | `$CRT_CPP_Initializer(1434)` | 100.00% | Verified exact |
| `0x004a2dc0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004a2dd0` | `GetGameManager` | 100.00% | Verified exact |
| `0x004a2e10` | `GameManagerStaticDestructor` | 100.00% | Verified exact |
| `0x004a2e20` | `GameObject::GameObject` | 87.72% | Work in progress |
| `0x004a2ed0` | `GameObject::~GameObject` | 100.00% | Verified exact |
| `0x004a2f10` | `GameObject::Initialize` | 48.65% | Work in progress |
| `0x004a2fe0` | `GameObject::Remove` | 80.00% | Work in progress |
| `0x004a3010` | `GameObject::ApplyChildTransform` | 75.00% | Work in progress |
| `0x004a3040` | `GameObject::SetParent` | 43.08% | Work in progress |
| `0x004a3090` | `GameObject::ClearParent` | 49.18% | Work in progress |
| `0x004a30e0` | `GameObject::UpdateRegion` | 90.00% | Work in progress |
| `0x004a3120` | `SetFoyerSceneTargetAnimation` | 100.00% | Verified exact |
| `0x004a3140` | `IsGameObjectDevelopmentOnly` | 100.00% | Verified exact |
| `0x004a3150` | `GameObjectTemplate::NormalizeDevelopmentFlags` | 75.86% | Work in progress |
| `0x004a3170` | `GameManager::ReallocList` | 41.25% | Work in progress |
| `0x004a3290` | `GameManager::RegisterObject` | 46.88% | Work in progress |
| `0x004a3350` | `GameManager::UnregisterObject` | 72.22% | Work in progress |
| `0x004a33d0` | `GameManager::EnsureHeirarchyOrder` | 51.06% | Work in progress |
| `0x004a34a0` | `GameManager::RebuildObjectWorkLists` | 35.66% | Work in progress |
| `0x004a3580` | `GameManager::InitializeRegisteredObjects` | 85.71% | Work in progress |
| `0x004a35f0` | `GameManager::ReinitializeAllObjects` | 79.75% | Work in progress |
| `0x004a36c0` | `GameManager::UpdateObjects` | 51.85% | Work in progress |
| `0x004a3710` | `GameManager::RemoveAllObjects` | 23.16% | Work in progress |
| `0x004a3780` | `GameManager::FindRegisteredGameObjectByName` | 39.18% | Work in progress |
| `0x004a37f0` | `FindGameObjectByName` | 100.00% | Verified exact |
| `0x004a3810` | `SimulationScheduler::Reset` | 100.00% | Verified exact |
| `0x004a3840` | `SimulationScheduler::NeedsSimulationStep` | 65.02% | Work in progress |
| `0x004a3a20` | `IsGameObjectFlagSelected` | 100.00% | Verified exact |
| `0x004a3a60` | `ToggleGameObjectFlag` | 32.26% | Work in progress |
| `0x004a3aa0` | `AppMainLoop` | 70.51% | Work in progress |
| `0x004a3ca0` | `ShutdownGameManager` | 100.00% | Verified exact |
| `0x004a3cd0` | `ConstructCarDisplayModelObject` | 25.00% | Work in progress |
| `0x004a3db0` | `DestructCarDisplayModelObject` | 51.85% | Work in progress |
| `0x004a3de0` | `CarDisplayModelInitialize` | 100.00% | Verified exact |
| `0x004a3e00` | `$CRT_CPP_Initializer(1438)` | 100.00% | Verified exact |
| `0x004a3e10` | `Static initializer for g_generalStaticFactoryRegistration` | 100.00% | Verified exact |
| `0x004a3e30` | `$CRT_CPP_Initializer(1440)` | 100.00% | Verified exact |
| `0x004a3e40` | `Static initializer for g_mergedGeneralStaticFactoryRegistration` | 100.00% | Verified exact |
| `0x004a3e60` | `ConstructGeneralStatic` | 83.33% | Work in progress |
| `0x004a3eb0` | `$CRT_CPP_Initializer(1442)` | 100.00% | Verified exact |
| `0x004a3ec0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004a3ed0` | `GetMemoryHeap` | 76.92% | Work in progress |
| `0x004a3f20` | `DestroyMemoryHeapAtExit` | 100.00% | Verified exact |
| `0x004a3f30` | `MemoryHeap::EnterOperation` | 100.00% | Verified exact |
| `0x004a3f60` | `MemoryHeap::LeaveOperation` | 100.00% | Verified exact |
| `0x004a3f80` | `MemoryHeap::MemoryHeap` | 82.54% | Work in progress |
| `0x004a4040` | `MemoryHeap::SetUnknownFlag` | 100.00% | Verified exact |
| `0x004a4050` | `MemoryHeap::Allocate` | 79.17% | Work in progress |
| `0x004a40d0` | `MemoryHeap::AllocateFromEnd` | 79.17% | Work in progress |
| `0x004a4150` | `MemoryHeap::Free` | 100.00% | Verified exact |
| `0x004a4190` | `operator new` | 100.00% | Verified exact |
| `0x004a41b0` | `operator delete` | 100.00% | Verified exact |
| `0x004a41d0` | `MemoryHeap::AllocateBlock` | 67.84% | Work in progress |
| `0x004a4350` | `MemoryHeap::FreeBlock` | 79.67% | Work in progress |
| `0x004a4480` | `MemoryHeap::UpdateCursor` | 95.83% | Reviewed near match |
| `0x004a44c0` | `MemoryHeap::FindForward` | 73.68% | Work in progress |
| `0x004a44f0` | `MemoryHeap::FindBackward` | 100.00% | Verified exact |
| `0x004a4510` | `MemoryHeap::InitializeBlock` | 100.00% | Verified exact |
| `0x004a4530` | `MemoryHeap::WalkAddressRange` | 11.11% | Work in progress |
| `0x004a4570` | `WinFile::OpenPath` | 83.46% | Work in progress |
| `0x004a4620` | `WinFile::CreateAlways` | 100.00% | Verified exact |
| `0x004a46a0` | `WinFile::OpenOrCreate` | 100.00% | Verified exact |
| `0x004a4720` | `WinFile::SeekEnd` | 100.00% | Verified exact |
| `0x004a4740` | `WinFile::SeekBounded` | 100.00% | Verified exact |
| `0x004a4790` | `WinFile::SeekCurrent` | 100.00% | Verified exact |
| `0x004a47b0` | `WinFile::OpenAppend` | 100.00% | Verified exact |
| `0x004a47e0` | `Static initializer for g_gtcBlockCache` | 100.00% | Verified exact |
| `0x004a47f0` | `Constructor call for g_gtcBlockCache` | 100.00% | Verified exact |
| `0x004a4800` | `$CRT_CPP_Initializer(1446)` | 75.00% | Reviewed near match |
| `0x004a4820` | `GtcBlockCache::GtcBlockCache` | 77.78% | Work in progress |
| `0x004a48e0` | `GtcBlockCache::~GtcBlockCache` | 76.19% | Work in progress |
| `0x004a4930` | `GtcBlockCache::LoadBlock` | 36.51% | Work in progress |
| `0x004a49f0` | `ReadCompressedData` | 82.26% | Work in progress |
| `0x004a4a90` | `WinFile::ReadAt` | 55.00% | Work in progress |
| `0x004a4ac0` | `WinFile::ReadExact` | 100.00% | Verified exact |
| `0x004a4b00` | `WinFile::WriteExact` | 100.00% | Verified exact |
| `0x004a4b40` | `WinFile::GetSize` | 100.00% | Verified exact |
| `0x004a4b60` | `WinFile::Close` | 100.00% | Verified exact |
| `0x004a4b80` | `PathExists` | 100.00% | Verified exact |
| `0x004a4bc0` | `GetPathDriveKind` | 81.08% | Work in progress |
| `0x004a4c60` | `$CRT_CPP_Initializer(1447)` | 100.00% | Verified exact |
| `0x004a4c70` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004a4c80` | `Vector3::Normalize` | 100.00% | Verified exact |
| `0x004a4ce0` | `Vector3::FUN_004a4ce0` | 100.00% | Verified exact |
| `0x004a4d30` | `Matrix3::FUN_004a4d30` | 25.71% | Work in progress |
| `0x004a4e00` | `Vector3::FUN_004a4e00` | 100.00% | Verified exact |
| `0x004a4e50` | `Vector3::FUN_004a4e50` | 100.00% | Verified exact |
| `0x004a4ea0` | `Matrix3::FUN_004a4ea0` | 100.00% | Verified exact |
| `0x004a4f00` | `Matrix3::FUN_004a4f00` | 100.00% | Verified exact |
| `0x004a4f60` | `Matrix3::FUN_004a4f60` | 100.00% | Verified exact |
| `0x004a5040` | `Matrix3::FUN_004a5040` | 100.00% | Verified exact |
| `0x004a5080` | `Matrix3::FUN_004a5080` | 42.22% | Work in progress |
| `0x004a5110` | `Matrix3::FUN_004a5110` | 100.00% | Verified exact |
| `0x004a5150` | `Matrix3::FUN_004a5150` | 77.22% | Work in progress |
| `0x004a5250` | `Matrix3::FUN_004a5250` | 61.90% | Work in progress |
| `0x004a5290` | `Matrix3::SetMatrixFromTwoVectors` | 100.00% | Verified exact |
| `0x004a52c0` | `Matrix3::FUN_004a52c0` | 100.00% | Verified exact |
| `0x004a5310` | `Quaternion::Normalize` | 85.37% | Work in progress |
| `0x004a5380` | `PackedQuaternion::Pack` | 100.00% | Verified exact |
| `0x004a5440` | `Quaternion::Decode` | 83.87% | Work in progress |
| `0x004a5500` | `Quaternion::MultiplyRight` | 30.77% | Work in progress |
| `0x004a55f0` | `Quaternion::FromMatrix` | 44.96% | Work in progress |
| `0x004a5780` | `Quaternion::Interpolate` | 100.00% | Verified exact |
| `0x004a5850` | `Quaternion::LookAt` | 18.00% | Work in progress |
| `0x004a5910` | `Quaternion::FromDirection` | 16.38% | Work in progress |
| `0x004a5b90` | `Quaternion::SetQuaternionFromTwoVectors` | 42.39% | Work in progress |
| `0x004a5d20` | `RotateVectorAboutAxis` | 58.97% | Work in progress |
| `0x004a5dc0` | `RoundUpToPowerOfTwo` | 100.00% | Verified exact |
| `0x004a5df0` | `CountTrailingZeroBits` | 100.00% | Verified exact |
| `0x004a5e10` | `BuildSineTable` | 100.00% | Verified exact |
| `0x004a5e90` | `InitializeSimulationFrameRate` | 100.00% | Verified exact |
| `0x004a5ec0` | `InitializeSimulationStepSeconds` | 100.00% | Verified exact |
| `0x004a5ef0` | `InitializeSimulationStepMilliseconds` | 100.00% | Verified exact |
| `0x004a5f20` | `InitializeSimulationFrameRateScale` | 100.00% | Verified exact |
| `0x004a5f50` | `InitializeMaximumAngularSpeed` | 100.00% | Verified exact |
| `0x004a5f80` | `InitializeMaximumAngularSpeedSquared` | 100.00% | Verified exact |
| `0x004a5fb0` | `InitializeMaximumLinearSpeedSquared` | 100.00% | Verified exact |
| `0x004a5fd0` | `$CRT_CPP_Initializer(1465)` | 100.00% | Verified exact |
| `0x004a5fe0` | `Static initializer for g_physicalLifecycleGravity` | 100.00% | Verified exact |
| `0x004a5ff0` | `$CRT_CPP_Initializer(1467)` | 100.00% | Verified exact |
| `0x004a6000` | `Static initializer for g_physicalLifecycleScaledGravity` | 100.00% | Verified exact |
| `0x004a6020` | `SetPhysicalLifecycleGravity` | 100.00% | Verified exact |
| `0x004a6040` | `$CRT_CPP_Initializer(1469)` | 100.00% | Verified exact |
| `0x004a6050` | `Static initializer for g_currentSimulationStep` | 100.00% | Verified exact |
| `0x004a6070` | `PhysicalLifecycleState::ConstructPhysicalLifecycleState` | 100.00% | Verified exact |
| `0x004a6190` | `ResetGameObjectInitializationValue` | 63.16% | Work in progress |
| `0x004a61b0` | `AdvancePhysicalLifecycleParentValue` | 100.00% | Verified exact |
| `0x004a61d0` | `PhysicalLifecycleState::ResetPhysicalLifecycleState` | 38.68% | Work in progress |
| `0x004a63b0` | `CarDisplayLifecycleSetPosition` | 100.00% | Verified exact |
| `0x004a63f0` | `CarDisplayLifecycleSetRotation` | 55.88% | Work in progress |
| `0x004a6440` | `PhysicalLifecycleState::GetCharacterContactMaterial` | 11.11% | Work in progress |
| `0x004a6460` | `CarDisplayLifecycleCopyTargetData` | 61.54% | Work in progress |
| `0x004a6480` | `PhysicalLifecycleState::RebuildInverseInertiaTensor` | 100.00% | Verified exact |
| `0x004a64c0` | `PhysicalLifecycleState::UpdateAndClampVelocities` | 90.18% | Work in progress |
| `0x004a6620` | `ApplyPhysicalLifecycleDampingAndGravity` | 46.73% | Work in progress |
| `0x004a6710` | `PhysicalLifecycleState::ApplyPhysicalLifecycleSleepFlag` | 84.11% | Work in progress |
| `0x004a67b0` | `IntegratePhysicalLifecycleMotion` | 57.31% | Work in progress |
| `0x004a6a60` | `PhysicalLifecycleState::UpdateSleepState` | 85.03% | Work in progress |
| `0x004a6bb0` | `GameLifecycleComponent::SetLifecycleParent` | 69.05% | Work in progress |
| `0x004a6c30` | `GameLifecycleComponent::ClearLifecycleParent` | 51.54% | Work in progress |
| `0x004a6e00` | `PhysicalLifecycleState::GetWorldPosition` | 95.83% | Work in progress |
| `0x004a6eb0` | `LifecycleWorldPositionExit` | 100.00% | Verified exact |
| `0x004a6ec0` | `PhysicalLifecycleState::GetWorldParentOffset` | 90.00% | Work in progress |
| `0x004a6f00` | `PhysicalLifecycleState::GetParentVelocityAtOffset` | 85.94% | Work in progress |
| `0x004a6ff0` | `PhysicalLifecycleState::GetWorldRotation` | 100.00% | Verified exact |
| `0x004a7030` | `LifecycleWorldRotationExit` | 100.00% | Verified exact |
| `0x004a7040` | `PhysicalLifecycleState::GetWorldOrientation` | 100.00% | Verified exact |
| `0x004a70b0` | `LifecycleWorldOrientationExit` | 100.00% | Verified exact |
| `0x004a70c0` | `PhysicalLifecycleState::SetWorldPosition` | 58.97% | Work in progress |
| `0x004a7130` | `PhysicalLifecycleState::SetWorldOrientation` | 53.12% | Work in progress |
| `0x004a7190` | `ConstructWorldProperties` | 59.65% | Work in progress |
| `0x004a71d0` | `$CRT_CPP_Initializer(1471)` | 100.00% | Verified exact |
| `0x004a71e0` | `Static initializer for g_worldPropertiesFactoryRegistration` | 100.00% | Verified exact |
| `0x004a7230` | `$CRT_CPP_Initializer(1473)` | 100.00% | Verified exact |
| `0x004a7240` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004a7250` | `ModelResource::DrawModelResource` | 44.50% | Work in progress |
| `0x004a74b0` | `IsLookupPointWithinRadius` | 100.00% | Verified exact |
| `0x004a7510` | `ApplyLookupResourceState` | 20.15% | Work in progress |
| `0x004a7900` | `ModelResourceCacheEntry::MatchesPath` | 94.96% | Work in progress |
| `0x004a79a0` | `ModelResourceCacheEntry::Assign` | 100.00% | Verified exact |
| `0x004a79e0` | `ModelResourceCache::Find` | 71.23% | Work in progress |
| `0x004a7a30` | `ModelResourceCache::Insert` | 100.00% | Verified exact |
| `0x004a7a70` | `ModelResourceCache::Release` | 93.53% | Work in progress |
| `0x004a7b20` | `ModelResourceCache::AddReference` | 100.00% | Verified exact |
| `0x004a7b70` | `InitializeModelResourceCache` | 21.05% | Work in progress |
| `0x004a7ba0` | `ModelResource::~ModelResource` | 84.85% | Work in progress |
| `0x004a7c60` | `ModelTextureGroup::ReleaseStorage` | 43.90% | Work in progress |
| `0x004a7cc0` | `RendererDrawPacketView::ReleaseRendererDrawPacket` | 66.67% | Work in progress |
| `0x004a7d00` | `ModelResource::SetCollisionData` | 58.33% | Work in progress |
| `0x004a7d40` | `ModelRead` | 45.17% | Work in progress |
| `0x004a80c0` | `ModelResource::ReadModelCollisionChunk` | 73.42% | Work in progress |
| `0x004a8140` | `ModelReadModel` | 33.92% | Work in progress |
| `0x004a8e70` | `ModelPrimitiveTextureRecord::ModelPrimitiveTextureRecord` | 78.26% | Work in progress |
| `0x004a8ec0` | `ModelTextureGroup::ModelTextureGroup` | 100.00% | Verified exact |
| `0x004a8ed0` | `ModelBounds::ClassifyXZAspectRatio` | 69.52% | Work in progress |
| `0x004a9020` | `ModelResource::FinalizeModelDrawPlans` | 83.12% | Work in progress |
| `0x004a9070` | `ModelResource::CopySecondaryModelResource` | 19.46% | Work in progress |
| `0x004a9300` | `ModelPrimitiveTextureRecord::CopySecondaryTranslatedPrimitive` | 21.40% | Work in progress |
| `0x004a9580` | `CopySecondaryModelPrimitive` | 100.00% | Verified exact |
| `0x004a95b0` | `ModelResource::RemapTextureIndices` | 34.29% | Work in progress |
| `0x004a9630` | `ModelResource::ConfigureModelShadow` | 79.31% | Work in progress |
| `0x004a9680` | `ModelResource::UpdateModelResourceVisibility` | 54.95% | Work in progress |
| `0x004a9710` | `ModelResourceReferences::Allocate` | 61.11% | Work in progress |
| `0x004a9750` | `ModelResourceReferences::FreeStorage` | 69.23% | Work in progress |
| `0x004a9770` | `ModelResourceReferences::ReleaseRendererReferences` | 100.00% | Verified exact |
| `0x004a97d0` | `ModelResourceReferences::Reset` | 100.00% | Verified exact |
| `0x004a97e0` | `ModelResourceReferences::GetTexture` | 100.00% | Verified exact |
| `0x004a97f0` | `ModelResourceReferences::GetMaterial` | 100.00% | Verified exact |
| `0x004a9810` | `ModelResourceReferences::SetTexture` | 100.00% | Verified exact |
| `0x004a9830` | `ModelResourceReferences::SetMaterial` | 100.00% | Verified exact |
| `0x004a9850` | `$CRT_CPP_Initializer(1477)` | 100.00% | Verified exact |
| `0x004a9860` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004a9870` | `GameObjectModelBinding::ResetDispatch` | 100.00% | Verified exact |
| `0x004a9880` | `GameObjectModelBinding::InitializeGameObjectModelBinding` | 14.39% | Work in progress |
| `0x004a9b40` | `GameObjectModelBinding::ReleaseGameObjectModelBindingResources` | 66.67% | Work in progress |
| `0x004a9bd0` | `UpdateGameObjectModelBinding` | 15.38% | Work in progress |
| `0x004a9cb0` | `GameObjectModelBinding::UpdateGameObjectModelBindingVisibility` | 55.07% | Work in progress |
| `0x004a9d20` | `GetLookupResourceOrigin` | 91.30% | Work in progress |
| `0x004a9d90` | `GameObjectChildGeometry::SetPosition` | 2.99% | Work in progress |
| `0x004a9ff0` | `GameObjectChildGeometry::SetRotation` | 2.93% | Work in progress |
| `0x004aa260` | `GameObjectModelBinding::ReleaseCharacterVisualModelBinding` | 100.00% | Verified exact |
| `0x004aa2a0` | `GameObjectModelBinding::UpdateCharacterVisualBindingTransform` | 50.85% | Work in progress |
| `0x004aa300` | `SetModelClipPlanesForDetail` | 78.95% | Work in progress |
| `0x004aa360` | `SetClipPlanesForFoyerTarget` | 100.00% | Verified exact |
| `0x004aa3c0` | `SetRenderProjectionRatio` | 100.00% | Verified exact |
| `0x004aa3f0` | `$CRT_CPP_Initializer(1479)` | 100.00% | Verified exact |
| `0x004aa400` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004aa410` | `ConstructGameObjectModelBinding` | 24.32% | Work in progress |
| `0x004aa530` | `GameObject::DestroyModelBinding` | 100.00% | Verified exact |
| `0x004aa540` | `GameObject::IsVisible` | 46.58% | Work in progress |
| `0x004aa730` | `IsPointWithinGameObjectView` | 100.00% | Verified exact |
| `0x004aa790` | `GameObject::DrawChild` | 48.00% | Work in progress |
| `0x004aa7b0` | `GameManager::UpdateComponents` | 22.43% | Work in progress |
| `0x004aa8e0` | `GameManager::RenderAllObjects` | 26.36% | Work in progress |
| `0x004ab1c0` | `CountActiveGameCameras` | 27.69% | Work in progress |
| `0x004ab220` | `GameManager::FindActiveGameCamera` | 41.10% | Work in progress |
| `0x004ab280` | `$CRT_CPP_Initializer(1481)` | 100.00% | Verified exact |
| `0x004ab290` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ab2a0` | `ReportFatalError` | 85.25% | Work in progress |
| `0x004ab3b0` | `PrintDiagnostic` | 79.41% | Work in progress |
| `0x004ab420` | `$CRT_CPP_Initializer(1483)` | 100.00% | Verified exact |
| `0x004ab430` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ab440` | `InitializeStaticDisplayRenderer` | 100.00% | Verified exact |
| `0x004ab450` | `ConstructStaticDisplayRenderer` | 25.00% | Work in progress |
| `0x004ab460` | `RegisterStaticDisplayRendererExit` | 100.00% | Verified exact |
| `0x004ab470` | `DestroyStaticDisplayRenderer` | 40.31% | Work in progress |
| `0x004ab560` | `RendererVertexBufferLegacyConditionalFree` | 75.86% | Work in progress |
| `0x004ab590` | `RendererVertexBuffer::GetDeviceBuffer` | 100.00% | Verified exact |
| `0x004ab5a0` | `RendererVertexBuffer::GetAttributes` | 100.00% | Verified exact |
| `0x004ab5b0` | `RendererVertexBuffer::GetCount` | 100.00% | Verified exact |
| `0x004ab5c0` | `RendererVertexBuffer::GetTextureCount` | 100.00% | Verified exact |
| `0x004ab5d0` | `RendererVertexBuffer::GetVertex` | 100.00% | Verified exact |
| `0x004ab5e0` | `RendererVertexBuffer::GetPositionOffset` | 100.00% | Verified exact |
| `0x004ab5f0` | `RendererVertexBuffer::GetNormalOffset` | 100.00% | Verified exact |
| `0x004ab600` | `RendererVertexBuffer::GetTextureOffset` | 100.00% | Verified exact |
| `0x004ab610` | `RendererVertexBuffer::SetCursor` | 100.00% | Verified exact |
| `0x004ab630` | `RendererVertexBuffer::AdvanceCursor` | 100.00% | Verified exact |
| `0x004ab640` | `RendererVertexBuffer::GetCurrentPosition` | 100.00% | Verified exact |
| `0x004ab650` | `RendererVertexBuffer::GetPosition` | 100.00% | Verified exact |
| `0x004ab670` | `RendererVertexBuffer::GetCurrentNormal` | 100.00% | Verified exact |
| `0x004ab680` | `RendererVertexBuffer::GetNormal` | 100.00% | Verified exact |
| `0x004ab6a0` | `RendererVertexBuffer::GetCurrentColor` | 100.00% | Verified exact |
| `0x004ab6b0` | `RendererVertexBuffer::GetColor` | 100.00% | Verified exact |
| `0x004ab6d0` | `RendererVertexBuffer::GetCurrentTextureCoordinate` | 66.67% | Work in progress |
| `0x004ab6f0` | `RendererVertexBuffer::GetTextureCoordinate` | 77.78% | Work in progress |
| `0x004ab710` | `RendererVertexBuffer::SetCurrentPosition` | 100.00% | Verified exact |
| `0x004ab730` | `RendererVertexBuffer::SetPosition` | 100.00% | Verified exact |
| `0x004ab760` | `RendererVertexBuffer::SetCurrentNormal` | 100.00% | Verified exact |
| `0x004ab780` | `RendererVertexBuffer::SetNormal` | 100.00% | Verified exact |
| `0x004ab7b0` | `RendererVertexBuffer::SetCurrentColor` | 100.00% | Verified exact |
| `0x004ab7d0` | `RendererVertexBuffer::SetColor` | 100.00% | Verified exact |
| `0x004ab7f0` | `RendererVertexBuffer::SetCurrentTextureCoordinate` | 43.48% | Work in progress |
| `0x004ab820` | `RendererVertexBuffer::SetTextureCoordinate` | 27.59% | Work in progress |
| `0x004ab850` | `RendererIndexBuffer::GetDeviceBuffer` | 100.00% | Verified exact |
| `0x004ab860` | `RendererIndexBuffer::Release` | 100.00% | Verified exact |
| `0x004ab890` | `RendererIndexBuffer::Lock` | 100.00% | Verified exact |
| `0x004ab900` | `RendererIndexBuffer::Unlock` | 91.46% | Work in progress |
| `0x004ab9c0` | `RendererIndexBuffer::SetFlag4` | 100.00% | Verified exact |
| `0x004ab9e0` | `DisplayRenderer::DisplayRenderer` | 19.73% | Work in progress |
| `0x004abdb0` | `RendererLookupTableState::RendererLookupTableState` | 100.00% | Verified exact |
| `0x004abdd0` | `DisplayRenderer::RejectUnknownDrawRequest` | 100.00% | Verified exact |
| `0x004abde0` | `RendererVertexBuffer::RendererVertexBuffer` | 66.67% | Work in progress |
| `0x004abe30` | `RendererIndexBuffer::RendererIndexBuffer` | 100.00% | Verified exact |
| `0x004abe50` | `RendererTextureRecord::RendererTextureRecord` | 100.00% | Verified exact |
| `0x004abe80` | `RendererTextureRecord::GetFlag0x90` | 100.00% | Verified exact |
| `0x004abe90` | `RendererZeroPair::RendererZeroPair` | 100.00% | Verified exact |
| `0x004abea0` | `RendererArrayMarker::RendererArrayMarker` | 100.00% | Verified exact |
| `0x004abeb0` | `RendererSubrecordGroup::RendererSubrecordGroup` | 100.00% | Verified exact |
| `0x004abef0` | `DisplayRenderer::GetSelectedLightDirection` | 100.00% | Verified exact |
| `0x004abf00` | `DisplayRenderer::UpdateTransformCache` | 9.30% | Work in progress |
| `0x004ac030` | `DisplayRenderer::HasPreferredDepthFormat` | 100.00% | Verified exact |
| `0x004ac040` | `DisplayRenderer::GetTextureRecord` | 100.00% | Verified exact |
| `0x004ac060` | `DisplayRenderer::GetStageBlend` | 100.00% | Verified exact |
| `0x004ac070` | `DisplayRenderer::SetStageBlend` | 100.00% | Verified exact |
| `0x004ac080` | `DisplayRenderer::GetTimingMetrics` | 100.00% | Verified exact |
| `0x004ac0a0` | `DisplayRenderer::GetMaximumTextureDimension` | 24.00% | Work in progress |
| `0x004ac0d0` | `DisplayRenderer::GetQuadVertexBuffer` | 100.00% | Verified exact |
| `0x004ac0e0` | `DisplayRenderer::SupportsUnknownDrawFeature` | 100.00% | Verified exact |
| `0x004ac0f0` | `DisplayRenderer::SetClockwiseCulling` | 100.00% | Verified exact |
| `0x004ac100` | `DisplayRenderer::SetUnknownDrawPolicy` | 100.00% | Verified exact |
| `0x004ac110` | `DisplayRenderer::GetTextureQuality` | 100.00% | Verified exact |
| `0x004ac120` | `DisplayRenderer::UsesHardwareVertexProcessing` | 100.00% | Verified exact |
| `0x004ac130` | `DisplayRenderer::Initialize` | 37.80% | Work in progress |
| `0x004acd00` | `DisplayRenderer::ConfigureNvidiaWorkaround` | 12.61% | Work in progress |
| `0x004acfb0` | `DisplayRenderer::CreateVertexBuffers` | 95.33% | Reviewed near match |
| `0x004ad060` | `DisplayRenderer::Shutdown` | 100.00% | Verified exact |
| `0x004ad130` | `GetChannelMaskBitCount` | 14.56% | Work in progress |
| `0x004ad2c0` | `DisplayRenderer::EnumerateSupportedAdapters` | 47.79% | Work in progress |
| `0x004ad540` | `GetDisplayFormatBitDepth` | 29.17% | Work in progress |
| `0x004ad5a0` | `DisplayRenderer::GetSelectedAdapterModeCount` | 100.00% | Verified exact |
| `0x004ad5c0` | `DisplayRenderer::GetSelectedAdapterMode` | 85.98% | Work in progress |
| `0x004ad640` | `DisplayRenderer::ReconfigureDisplayMode` | 12.84% | Work in progress |
| `0x004ada60` | `DisplayRenderer::FindBestDisplayMode` | 59.59% | Work in progress |
| `0x004adba0` | `DisplayRenderer::InitializeDefaultRenderStates` | 62.38% | Work in progress |
| `0x004adfe0` | `DisplayRenderer::SetCachedRenderState` | 100.00% | Verified exact |
| `0x004ae010` | `DisplayRenderer::ResetTextureStages` | 30.95% | Work in progress |
| `0x004ae310` | `DisplayRenderer::SetCachedTextureStageState` | 43.48% | Work in progress |
| `0x004ae360` | `DisplayRenderer::AddViewport` | 62.69% | Work in progress |
| `0x004ae3d0` | `DisplayRenderer::UpdateViewport` | 100.00% | Verified exact |
| `0x004ae430` | `DisplayRenderer::SelectViewport` | 100.00% | Verified exact |
| `0x004ae480` | `DisplayRenderer::SetProjectionFromViewport` | 86.96% | Work in progress |
| `0x004ae5a0` | `DisplayRenderer::ReleaseViewport` | 100.00% | Verified exact |
| `0x004ae5c0` | `DisplayRenderer::SetMaterialColor` | 17.48% | Work in progress |
| `0x004ae660` | `PixelFormatDescription::Initialize` | 69.44% | Work in progress |
| `0x004ae9d0` | `GetChannelMaskLoss` | 11.96% | Work in progress |
| `0x004aeb30` | `DisplayRenderer::SupportsCubeTextures` | 100.00% | Verified exact |
| `0x004aeb50` | `DisplayRenderer::GetDotProductStageFlag` | 38.10% | Work in progress |
| `0x004aeb70` | `DisplayRenderer::SupportsExtendedTextureStages` | 81.82% | Work in progress |
| `0x004aebb0` | `DisplayRenderer::SelectDepthStencilFormat` | 60.38% | Work in progress |
| `0x004aec60` | `DisplayRenderer::GetDeviceMemoryMegabytes` | 100.00% | Verified exact |
| `0x004aec70` | `DisplayRenderer::SupportsSharedMemoryMultitexturing` | 100.00% | Verified exact |
| `0x004aecb0` | `$CRT_CPP_Initializer(1488)` | 100.00% | Verified exact |
| `0x004aecc0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004aecd0` | `$CRT_CPP_Initializer(1490)` | 100.00% | Verified exact |
| `0x004aece0` | `Static initializer for g_inputDeviceService` | 100.00% | Verified exact |
| `0x004aed00` | `CheckDirectInputResult` | 100.00% | Verified exact |
| `0x004aed30` | `InputDeviceService::Initialize` | 87.02% | Work in progress |
| `0x004aefe0` | `InputThreeArgumentNoOp` | 100.00% | Verified exact |
| `0x004aeff0` | `InputZeroAxis` | 100.00% | Verified exact |
| `0x004af000` | `InputDeviceService::PollDevices` | 84.51% | Work in progress |
| `0x004af050` | `InputDeviceService::Shutdown` | 100.00% | Verified exact |
| `0x004af090` | `InputDeviceService::RegisterDevice` | 87.85% | Work in progress |
| `0x004af130` | `InputDeviceService::AcquireAvailableDevices` | 100.00% | Verified exact |
| `0x004af170` | `InputDeviceService::RefreshDevices` | 100.00% | Verified exact |
| `0x004af1a0` | `InputDeviceService::FindDeviceByType` | 57.58% | Work in progress |
| `0x004af1e0` | `InputDeviceRecord::LoadDeviceInfo` | 100.00% | Verified exact |
| `0x004af290` | `$CRT_CPP_Initializer(1492)` | 100.00% | Verified exact |
| `0x004af2a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004af2b0` | `Vector3::GetAudioVectorLength` | 100.00% | Verified exact |
| `0x004af2f0` | `GetAudioService` | 93.55% | Work in progress |
| `0x004af360` | `DestroyAudioService` | 100.00% | Verified exact |
| `0x004af380` | `AudioService::AudioService` | 100.00% | Verified exact |
| `0x004af410` | `DeleteAudioService` | 100.00% | Verified exact |
| `0x004af430` | `AudioService::DestructAudioService` | 95.83% | Work in progress |
| `0x004af4e0` | `AudioService::Initialize` | 80.56% | Work in progress |
| `0x004af6c0` | `AudioService::GetQualityMode` | 100.00% | Verified exact |
| `0x004af6d0` | `AudioService::SetQualityMode` | 100.00% | Verified exact |
| `0x004af710` | `AudioService::SetVolumes` | 33.33% | Work in progress |
| `0x004af790` | `AudioService::GetVolumes` | 100.00% | Verified exact |
| `0x004af7b0` | `SetAudioParameters` | 100.00% | Verified exact |
| `0x004af7e0` | `AudioService::SetMusicEnabled` | 100.00% | Verified exact |
| `0x004af810` | `AudioService::Update` | 100.00% | Verified exact |
| `0x004af860` | `AudioService::UpdateAudioDeviceBuffers` | 65.79% | Work in progress |
| `0x004af8d0` | `AudioService::UpdateAudioSourceOutputs` | 62.61% | Work in progress |
| `0x004af980` | `AudioService::ProcessAudioSourceFrames` | 27.67% | Work in progress |
| `0x004aff40` | `AddAudioSource` | 23.89% | Work in progress |
| `0x004b01e0` | `ReleaseAudioSourceRecord` | 100.00% | Verified exact |
| `0x004b01f0` | `RemoveAudioSource` | 100.00% | Verified exact |
| `0x004b0220` | `FindAudioSource` | 26.19% | Work in progress |
| `0x004b0290` | `IsAudioSourcePlaying` | 88.89% | Work in progress |
| `0x004b02d0` | `AudioService::InitializeAudioSources` | 78.57% | Work in progress |
| `0x004b0300` | `AudioService::ReleaseAudioSources` | 100.00% | Verified exact |
| `0x004b0320` | `AudioService::FindAvailableAudioSourceRecord` | 100.00% | Verified exact |
| `0x004b0340` | `AudioSourceRecord::ConstructAudioSourceRecord` | 53.33% | Work in progress |
| `0x004b0370` | `DeleteBaseAudioSourceRecord` | 100.00% | Verified exact |
| `0x004b0390` | `DeleteAudioSourceRecord` | 100.00% | Verified exact |
| `0x004b03b0` | `AudioSourceRecord::InitializeAudioSourceRecordFields` | 15.25% | Work in progress |
| `0x004b04c0` | `AudioSourceRecord::Dispose` | 100.00% | Verified exact |
| `0x004b04e0` | `ReleaseAudioSourceRecordResources` | 100.00% | Verified exact |
| `0x004b0500` | `AudioSourceRecord::ReleaseAudioSourcePlayback` | 63.64% | Work in progress |
| `0x004b0550` | `GetAudioSourceRecordIndex` | 100.00% | Verified exact |
| `0x004b0560` | `SetAudioSourceRecordValues0x10` | 100.00% | Verified exact |
| `0x004b0580` | `SetAudioSourceRecordValues0x04` | 100.00% | Verified exact |
| `0x004b05a0` | `SetAudioSourceRecordValues0x1c` | 100.00% | Verified exact |
| `0x004b05c0` | `SetAudioSourceRecordFalloff` | 100.00% | Verified exact |
| `0x004b05d0` | `SetAudioSourceRecordFlagsLow` | 100.00% | Verified exact |
| `0x004b05f0` | `SetAudioSourceRecordFlagsHigh` | 100.00% | Verified exact |
| `0x004b0610` | `SetAudioSourceRecordValues0x90` | 100.00% | Verified exact |
| `0x004b0630` | `SetAudioSourceRecordValues0x98` | 100.00% | Verified exact |
| `0x004b0650` | `SetAudioSourceRecordValues0xa0` | 100.00% | Verified exact |
| `0x004b0670` | `SetAudioSourceRecordGains` | 50.00% | Work in progress |
| `0x004b0700` | `SetAudioSourceRecordMaximumGain` | 61.11% | Work in progress |
| `0x004b0750` | `ResetAudioSourcePlaybackState` | 100.00% | Verified exact |
| `0x004b0780` | `ClearAudioSourceFlag` | 100.00% | Verified exact |
| `0x004b0790` | `SetAudioSourceEnabled` | 100.00% | Verified exact |
| `0x004b07c0` | `AudioService::InitializeAudioChannels` | 100.00% | Verified exact |
| `0x004b07e0` | `AudioService::DestroyAudioChannels` | 100.00% | Verified exact |
| `0x004b0800` | `AudioService::FindAudioChannelByName` | 84.44% | Work in progress |
| `0x004b0870` | `AudioService::FindAvailableAudioChannel` | 54.55% | Work in progress |
| `0x004b08a0` | `AudioService::FindOrCreateAudioChannel` | 94.55% | Work in progress |
| `0x004b09b0` | `AudioService::BuildAudioChannelFileName` | 77.89% | Work in progress |
| `0x004b0a20` | `AudioChannelRecord::ConstructAudioChannelRecord` | 11.11% | Work in progress |
| `0x004b0a40` | `AudioChannelRecord::InitializeAudioChannelRecord` | 26.09% | Work in progress |
| `0x004b0a90` | `AudioChannelRecord::DestroyAudioChannelRecordResources` | 34.29% | Work in progress |
| `0x004b0ad0` | `LoadAudioChannelFile` | 90.06% | Work in progress |
| `0x004b0bd0` | `AudioChannelRecord::ReleaseAudioChannelRecordBuffer` | 100.00% | Verified exact |
| `0x004b0c20` | `AudioService::AddListener` | 38.30% | Work in progress |
| `0x004b0c60` | `AudioService::RemoveListener` | 100.00% | Verified exact |
| `0x004b0ca0` | `AudioService::SetListenerField0x04` | 100.00% | Verified exact |
| `0x004b0cc0` | `AudioService::SetListenerField0x30` | 100.00% | Verified exact |
| `0x004b0ce0` | `AudioService::SetListenerGains` | 68.24% | Work in progress |
| `0x004b0d80` | `AudioService::InitializeAudioDevices` | 78.57% | Work in progress |
| `0x004b0da0` | `AudioService::FindAvailableListener` | 25.00% | Work in progress |
| `0x004b0dc0` | `AudioService::FindListenerById` | 10.81% | Work in progress |
| `0x004b0df0` | `FindNearestAudioListener(class AudioService *, void *, class Vector3 const *, class Vector3 *)` | 72.73% | Work in progress |
| `0x004b0ed0` | `FindNearestAudioListener(2)` | 68.80% | Work in progress |
| `0x004b0f90` | `AudioService::HasAudioListeners` | 100.00% | Verified exact |
| `0x004b0fa0` | `AudioDeviceRecord::ConstructAudioDeviceRecord` | 80.00% | Work in progress |
| `0x004b0fc0` | `AudioDeviceRecord::InitializeAudioDeviceRecord` | 18.18% | Work in progress |
| `0x004b1020` | `AudioService::Shutdown` | 100.00% | Verified exact |
| `0x004b1150` | `AudioService::Restart` | 70.23% | Work in progress |
| `0x004b13d0` | `GetAudioServiceShutdownStatus` | 100.00% | Verified exact |
| `0x004b13e0` | `$CRT_CPP_Initializer(1494)` | 100.00% | Verified exact |
| `0x004b13f0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b1400` | `InitializeStaticControllerRecordingService` | 100.00% | Verified exact |
| `0x004b1410` | `InitializeControllerRecordingServiceStorage` | 2.53% | Work in progress |
| `0x004b14e0` | `ControllerRecordingService::SetUnknownWord0x2c` | 100.00% | Verified exact |
| `0x004b14f0` | `ControllerRecordingService::SetUnknownWord0xd8` | 100.00% | Verified exact |
| `0x004b1500` | `ControllerRecordingService::GetUnknownWord0xd8` | 100.00% | Verified exact |
| `0x004b1510` | `ControllerRecordingService::GetUnknownWord0x20` | 100.00% | Verified exact |
| `0x004b1520` | `ControllerRecordingService::GetRequestedInputValue` | 100.00% | Verified exact |
| `0x004b1530` | `ControllerRecordingService::SetRequestedInputValue` | 100.00% | Verified exact |
| `0x004b1550` | `ControllerRecordingService::Initialize` | 71.20% | Work in progress |
| `0x004b1700` | `ControllerRecordingService::Shutdown` | 39.76% | Work in progress |
| `0x004b17e0` | `ControllerRecordingService::AllocateRecord` | 100.00% | Verified exact |
| `0x004b1810` | `ControllerRecordingService::FindRecordByKey` | 14.29% | Work in progress |
| `0x004b1850` | `ControllerRecordingService::RemoveRecordByKey` | 41.13% | Work in progress |
| `0x004b1910` | `ControllerRecordingService::AllocateSessionRecord` | 46.81% | Work in progress |
| `0x004b1960` | `ControllerRecordingService::RemoveSessionRecord` | 35.00% | Work in progress |
| `0x004b19f0` | `ControllerRecordingService::EnumerateServiceProviders` | 40.08% | Work in progress |
| `0x004b1db0` | `ControllerRecordingService::EnumerateDevicesForProvider` | 54.87% | Work in progress |
| `0x004b1ee0` | `ControllerRecordingService::EnumerateHosts` | 62.50% | Work in progress |
| `0x004b1f80` | `ControllerRecordingService::CancelPeerOperation` | 100.00% | Verified exact |
| `0x004b1fa0` | `ControllerRecordingService::SelectServiceProvider` | 62.99% | Work in progress |
| `0x004b2160` | `ControllerRecordingService::HostSession` | 62.41% | Work in progress |
| `0x004b22c0` | `ControllerRecordingService::ConnectToSession` | 76.60% | Work in progress |
| `0x004b2340` | `ControllerRecordingService::ResetNegotiatedState` | 100.00% | Verified exact |
| `0x004b2370` | `ControllerRecordingService::RestartPeerSession` | 54.12% | Work in progress |
| `0x004b23e0` | `ControllerRecordingService::InitializePeer` | 65.22% | Work in progress |
| `0x004b2410` | `ControllerRecordingService::WaitForInput` | 100.00% | Verified exact |
| `0x004b2470` | `ControllerRecordingService::CopyDeviceNames` | 50.00% | Work in progress |
| `0x004b24f0` | `ControllerRecordingService::CopySessionNames` | 45.87% | Work in progress |
| `0x004b2580` | `ControllerRecordingService::CopySessionRecords` | 28.17% | Work in progress |
| `0x004b2670` | `ControllerRecordingService::FindRecordKeyByValue` | 44.44% | Work in progress |
| `0x004b26b0` | `ControllerRecordingService::GetOccupiedRecordKey` | 48.65% | Work in progress |
| `0x004b26f0` | `ControllerRecordingService::FindRecordForCurrentKey` | 27.27% | Work in progress |
| `0x004b2730` | `ControllerRecordingService::SetCurrentRecordName` | 16.22% | Work in progress |
| `0x004b2790` | `ControllerRecordingService::SetRecordValue` | 100.00% | Verified exact |
| `0x004b27d0` | `ControllerRecordingService::GetCurrentRecordValue` | 61.54% | Work in progress |
| `0x004b27e0` | `ControllerRecordingService::GetCurrentKey` | 100.00% | Verified exact |
| `0x004b27f0` | `ControllerRecordingService::FindOccupiedRecordValue` | 48.65% | Work in progress |
| `0x004b2830` | `ControllerRecordingService::CopyRecordValues` | 100.00% | Verified exact |
| `0x004b2870` | `ControllerRecordingService::AssignRecordOwner` | 36.36% | Work in progress |
| `0x004b28e0` | `ControllerRecordingService::CopyInputStatistics` | 100.00% | Verified exact |
| `0x004b2940` | `$CRT_CPP_Initializer(1498)` | 100.00% | Verified exact |
| `0x004b2950` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b2960` | `GetSystemClock` | 28.00% | Work in progress |
| `0x004b29b0` | `SystemClock::Initialize` | 37.88% | Work in progress |
| `0x004b2b50` | `ReturnZeroClockValue` | 100.00% | Verified exact |
| `0x004b2b60` | `GetClockCalibration` | 100.00% | Verified exact |
| `0x004b2b70` | `ResetClock` | 70.00% | Work in progress |
| `0x004b2b90` | `PushCycleCounter` | 7.41% | Work in progress |
| `0x004b2bc0` | `PopCycleCounter` | 5.71% | Work in progress |
| `0x004b2c00` | `ReadSystemClockCycles` | 80.95% | Work in progress |
| `0x004b2c40` | `QueryClockTime` | 80.00% | Work in progress |
| `0x004b2cc0` | `UpdateElapsedTime` | 100.00% | Verified exact |
| `0x004b2d10` | `$CRT_CPP_Initializer(1500)` | 100.00% | Verified exact |
| `0x004b2d20` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b2d30` | `InitializeGlobalOverlayManagerAndRegisterExit` | 100.00% | Verified exact |
| `0x004b2d40` | `InitializeGlobalOverlayManager` | 41.94% | Work in progress |
| `0x004b2da0` | `RegisterGlobalOverlayManagerExit` | 100.00% | Verified exact |
| `0x004b2db0` | `DestroyGlobalOverlayManager` | 26.67% | Work in progress |
| `0x004b2de0` | `GlobalOverlaySprite::Initialize` | 100.00% | Verified exact |
| `0x004b2e00` | `GlobalOverlaySprite::Release` | 100.00% | Verified exact |
| `0x004b2e20` | `GlobalOverlaySprite::SetVisible` | 100.00% | Verified exact |
| `0x004b2e40` | `GlobalOverlaySprite::SetPosition` | 61.05% | Work in progress |
| `0x004b2f00` | `GlobalOverlaySprite::Translate` | 71.43% | Work in progress |
| `0x004b2f30` | `GlobalOverlaySprite::SetSize` | 100.00% | Verified exact |
| `0x004b2fb0` | `GlobalOverlaySprite::GetSize` | 100.00% | Verified exact |
| `0x004b2fd0` | `GlobalOverlaySprite::GetRectangle` | 100.00% | Verified exact |
| `0x004b3000` | `GlobalOverlaySprite::SetTextureRegion` | 100.00% | Verified exact |
| `0x004b3030` | `GlobalOverlaySprite::SetTexture` | 100.00% | Verified exact |
| `0x004b3040` | `GlobalOverlaySprite::SetColor` | 100.00% | Verified exact |
| `0x004b3050` | `GlobalOverlaySprite::SetAlpha` | 100.00% | Verified exact |
| `0x004b3060` | `GlobalOverlaySprite::SetType` | 100.00% | Verified exact |
| `0x004b3070` | `GlobalOverlaySprite::SetList` | 100.00% | Verified exact |
| `0x004b3090` | `GlobalOverlaySprite::SetClipRectangle` | 100.00% | Verified exact |
| `0x004b30c0` | `GlobalOverlayManager::GlobalOverlayManager` | 15.49% | Work in progress |
| `0x004b3330` | `GlobalOverlayManagerDestroy` | 83.33% | Work in progress |
| `0x004b3370` | `GlobalOverlayManagerUpdateRecords` | 100.00% | Verified exact |
| `0x004b33b0` | `GlobalOverlayManager::AllocateSprite` | 100.00% | Verified exact |
| `0x004b33f0` | `GlobalOverlayManager::MoveSprite` | 86.27% | Work in progress |
| `0x004b3470` | `GlobalOverlayManager::AllocateRecord` | 59.57% | Work in progress |
| `0x004b34b0` | `GlobalOverlayManager::MoveRecord` | 82.35% | Work in progress |
| `0x004b3530` | `GlobalOverlayManager::SetGlobalOverlayRecordListCount` | 100.00% | Verified exact |
| `0x004b3540` | `GlobalOverlayManager::RenderGlobalOverlayPass` | 33.33% | Work in progress |
| `0x004b3880` | `GlobalOverlayManager::SetLocalizedStrings` | 100.00% | Verified exact |
| `0x004b38b0` | `GlobalOverlayManager::SetGlyphReplacementManager` | 100.00% | Verified exact |
| `0x004b38c0` | `GlobalOverlayRecord::InitializeFromParameters` | 42.11% | Work in progress |
| `0x004b3920` | `GlobalOverlayRecord::Release` | 100.00% | Verified exact |
| `0x004b3950` | `GlobalOverlayRecord::SetSelectionGridTextVisible` | 100.00% | Verified exact |
| `0x004b3980` | `GlobalOverlayRecord::InitializeText` | 43.86% | Work in progress |
| `0x004b3b10` | `GlobalOverlayRecord::InitializeTextByIndex` | 75.76% | Work in progress |
| `0x004b3b70` | `GlobalOverlayRecord::InitializeNarrowText` | 100.00% | Verified exact |
| `0x004b3bb0` | `GlobalOverlayRecord::AppendText` | 42.11% | Work in progress |
| `0x004b3cc0` | `GlobalOverlayRecord::AppendTextByIndex` | 75.00% | Work in progress |
| `0x004b3d00` | `GlobalOverlayRecord::AppendNarrowText` | 100.00% | Verified exact |
| `0x004b3d40` | `GlobalOverlayRecord::SetPosition` | 94.12% | Work in progress |
| `0x004b3dc0` | `GlobalOverlayRecord::Translate` | 75.00% | Work in progress |
| `0x004b3df0` | `GlobalOverlayRecord::SetColor` | 100.00% | Verified exact |
| `0x004b3e00` | `GlobalOverlayRecord::SetAlpha` | 100.00% | Verified exact |
| `0x004b3e10` | `GlobalOverlayRecord::SetList` | 100.00% | Verified exact |
| `0x004b3e40` | `GlobalOverlayRecord::SetFont` | 100.00% | Verified exact |
| `0x004b3e50` | `GlobalOverlayRecord::SetScale` | 77.27% | Work in progress |
| `0x004b3ea0` | `GlobalOverlayRecord::GetEffectiveScale` | 100.00% | Verified exact |
| `0x004b3ec0` | `GlobalOverlayRecord::GetLineHeight` | 100.00% | Verified exact |
| `0x004b3ee0` | `GlobalOverlayRecord::SetClipRectangle` | 100.00% | Verified exact |
| `0x004b3f10` | `GlobalOverlayRecord::GetTextLength` | 100.00% | Verified exact |
| `0x004b3f30` | `GlobalOverlayRecord::GetRectangle` | 56.72% | Work in progress |
| `0x004b3fd0` | `DrawGlobalOverlayText` | 13.74% | Work in progress |
| `0x004b43d0` | `AdvanceGlobalOverlayText` | 53.12% | Work in progress |
| `0x004b44e0` | `MeasureGlobalOverlayText` | 29.66% | Work in progress |
| `0x004b4670` | `$CRT_CPP_Initializer(1505)` | 100.00% | Verified exact |
| `0x004b4680` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b4690` | `FUN_004b4690` | 100.00% | Verified exact |
| `0x004b46c0` | `CreateNativeWindow` | 98.97% | Work in progress |
| `0x004b4750` | `RegisterNativeWindowClass` | 32.00% | Work in progress |
| `0x004b4800` | `CreateNativeWindowEx` | 48.07% | Work in progress |
| `0x004b49e0` | `FUN_004b49e0` | 100.00% | Verified exact |
| `0x004b4a60` | `FUN_004b4a60` | 100.00% | Verified exact |
| `0x004b4a80` | `FUN_004b4a80` | 100.00% | Verified exact |
| `0x004b4b30` | `FUN_004b4b30` | 100.00% | Verified exact |
| `0x004b4b80` | `GetWindowWidth` | 100.00% | Verified exact |
| `0x004b4bb0` | `GetWindowHeight` | 100.00% | Verified exact |
| `0x004b4be0` | `GetWindowLeft` | 100.00% | Verified exact |
| `0x004b4c00` | `GetWindowTop` | 100.00% | Verified exact |
| `0x004b4c20` | `GetWindowOwner` | 100.00% | Verified exact |
| `0x004b4c30` | `GetWindowStyle` | 100.00% | Verified exact |
| `0x004b4c40` | `SetWindowWidth` | 100.00% | Verified exact |
| `0x004b4cd0` | `SetWindowHeight` | 100.00% | Verified exact |
| `0x004b4d60` | `ExpandChildWindowBounds` | 100.00% | Verified exact |
| `0x004b4de0` | `FitWindowToChildren` | 100.00% | Verified exact |
| `0x004b4e80` | `ScreenRectToClient` | 100.00% | Verified exact |
| `0x004b4ef0` | `$CRT_CPP_Initializer(1507)` | 100.00% | Verified exact |
| `0x004b4f00` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b4f10` | `$CRT_CPP_Initializer(1509)` | 100.00% | Verified exact |
| `0x004b4f20` | `$CRT_CPP_Initializer(1510)` | 0.00% | Reviewed near match |
| `0x004b53a0` | `KillBox::Contains` | 100.00% | Verified exact |
| `0x004b5460` | `KillSphereSupervisor::KillSphereSupervisor` | 86.67% | Work in progress |
| `0x004b5490` | `KillSphereSupervisor::Initialize` | 92.31% | Work in progress |
| `0x004b54c0` | `KillSphereSupervisor::Remove` | 100.00% | Verified exact |
| `0x004b5510` | `KillSphereSupervisor::AddSphere` | 100.00% | Verified exact |
| `0x004b5540` | `KillSphereSupervisor::AddBox` | 100.00% | Verified exact |
| `0x004b5570` | `KillSphereSupervisor::RemoveSphere` | 100.00% | Verified exact |
| `0x004b5590` | `KillSphereSupervisor::RemoveBox` | 100.00% | Verified exact |
| `0x004b55c0` | `KillSphereSupervisor::Contains` | 64.35% | Work in progress |
| `0x004b5680` | `AISection::AISection` | 100.00% | Verified exact |
| `0x004b57d0` | `$CRT_CPP_Initializer(1511)` | 100.00% | Verified exact |
| `0x004b57e0` | `Static initializer for g_aiQuadControlPointModelPath` | 100.00% | Verified exact |
| `0x004b57f0` | `AIQuad::AIQuad` | 88.89% | Work in progress |
| `0x004b5860` | `DestroyAIQuad` | 100.00% | Verified exact |
| `0x004b59f0` | `RemoveAIQuad` | 83.33% | Work in progress |
| `0x004b5a50` | `AIQuad::~AIQuad` | 100.00% | Verified exact |
| `0x004b5a60` | `AIQuad::MakeModel` | 53.86% | Work in progress |
| `0x004b5f10` | `SourceVertexLayout::Initialize` | 100.00% | Verified exact |
| `0x004b5fd0` | `EditorModelTextureSlot::Set` | 100.00% | Verified exact |
| `0x004b5ff0` | `AISupervisor::AISupervisor` | 100.00% | Verified exact |
| `0x004b6060` | `InitializeAISupervisor` | 95.83% | Work in progress |
| `0x004b60c0` | `FUN_004b60c0` | 100.00% | Verified exact |
| `0x004b60d0` | `AddAISupervisorObject` | 71.93% | Work in progress |
| `0x004b61b0` | `ChangeAISupervisorObject` | 100.00% | Verified exact |
| `0x004b61f0` | `GetAISupervisorObject` | 56.52% | Work in progress |
| `0x004b6230` | `AISupervisor::AdvanceAIRoutePosition` | 46.39% | Work in progress |
| `0x004b6450` | `AISupervisor::ChooseNextAISection` | 35.20% | Work in progress |
| `0x004b66f0` | `AISupervisor::CountAISectionSteps` | 53.63% | Work in progress |
| `0x004b67f0` | `AISupervisor::GetAIRouteDirection` | 71.36% | Work in progress |
| `0x004b6930` | `AISupervisor::FindAIRoutePosition` | 52.75% | Work in progress |
| `0x004b6a60` | `AISupervisor::IsRoutePositionAhead` | 100.00% | Verified exact |
| `0x004b6b30` | `AISupervisor::FindSectionDepthForward` | 88.14% | Work in progress |
| `0x004b6bc0` | `AISupervisor::FindAISectionDepthBackward` | 88.14% | Work in progress |
| `0x004b6c50` | `$CRT_CPP_Initializer(1513)` | 100.00% | Verified exact |
| `0x004b6c60` | `$CRT_CPP_Initializer(1514)` | 100.00% | Verified exact |
| `0x004b6cf0` | `$CRT_CPP_Initializer(1515)` | 100.00% | Verified exact |
| `0x004b6d00` | `Static initializer for g_aiSectionFactoryRegistration` | 100.00% | Verified exact |
| `0x004b6d20` | `ConstructAISection` | 85.71% | Work in progress |
| `0x004b6d60` | `$CRT_CPP_Initializer(1517)` | 100.00% | Verified exact |
| `0x004b6d70` | `$CRT_CPP_Initializer(1518)` | 100.00% | Verified exact |
| `0x004b6dc0` | `$CRT_CPP_Initializer(1519)` | 100.00% | Verified exact |
| `0x004b6dd0` | `Static initializer for g_killSphereFactoryRegistration` | 100.00% | Verified exact |
| `0x004b6e70` | `$CRT_CPP_Initializer(1521)` | 100.00% | Verified exact |
| `0x004b6e80` | `Static initializer for g_killBoxFactoryRegistration` | 100.00% | Verified exact |
| `0x004b6f40` | `$CRT_CPP_Initializer(1523)` | 100.00% | Verified exact |
| `0x004b6f50` | `Static initializer for g_killSphereSupervisorFactoryRegistration` | 100.00% | Verified exact |
| `0x004b6fa0` | `GatherAIObjectNeighbours` | 42.89% | Work in progress |
| `0x004b7250` | `AIObject::GetAIObjectPathOffset` | 78.41% | Work in progress |
| `0x004b73d0` | `ClassifyAIObjectDirection` | 50.52% | Work in progress |
| `0x004b7530` | `$CRT_CPP_Initializer(1525)` | 100.00% | Verified exact |
| `0x004b7540` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b7550` | `LocalizedStringTable::LocalizedStringTable` | 100.00% | Verified exact |
| `0x004b75c0` | `LocalizedStringTable::Load` | 70.59% | Work in progress |
| `0x004b7740` | `LocalizedStringTable::Release` | 63.64% | Work in progress |
| `0x004b77b0` | `LocalizedStringTable::SelectLanguage` | 50.60% | Work in progress |
| `0x004b78c0` | `LocalizedStringTable::GetString` | 100.00% | Verified exact |
| `0x004b7910` | `FindNpcTextStringByName` | 87.50% | Work in progress |
| `0x004b79c0` | `LocalizedStringTable::BuildLanguagePath` | 100.00% | Verified exact |
| `0x004b7a60` | `LocalizedStringTable::BuildSortedIndex` | 87.06% | Work in progress |
| `0x004b7b60` | `$CRT_CPP_Initializer(1527)` | 100.00% | Verified exact |
| `0x004b7b70` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b7b80` | `InputController::InputController` | 95.24% | Work in progress |
| `0x004b7c20` | `InputController::~InputController` | 100.00% | Verified exact |
| `0x004b7c50` | `InputControllerManager::InitializeTiming` | 100.00% | Verified exact |
| `0x004b7c70` | `InputControllerManager::ResetRecording` | 28.38% | Work in progress |
| `0x004b7d40` | `InputControllerManager::Shutdown` | 100.00% | Verified exact |
| `0x004b7d80` | `InputController::SetOwner` | 100.00% | Verified exact |
| `0x004b7da0` | `InputController::AppendBinding` | 100.00% | Verified exact |
| `0x004b7dd0` | `InputController::GetControllerInputDevice` | 89.66% | Work in progress |
| `0x004b7e30` | `InputController::GetBinding` | 100.00% | Verified exact |
| `0x004b7e40` | `InputController::GetRecordedInput` | 71.11% | Work in progress |
| `0x004b7eb0` | `InputController::GetCurrentInput` | 65.57% | Work in progress |
| `0x004b7f20` | `InputController::RecordInputRange` | 100.00% | Verified exact |
| `0x004b7f60` | `InputControllerManager::FindOrCreateController` | 71.11% | Work in progress |
| `0x004b8010` | `InputControllerManager::RebindController` | 53.33% | Work in progress |
| `0x004b8040` | `InputControllerManager::ConfigureController` | 53.24% | Work in progress |
| `0x004b8220` | `InputControllerManager::AppendControllerBinding` | 66.67% | Work in progress |
| `0x004b8250` | `InputControllerManager::GetControllerInputForOwner` | 57.14% | Work in progress |
| `0x004b8460` | `InputControllerManager::GetTimingState` | 34.85% | Work in progress |
| `0x004b8520` | `InputControllerManager::GetElapsedTime` | 45.45% | Work in progress |
| `0x004b8570` | `InputControllerManager::GetCurrentFrame` | 100.00% | Verified exact |
| `0x004b85a0` | `InputControllerManager::PollInput` | 59.44% | Work in progress |
| `0x004b86f0` | `InputControllerManager::PollController` | 13.09% | Work in progress |
| `0x004b8f40` | `InputControllerManager::SetPaused` | 79.72% | Work in progress |
| `0x004b9040` | `InputControllerManager::GetInputRequestElapsedTime` | 38.46% | Work in progress |
| `0x004b90b0` | `InputControllerManager::SaveControlData` | 53.52% | Work in progress |
| `0x004b9190` | `InputControllerManager::LoadControlData` | 77.92% | Work in progress |
| `0x004b9280` | `AreMenuControllersReady` | 100.00% | Verified exact |
| `0x004b92b0` | `SecondaryManagerMediaSlot::Decode` | 93.10% | Work in progress |
| `0x004b9370` | `SecondaryManagerMediaSlot::MergeSecondaryMediaSlot` | 100.00% | Verified exact |
| `0x004b93b0` | `$CRT_CPP_Initializer(1529)` | 100.00% | Verified exact |
| `0x004b93c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b93e0` | `InitializeInputControllerManagerStorage` | 66.67% | Work in progress |
| `0x004b94c0` | `InputControllerManager::AcquirePollMutex` | 100.00% | Verified exact |
| `0x004b94e0` | `InputControllerManager::ReleasePollMutex` | 100.00% | Verified exact |
| `0x004b9500` | `InputControllerManager::InitializePolling` | 100.00% | Verified exact |
| `0x004b9560` | `InputControllerManager::StopPolling` | 80.65% | Work in progress |
| `0x004b95b0` | `ControllerPollTimerCallback` | 100.00% | Verified exact |
| `0x004b95c0` | `$CRT_CPP_Initializer(1533)` | 100.00% | Verified exact |
| `0x004b95d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b95e0` | `InitializeCollisionServices` | 50.79% | Work in progress |
| `0x004b96d0` | `DestroyCollisionServiceObject` | 100.00% | Verified exact |
| `0x004b96f0` | `CollisionContact::SwapParticipants` | 92.41% | Work in progress |
| `0x004b97f0` | `LoadCollisionResource` | 100.00% | Verified exact |
| `0x004b9810` | `CreateCollisionProxy` | 100.00% | Verified exact |
| `0x004b9830` | `DetachCollisionProxy` | 100.00% | Verified exact |
| `0x004b9850` | `AttachCollisionProxy` | 100.00% | Verified exact |
| `0x004b9870` | `DestroyCollisionProxy` | 100.00% | Verified exact |
| `0x004b9890` | `ReleaseCollisionResource` | 100.00% | Verified exact |
| `0x004b98b0` | `AddTerrainToCollision` | 100.00% | Verified exact |
| `0x004b98d0` | `GenerateCollisionBoundingBox` | 100.00% | Verified exact |
| `0x004b9900` | `CollisionServiceObject::SetCollisionProxyModel` | 66.67% | Work in progress |
| `0x004b9920` | `$CRT_CPP_Initializer(1535)` | 100.00% | Verified exact |
| `0x004b9930` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b9940` | `GameFloatRandom::Initialize` | 100.00% | Verified exact |
| `0x004b9980` | `GameIntegerRandom::Initialize` | 100.00% | Verified exact |
| `0x004b99b0` | `GetGameRandomState` | 95.83% | Reviewed near match |
| `0x004b9a20` | `$CRT_CPP_Initializer(1537)` | 100.00% | Verified exact |
| `0x004b9a30` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004b9a40` | `$CRT_CPP_Initializer(1539)` | 100.00% | Verified exact |
| `0x004b9a50` | `$CRT_CPP_Initializer(1540)` | 100.00% | Verified exact |
| `0x004b9d40` | `$CRT_CPP_Initializer(1541)` | 100.00% | Verified exact |
| `0x004b9d50` | `Static initializer for g_secondaryRenderPhysicalParameters` | 100.00% | Verified exact |
| `0x004b9e40` | `ConstructSecondaryRenderOwner` | 47.62% | Work in progress |
| `0x004ba100` | `GetSecondaryRenderOwnerSize` | 100.00% | Verified exact |
| `0x004ba110` | `GetSecondaryRenderOwnerCategory` | 100.00% | Verified exact |
| `0x004ba120` | `GetSecondaryRenderFollowMode` | 100.00% | Verified exact |
| `0x004ba130` | `GetSecondaryRenderZero` | 100.00% | Verified exact |
| `0x004ba140` | `DestroySecondaryRenderOwner` | 100.00% | Verified exact |
| `0x004ba160` | `SecondaryRenderOwner::Destruct` | 72.34% | Work in progress |
| `0x004ba1c0` | `InitializeSecondaryRenderOwner` | 60.98% | Work in progress |
| `0x004ba270` | `GameObjectBaseRemove` | 100.00% | Verified exact |
| `0x004ba280` | `PrepareGameObjectForRendering` | 42.03% | Work in progress |
| `0x004ba370` | `GetGameObjectViewDepth` | 97.44% | Reviewed near match |
| `0x004ba3b0` | `GameObjectView::UpdateGameObjectRenderGeometry` | 24.48% | Work in progress |
| `0x004ba810` | `GameObjectView::SetGameObjectViewport` | 33.90% | Work in progress |
| `0x004ba870` | `ApplySecondaryRenderOwnerTransform` | 33.68% | Work in progress |
| `0x004ba930` | `UpdateSecondaryRenderOwner` | 75.82% | Work in progress |
| `0x004ba9f0` | `UpdateScheduledOwnerVelocity` | 30.30% | Work in progress |
| `0x004baa90` | `SecondaryRenderOwner::AttachSecondaryRenderOwner` | 40.00% | Work in progress |
| `0x004bab40` | `GetSecondaryFollowOffsets` | 100.00% | Verified exact |
| `0x004bab60` | `SecondaryRenderOwner::FollowSecondaryRenderOwner` | 23.53% | Work in progress |
| `0x004bac60` | `GetSecondaryChaseOffsets` | 100.00% | Verified exact |
| `0x004bac80` | `SecondaryRenderOwner::ChaseSecondaryRenderOwner` | 27.88% | Work in progress |
| `0x004bade0` | `SecondaryRenderOwner::FlySecondaryRenderOwner` | 35.96% | Work in progress |
| `0x004baf90` | `SecondaryRenderOwner::TrackSecondaryRenderOwner` | 27.24% | Work in progress |
| `0x004bb120` | `SetGameObjectLookAt` | 88.31% | Work in progress |
| `0x004bb190` | `UpdateSecondaryRenderLifecycle` | 50.00% | Work in progress |
| `0x004bb1a0` | `DestroySecondaryRenderLifecycle` | 0.00% | Work in progress |
| `0x004bb1b0` | `$CRT_CPP_Initializer(1543)` | 100.00% | Verified exact |
| `0x004bb1c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004bb1d0` | `$CRT_CPP_Initializer(1545)` | 100.00% | Verified exact |
| `0x004bb1e0` | `Static initializer for g_screenshotDirectory` | 100.00% | Verified exact |
| `0x004bb1f0` | `SetScreenshotDirectory` | 100.00% | Verified exact |
| `0x004bb210` | `CaptureScreenshot` | 45.60% | Work in progress |
| `0x004bb640` | `$CRT_CPP_Initializer(1547)` | 100.00% | Verified exact |
| `0x004bb650` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004bb660` | `$CRT_CPP_Initializer(1549)` | 0.00% | Reviewed near match |
| `0x004bb670` | `InitializeGlobalPauseController` | 48.39% | Work in progress |
| `0x004bb6d0` | `RegisterGlobalPauseControllerExit` | 100.00% | Verified exact |
| `0x004bb6e0` | `DestroyGlobalPauseController` | 100.00% | Verified exact |
| `0x004bb6f0` | `GlobalPauseController::GlobalPauseController` | 100.00% | Verified exact |
| `0x004bb740` | `GlobalPauseController::SetObserver` | 100.00% | Verified exact |
| `0x004bb750` | `GlobalPauseController::ClearObserver` | 100.00% | Verified exact |
| `0x004bb760` | `GlobalPauseController::RequestPauseForObject` | 100.00% | Verified exact |
| `0x004bb780` | `GlobalPauseController::RequestSecondaryPauseLeave` | 100.00% | Verified exact |
| `0x004bb7a0` | `GlobalPauseController::EnterPause` | 100.00% | Verified exact |
| `0x004bb7f0` | `GlobalPauseController::LeavePause` | 100.00% | Verified exact |
| `0x004bb850` | `GlobalPauseController::Update` | 97.14% | Work in progress |
| `0x004bb8f0` | `GlobalPauseController::SetDeadline` | 100.00% | Verified exact |
| `0x004bb910` | `GlobalPauseController::IsBeforeDeadline` | 60.71% | Work in progress |
| `0x004bb970` | `GlobalPauseController::ClearEnterRequest` | 100.00% | Verified exact |
| `0x004bb980` | `RegisterGamePauseObserver` | 100.00% | Verified exact |
| `0x004bb990` | `ClearGamePauseObserver` | 100.00% | Verified exact |
| `0x004bb9a0` | `GamePauseObserver::SetMode` | 100.00% | Verified exact |
| `0x004bb9b0` | `AdvancePauseOverlays` | 100.00% | Verified exact |
| `0x004bb9f0` | `CheckPoint::Construct` | 42.16% | Work in progress |
| `0x004bbb10` | `InitializeCheckPoint` | 82.35% | Work in progress |
| `0x004bbb70` | `CheckPoint::TestCrossing` | 47.08% | Work in progress |
| `0x004bbf60` | `CheckPointSupervisor::CheckPointSupervisor` | 64.65% | Work in progress |
| `0x004bc000` | `DestroyCheckPointSupervisor` | 100.00% | Verified exact |
| `0x004bc020` | `CheckPointSupervisor::~CheckPointSupervisor` | 0.00% | Work in progress |
| `0x004bc110` | `CheckPointSupervisorShutDownObject` | 65.62% | Work in progress |
| `0x004bc160` | `CheckPointSupervisor::Restart` | 100.00% | Verified exact |
| `0x004bc580` | `FUN_004bc580` | 100.00% | Verified exact |
| `0x004bc5a0` | `CheckPointSupervisor::AddRacer` | 87.21% | Work in progress |
| `0x004bc690` | `CheckPointSupervisor::ChangeRacer` | 84.62% | Work in progress |
| `0x004bc700` | `CheckPointSupervisor::StopTimers` | 93.55% | Work in progress |
| `0x004bc760` | `CheckPointSupervisor::StartTimers` | 100.00% | Verified exact |
| `0x004bc7a0` | `CheckPointSupervisor::ComputeProgress` | 79.67% | Work in progress |
| `0x004bc860` | `CheckPointSupervisor::DrawDebug` | 51.03% | Work in progress |
| `0x004bca20` | `CheckPointRacer::Construct` | 79.41% | Work in progress |
| `0x004bca80` | `CheckPointRacer::GetDirectionToNext` | 66.67% | Work in progress |
| `0x004bcb10` | `CheckPointRacer::Reset` | 61.76% | Work in progress |
| `0x004bcba0` | `CheckPointRacer::CompleteLap` | 100.00% | Verified exact |
| `0x004bcc10` | `$CRT_CPP_Initializer(1554)` | 100.00% | Verified exact |
| `0x004bcc20` | `Static initializer for g_checkPointSupervisorFactoryRegistration` | 100.00% | Verified exact |
| `0x004bccb0` | `$CRT_CPP_Initializer(1556)` | 100.00% | Verified exact |
| `0x004bccc0` | `Static initializer for g_checkPointFactoryRegistration` | 100.00% | Verified exact |
| `0x004bcd80` | `CarDisplayModelTargetDestroy` | 0.00% | Work in progress |
| `0x004bcd90` | `$CRT_CPP_Initializer(1558)` | 100.00% | Verified exact |
| `0x004bcda0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004bce10` | `ConstructFoyerModelRenderObject` | 21.05% | Work in progress |
| `0x004bcea0` | `FoyerModelRenderObject::Destruct` | 51.85% | Work in progress |
| `0x004bced0` | `InitializeFoyerModelRenderObject` | 90.91% | Work in progress |
| `0x004bcef0` | `CarDisplayModelRemove` | 100.00% | Verified exact |
| `0x004bcf10` | `IntegrateFoyerModelRenderMotion` | 100.00% | Verified exact |
| `0x004bcf20` | `ApplyFoyerModelRenderForces` | 100.00% | Verified exact |
| `0x004bcf30` | `UpdateFoyerModelRenderRegion` | 40.00% | Work in progress |
| `0x004bcf60` | `DrawFoyerModelRenderObject` | 55.81% | Work in progress |
| `0x004bd010` | `$CRT_CPP_Initializer(1563)` | 100.00% | Verified exact |
| `0x004bd020` | `Static initializer for g_generalMobileFactoryRegistration` | 100.00% | Verified exact |
| `0x004bd040` | `ConstructGeneralMobile` | 83.33% | Work in progress |
| `0x004bd0c0` | `FUN_004bd0c0` | 100.00% | Verified exact |
| `0x004bd0d0` | `GameObjectFactoryRegistry::Register` | 76.60% | Work in progress |
| `0x004bd150` | `GameObjectFactoryRegistry::Find` | 45.33% | Work in progress |
| `0x004bd1b0` | `GameObjectFactoryRegistry::ObjectFactory` | 84.00% | Work in progress |
| `0x004bd200` | `GameObjectFactoryEntry::GameObjectFactoryEntry` | 36.84% | Work in progress |
| `0x004bd270` | `$CRT_CPP_Initializer(1571)` | 50.00% | Reviewed near match |
| `0x004bd280` | `FoyerSceneCirclePool::FoyerSceneCirclePool` | 42.86% | Work in progress |
| `0x004bd2c0` | `$CRT_CPP_Initializer(1573)` | 75.00% | Reviewed near match |
| `0x004bd2e0` | `FoyerSceneCirclePool::Initialize` | 14.74% | Work in progress |
| `0x004bd380` | `FoyerSceneCirclePool::Remove` | 100.00% | Verified exact |
| `0x004bd3b0` | `FoyerSceneCirclePool::GetAllocationSize` | 100.00% | Verified exact |
| `0x004bd3c0` | `FoyerSceneCirclePool::UpdateRecords` | 77.55% | Work in progress |
| `0x004bd3f0` | `FoyerSceneCirclePool::DrawRecords` | 34.34% | Work in progress |
| `0x004bd480` | `FoyerSceneCirclePool::AddObject` | 100.00% | Verified exact |
| `0x004bd4a0` | `FoyerSceneCirclePool::RemoveObject` | 100.00% | Verified exact |
| `0x004bd4f0` | `FoyerSceneCirclePool::AllocateRecord` | 34.67% | Work in progress |
| `0x004bd590` | `FoyerSceneCirclePool::FreeRecord` | 95.00% | Reviewed near match |
| `0x004bd5d0` | `$CRT_CPP_Initializer(1574)` | 100.00% | Verified exact |
| `0x004bd5e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004bd5f0` | `RendererLookupTableState::Initialize` | 58.44% | Work in progress |
| `0x004bd6d0` | `RendererLookupTableState::ReleaseStorage` | 66.67% | Work in progress |
| `0x004bd710` | `RendererLookupTableState::Clear` | 84.21% | Work in progress |
| `0x004bd770` | `RendererLookupTableState::Insert` | 60.00% | Work in progress |
| `0x004bd7c0` | `RendererLookupTableState::InsertOrdered` | 100.00% | Verified exact |
| `0x004bd830` | `RendererLookupTableState::InsertLinear` | 76.36% | Work in progress |
| `0x004bd870` | `RendererLookupTableState::FlushOrderedEntries` | 58.18% | Work in progress |
| `0x004bd8c0` | `RendererLookupTableState::FlushBucketedEntries` | 81.48% | Work in progress |
| `0x004bd900` | `RendererLookupTableState::FlushDeferredDrawResources` | 22.11% | Work in progress |
| `0x004bda20` | `DisplayRenderer::DrawLookupEntry` | 17.76% | Work in progress |
| `0x004bdf00` | `GetModelPointSortKey` | 88.00% | Work in progress |
| `0x004bdf30` | `GetModelDepthSortKey` | 88.46% | Work in progress |
| `0x004bdf80` | `RendererIndexBuffer::FillGridStripIndices` | 22.76% | Work in progress |
| `0x004be020` | `RendererIndexBuffer::ReadIndices` | 100.00% | Verified exact |
| `0x004be050` | `DisplayRenderer::LoadRendererMaterial` | 17.91% | Work in progress |
| `0x004be0a0` | `DisplayRenderer::InitialiseGeneric` | 61.77% | Work in progress |
| `0x004be2f0` | `RendererResourceCacheEntry::RendererResourceCacheEntry` | 27.27% | Work in progress |
| `0x004be320` | `RendererAuxiliaryResourceRecord::InitializeHeader` | 100.00% | Verified exact |
| `0x004be330` | `DisplayRenderer::ShutdownResources` | 67.00% | Work in progress |
| `0x004be460` | `BuildAnimationHueColor` | 79.83% | Work in progress |
| `0x004be5b0` | `DisplayRenderer::RegisterRendererTerrain` | 100.00% | Verified exact |
| `0x004be5e0` | `DisplayRenderer::UnregisterRendererTerrain` | 32.61% | Work in progress |
| `0x004be650` | `RendererInitialiseProjectedShadows` | 15.13% | Work in progress |
| `0x004be860` | `DisplayRenderer::ReleaseSharedShadowGeometry` | 49.12% | Work in progress |
| `0x004be8d0` | `DisplayRenderer::BuildRendererShellPacket` | 58.28% | Work in progress |
| `0x004bec30` | `DisplayRenderer::ApplyMenuGraphicsQuality` | 93.75% | Work in progress |
| `0x004becc0` | `$CRT_CPP_Initializer(1576)` | 100.00% | Verified exact |
| `0x004becd0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004bece0` | `GameLightProperties::AllocateSecondaryLightProperties` | 100.00% | Verified exact |
| `0x004bed00` | `GameLightProperties::ReleaseSecondaryLightProperties` | 100.00% | Verified exact |
| `0x004bed30` | `GameLightProperties::SetEnabled` | 84.21% | Work in progress |
| `0x004bedb0` | `GameAmbientLight::ApplyToRenderer` | 26.42% | Work in progress |
| `0x004bee30` | `GamePointLight::UpdateRendererLight` | 87.76% | Work in progress |
| `0x004beef0` | `CopyGameLightProperties` | 87.80% | Work in progress |
| `0x004bef60` | `GameDirectionalLight::UpdateRendererLight` | 91.67% | Work in progress |
| `0x004befe0` | `GameSpotLight::UpdateRendererLight` | 94.34% | Work in progress |
| `0x004bf0a0` | `DisplayRenderer::AllocateSecondaryRendererLight` | 63.33% | Work in progress |
| `0x004bf0f0` | `DisplayRenderer::ReleaseSecondaryRendererLight` | 92.06% | Work in progress |
| `0x004bf150` | `DisplayRenderer::SelectLights` | 31.59% | Work in progress |
| `0x004bf6e0` | `DisplayRenderer::ReapplyLights` | 69.44% | Work in progress |
| `0x004bf7a0` | `DisplayRenderer::GetLightData` | 100.00% | Verified exact |
| `0x004bf7c0` | `DisplayRenderer::UpdateLightPose` | 30.99% | Work in progress |
| `0x004bf840` | `DisplayRenderer::GetLightRecord` | 100.00% | Verified exact |
| `0x004bf860` | `DisplayRenderer::GetMaximumDirectionalLightIntensity` | 42.72% | Work in progress |
| `0x004bf900` | `$CRT_CPP_Initializer(1578)` | 100.00% | Verified exact |
| `0x004bf910` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004bf920` | `RendererTextureRecord::LoadMipSidecar` | 89.16% | Work in progress |
| `0x004bfa60` | `RendererTextureRecord::EnsureMipSidecar` | 100.00% | Verified exact |
| `0x004bfb50` | `DisplayRenderer::FindOrCreateTextureRecord` | 23.90% | Work in progress |
| `0x004bfce0` | `RendererTextureRecord::SetResourcePath` | 80.46% | Work in progress |
| `0x004bfd70` | `RendererTextureRecord::Load` | 32.88% | Work in progress |
| `0x004bffb0` | `GetTexturePathHash` | 100.00% | Verified exact |
| `0x004bffd0` | `RendererTextureRecord::MatchesResource` | 100.00% | Verified exact |
| `0x004c0050` | `ReleaseRendererTextureResource` | 28.57% | Work in progress |
| `0x004c0070` | `RendererResourceCacheEntry::SetPath` | 100.00% | Verified exact |
| `0x004c00c0` | `RendererResourceCacheEntry::LoadAnimation` | 30.12% | Work in progress |
| `0x004c03c0` | `RendererResourceCacheEntry::AdvanceFrame` | 66.67% | Work in progress |
| `0x004c0450` | `RendererResourceCacheEntry::ReleaseAnimationReferences` | 100.00% | Verified exact |
| `0x004c04a0` | `SelectResourceCacheAnimationFraction` | 100.00% | Verified exact |
| `0x004c0510` | `RendererAuxiliaryResourceRecord::InitializeFrom` | 48.15% | Work in progress |
| `0x004c05e0` | `RendererAuxiliaryResourceRecord::Matches` | 47.93% | Work in progress |
| `0x004c0670` | `RendererAuxiliaryResourceRecord::SetCallback` | 61.54% | Work in progress |
| `0x004c06d0` | `DisplayRenderer::GetAuxiliaryResource` | 100.00% | Verified exact |
| `0x004c06f0` | `DisplayRenderer::FindAuxiliaryResource` | 100.00% | Verified exact |
| `0x004c0770` | `DisplayRenderer::AcquireAuxiliaryResource` | 36.24% | Work in progress |
| `0x004c0910` | `DisplayRenderer::UpdateAnimatedResources` | 100.00% | Verified exact |
| `0x004c09a0` | `DisplayRenderer::FindOrAllocateTextureResource` | 44.59% | Work in progress |
| `0x004c0a60` | `DisplayRenderer::AddTextureReference` | 93.02% | Work in progress |
| `0x004c0ae0` | `DisplayRenderer::FindTextureReferenceById` | 44.44% | Work in progress |
| `0x004c0b30` | `DisplayRenderer::FindTextureReference` | 55.81% | Work in progress |
| `0x004c0b70` | `DisplayRenderer::CreateTextureResource` | 13.55% | Work in progress |
| `0x004c0ec0` | `DisplayRenderer::AddSecondaryRendererTextureReference` | 100.00% | Verified exact |
| `0x004c0ee0` | `DisplayRenderer::ReleaseTextureResourceReference` | 76.47% | Work in progress |
| `0x004c1050` | `DisplayRenderer::ReleaseAuxiliaryResource` | 45.65% | Work in progress |
| `0x004c10d0` | `DisplayRenderer::RegisterResourceCallback` | 100.00% | Verified exact |
| `0x004c1150` | `DisplayRenderer::UnregisterResourceCallback` | 38.53% | Work in progress |
| `0x004c11e0` | `RendererAuxiliaryResourceRecord::InitializeMaterial` | 22.60% | Work in progress |
| `0x004c14f0` | `DisplayRenderer::SetResourceLoadMode` | 100.00% | Verified exact |
| `0x004c1540` | `DisplayRenderer::SetSkyBoxTextures` | 54.55% | Work in progress |
| `0x004c1630` | `$CRT_CPP_Initializer(1580)` | 100.00% | Verified exact |
| `0x004c1640` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c1650` | `MenuTimeText::MenuTimeText` | 91.67% | Work in progress |
| `0x004c1680` | `MenuTimeText::FillDigits` | 50.00% | Work in progress |
| `0x004c16a0` | `MenuTimeText::SetSeconds` | 100.00% | Verified exact |
| `0x004c17b0` | `LapTimer::LapTimer` | 87.67% | Work in progress |
| `0x004c18c0` | `DestroyLapTimer` | 100.00% | Verified exact |
| `0x004c18e0` | `InitializeLapTimer` | 100.00% | Verified exact |
| `0x004c1920` | `LapTimer::~LapTimer` | 100.00% | Verified exact |
| `0x004c1930` | `LapTimer::CompleteLap` | 88.55% | Work in progress |
| `0x004c1a10` | `LapTimerManager::LapTimerManager` | 78.43% | Work in progress |
| `0x004c1be0` | `LapTimerManager::Allocate` | 53.06% | Work in progress |
| `0x004c1c50` | `LapTimerManager::AssignStorage` | 100.00% | Verified exact |
| `0x004c1cd0` | `ConstructSecondaryContentArchiveManager` | 100.00% | Verified exact |
| `0x004c1ce0` | `DestroySecondaryContentArchiveManager` | 100.00% | Verified exact |
| `0x004c1d00` | `CreateSecondaryLanguageRecord` | 100.00% | Verified exact |
| `0x004c1d10` | `QuerySecondaryLanguageRecord` | 100.00% | Verified exact |
| `0x004c1d20` | `SecondaryContentArchiveThreeArguments` | 100.00% | Verified exact |
| `0x004c1d30` | `GetSecondaryContentArchiveManager` | 100.00% | Verified exact |
| `0x004c1d70` | `OnSecondaryContentArchiveExit` | 100.00% | Verified exact |
| `0x004c1d80` | `$CRT_CPP_Initializer(1584)` | 100.00% | Verified exact |
| `0x004c1d90` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c1da0` | `UpdateFoyerTemplateInstance` | 100.00% | Verified exact |
| `0x004c1e10` | `GameAnimatedObject::SetFrozen` | 75.47% | Work in progress |
| `0x004c1e70` | `UpdateFoyerTemplateAttachment` | 56.67% | Work in progress |
| `0x004c1ee0` | `FoyerTemplateInstance::FoyerTemplateInstance` | 63.33% | Work in progress |
| `0x004c1f40` | `GetFoyerTemplateInstanceObjectSize` | 100.00% | Verified exact |
| `0x004c1f50` | `FoyerTemplateInstance::Initialize` | 44.49% | Work in progress |
| `0x004c2280` | `FoyerTemplateInstance::Remove` | 89.47% | Work in progress |
| `0x004c22c0` | `RebuildFoyerSkeletonTransforms` | 28.06% | Work in progress |
| `0x004c24b0` | `GameAnimatedObject::SetLaunchVelocity` | 100.00% | Verified exact |
| `0x004c24e0` | `IntegrateFoyerTemplateMotion` | 61.86% | Work in progress |
| `0x004c26c0` | `ApplyFoyerTemplateForces` | 100.00% | Verified exact |
| `0x004c26e0` | `GameAnimatedObject::SetAnimationTransformEnabled` | 12.77% | Work in progress |
| `0x004c2770` | `SetCharacterVisualBodyPreviewAngle` | 100.00% | Verified exact |
| `0x004c2790` | `FoyerTemplateInstance::UpdateFoyerTemplateLookOrientation` | 49.21% | Work in progress |
| `0x004c2b60` | `GetCharacterBodyHeadTransform` | 23.74% | Work in progress |
| `0x004c2d60` | `$CRT_CPP_Initializer(1586)` | 100.00% | Verified exact |
| `0x004c2d70` | `$CRT_CPP_Initializer(1587)` | 100.00% | Verified exact |
| `0x004c2ee0` | `$CRT_CPP_Initializer(1592)` | 100.00% | Verified exact |
| `0x004c2ef0` | `Static initializer for g_secondaryLightBaseTemplate` | 100.00% | Verified exact |
| `0x004c2f50` | `$CRT_CPP_Initializer(1594)` | 100.00% | Verified exact |
| `0x004c2f60` | `$CRT_CPP_Initializer(1595)` | 80.00% | Reviewed near match |
| `0x004c2fc0` | `$CRT_CPP_Initializer(1596)` | 100.00% | Verified exact |
| `0x004c2fd0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c3020` | `StopNativeGame` | 100.00% | Verified exact |
| `0x004c3040` | `RunGameInstance` | 82.08% | Work in progress |
| `0x004c32b0` | `FUN_004c32b0` | 100.00% | Verified exact |
| `0x004c32c0` | `GameWindowProc` | 97.54% | Work in progress |
| `0x004c33b0` | `FUN_004c33b0` | 100.00% | Verified exact |
| `0x004c33f0` | `HandlePrivateAudioMessage` | 69.57% | Work in progress |
| `0x004c3440` | `$CRT_CPP_Initializer(1600)` | 100.00% | Verified exact |
| `0x004c3450` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c3460` | `FindFirstNonemptyRow` | 100.00% | Verified exact |
| `0x004c3540` | `BitmapFont::Load` | 30.52% | Work in progress |
| `0x004c3d70` | `BitmapImage::BitmapImage` | 100.00% | Verified exact |
| `0x004c3db0` | `BitmapFont::GetGlyphMetrics` | 100.00% | Verified exact |
| `0x004c3e30` | `BitmapFont::GetTextAdvance` | 98.28% | Work in progress |
| `0x004c3ed0` | `BitmapFont::CopyFrom` | 100.00% | Verified exact |
| `0x004c3f20` | `$CRT_CPP_Initializer(1602)` | 100.00% | Verified exact |
| `0x004c3f30` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c3f40` | `Terrain::GetCellVertices` | 63.61% | Work in progress |
| `0x004c4140` | `Terrain::GetMinimumBounds` | 100.00% | Verified exact |
| `0x004c41a0` | `Terrain::GetMaximumBounds` | 100.00% | Verified exact |
| `0x004c4200` | `Terrain::ProjectToSurface` | 17.85% | Work in progress |
| `0x004c46e0` | `Terrain::FillCollisionVertices` | 33.60% | Work in progress |
| `0x004c4970` | `Terrain::FillCollisionTriangles` | 53.91% | Work in progress |
| `0x004c4bf0` | `Terrain::FillCollisionCells` | 89.47% | Work in progress |
| `0x004c4cb0` | `Terrain::FillCollisionMesh` | 100.00% | Verified exact |
| `0x004c4d30` | `Terrain::GetCellRange` | 56.39% | Work in progress |
| `0x004c4e90` | `$CRT_CPP_Initializer(1604)` | 100.00% | Verified exact |
| `0x004c4ea0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c4eb0` | `GlobalOverlayGlyphReplacementManagerView::RegisterIcon` | 100.00% | Verified exact |
| `0x004c4ed0` | `GlobalOverlayGlyphReplacementManagerView::SetIconTexture` | 100.00% | Verified exact |
| `0x004c4ef0` | `GlobalOverlayGlyphReplacementManagerView::GetIconTexture` | 100.00% | Verified exact |
| `0x004c4f00` | `GlobalOverlayGlyphReplacementManagerView::RegisterString` | 100.00% | Verified exact |
| `0x004c4f20` | `GlobalOverlayGlyphReplacementManagerView::SetStringSlot` | 100.00% | Verified exact |
| `0x004c4f30` | `CompareOverlayTextPrefix` | 58.33% | Work in progress |
| `0x004c4f70` | `HasGlobalOverlayGlyphReplacement` | 93.33% | Work in progress |
| `0x004c4fc0` | `ApplyGlobalOverlayGlyphReplacement` | 54.05% | Work in progress |
| `0x004c5030` | `GlobalOverlayGlyphReplacementManagerView::MeasureGlobalOverlayGlyphReplacement` | 100.00% | Verified exact |
| `0x004c5090` | `GetGlobalOverlayGlyphReplacementAdvance` | 50.00% | Work in progress |
| `0x004c50b0` | `FindOverlayGlyphSequence` | 57.53% | Work in progress |
| `0x004c5100` | `GlobalOverlayGlyphReplacementManagerView::GetIconKeyword` | 100.00% | Verified exact |
| `0x004c5110` | `ExpandOverlayGlyphSequence` | 44.86% | Work in progress |
| `0x004c5190` | `$CRT_CPP_Initializer(1606)` | 100.00% | Verified exact |
| `0x004c51a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c51b0` | `FoyerAnimationController::FoyerAnimationController` | 100.00% | Verified exact |
| `0x004c51f0` | `AnimMasterGetObjectSize` | 100.00% | Verified exact |
| `0x004c5200` | `DestroyFoyerAnimationController` | 100.00% | Verified exact |
| `0x004c5220` | `FoyerAnimationController::~FoyerAnimationController` | 100.00% | Verified exact |
| `0x004c5230` | `FoyerAnimationController::Initialize` | 80.90% | Work in progress |
| `0x004c52e0` | `FoyerAnimationController::Remove` | 58.06% | Work in progress |
| `0x004c5340` | `FoyerAnimationController::Update` | 17.14% | Work in progress |
| `0x004c53a0` | `FoyerAnimationController::SetupAllAnimsInSkeleton` | 72.80% | Work in progress |
| `0x004c54f0` | `FoyerAnimationController::RetainBindings` | 100.00% | Verified exact |
| `0x004c5530` | `FoyerAnimationController::ReleaseBindings` | 100.00% | Verified exact |
| `0x004c5560` | `FoyerAnimationControllerView::FindFoyerAnimationTrack` | 37.25% | Work in progress |
| `0x004c55f0` | `StartFoyerAnimation` | 25.00% | Work in progress |
| `0x004c5640` | `FoyerAnimationControllerView::ApplyFoyerAnimationTrack` | 58.33% | Work in progress |
| `0x004c5680` | `ResetFoyerAnimationLayer` | 100.00% | Verified exact |
| `0x004c56a0` | `SetFoyerAnimationLayerValues` | 100.00% | Verified exact |
| `0x004c56c0` | `SetFoyerAnimationLayerValue` | 100.00% | Verified exact |
| `0x004c56e0` | `SetFoyerAnimationLayerValueReordered` | 100.00% | Verified exact |
| `0x004c5700` | `FoyerAnimationControllerView::GetFoyerAnimationLayerValue` | 100.00% | Verified exact |
| `0x004c5720` | `SetFoyerAnimationBlend` | 100.00% | Verified exact |
| `0x004c5750` | `FoyerAnimationController::AdvancePlayers` | 100.00% | Verified exact |
| `0x004c5790` | `ClearFoyerSceneTargetTransientBindings` | 15.79% | Work in progress |
| `0x004c57d0` | `FoyerAnimationController::ApplyBlendedPose` | 38.79% | Work in progress |
| `0x004c58c0` | `FoyerAnimationController::ApplyPose` | 14.86% | Work in progress |
| `0x004c59b0` | `FoyerAnimationController::BlendPoses` | 14.95% | Work in progress |
| `0x004c5b50` | `FoyerAnimationController::EnsureRunLoop` | 83.87% | Work in progress |
| `0x004c5b90` | `$CRT_CPP_Initializer(1608)` | 100.00% | Verified exact |
| `0x004c5ba0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c5bb0` | `ModelResource::GenerateModelShadowData` | 36.86% | Work in progress |
| `0x004c6980` | `RenderInitializedResource` | 30.10% | Work in progress |
| `0x004c6c90` | `ModelResource::ReleaseShadowData` | 27.87% | Work in progress |
| `0x004c6d60` | `ModelShadowData::CopySecondaryModelShadow` | 44.78% | Work in progress |
| `0x004c6e80` | `ReadModelShadowChunk` | 22.33% | Work in progress |
| `0x004c6fe0` | `DisplayRenderer::RenderDeferredResource` | 26.09% | Work in progress |
| `0x004c75d0` | `ConfigureCharacterShadowBounds` | 69.88% | Work in progress |
| `0x004c7700` | `ResetModelShadowCenter` | 100.00% | Verified exact |
| `0x004c77b0` | `$CRT_CPP_Initializer(1610)` | 100.00% | Verified exact |
| `0x004c77c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c77d0` | `$CRT_CPP_Initializer(1612)` | 100.00% | Verified exact |
| `0x004c77e0` | `Static initializer for g_carBaseFactoryRegistration` | 100.00% | Verified exact |
| `0x004c7c60` | `CarBase::CarBase` | 41.51% | Work in progress |
| `0x004c7cb0` | `InitializeCarBase` | 100.00% | Verified exact |
| `0x004c7fd0` | `CarBase::GetCarDrive` | 100.00% | Verified exact |
| `0x004c8010` | `CarBase::GetCarSteering` | 100.00% | Verified exact |
| `0x004c8020` | `CarBase::GetCarBrake` | 100.00% | Verified exact |
| `0x004c8030` | `CarBase::PollCarHornButton` | 61.42% | Work in progress |
| `0x004c80d0` | `ClearCarMotion` | 18.18% | Work in progress |
| `0x004c8150` | `GetFoyerTemplateObjectCategory` | 100.00% | Verified exact |
| `0x004c8160` | `$CRT_CPP_Initializer(1614)` | 100.00% | Verified exact |
| `0x004c8170` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004c8180` | `$CRT_CPP_Initializer(1616)` | 100.00% | Verified exact |
| `0x004c8190` | `$CRT_CPP_Initializer(1617)` | 80.00% | Reviewed near match |
| `0x004c81e0` | `TerrainObject::TerrainObject` | 14.61% | Work in progress |
| `0x004c84c0` | `InitializeTerrain` | 56.46% | Work in progress |
| `0x004c8e90` | `GameObjectModelBinding::ConstructTerrainModelBinding` | 73.77% | Work in progress |
| `0x004c8fe0` | `Terrain2ShutDownObject` | 81.73% | Work in progress |
| `0x004c9210` | `TerrainObject::~TerrainObject` | 35.00% | Work in progress |
| `0x004c9260` | `TerrainObject::CalcSurfaceNormal` | 76.74% | Work in progress |
| `0x004c9370` | `TerrainObject::LoadAlphaLevels` | 30.98% | Work in progress |
| `0x004c95b0` | `TerrainObject::CreateGridInfo` | 62.39% | Work in progress |
| `0x004c9fa0` | `TerrainObject::CreateMip4Accels` | 40.31% | Work in progress |
| `0x004ca630` | `TerrainObject::GetVertexPosition` | 100.00% | Verified exact |
| `0x004ca6a0` | `TerrainObject::CreateMipLevels` | 45.24% | Work in progress |
| `0x004ca850` | `Terrain::GetGridTile` | 100.00% | Verified exact |
| `0x004ca880` | `Terrain::AddTileVertexPositions` | 87.95% | Work in progress |
| `0x004cab90` | `CreateMipVertex` | 100.00% | Verified exact |
| `0x004cace0` | `InterpolateHMapPoints` | 86.26% | Work in progress |
| `0x004cae70` | `InterpolateEdgeHeights` | 100.00% | Verified exact |
| `0x004caeb0` | `TerrainObject::CreateMipEdges` | 28.74% | Work in progress |
| `0x004cb100` | `TerrainVertexGrid::CreateMipEdgeData` | 78.67% | Work in progress |
| `0x004cb340` | `TerrainVertexGrid::SelectEdges` | 100.00% | Verified exact |
| `0x004cb470` | `ComputeTerrainTileBounds` | 50.39% | Work in progress |
| `0x004cb530` | `UpdateTerrainLodMetrics` | 58.16% | Work in progress |
| `0x004cb630` | `Terrain::GetVertex` | 100.00% | Verified exact |
| `0x004cb680` | `Terrain::GetTile` | 100.00% | Verified exact |
| `0x004cb780` | `TerrainObject::BlendSurfaceMaterials` | 29.30% | Work in progress |
| `0x004cbaa0` | `TerrainObject::FillLayerImageBlock` | 57.36% | Work in progress |
| `0x004cbb50` | `OffsetHeight` | 100.00% | Verified exact |
| `0x004cbb80` | `TerrainObject::ApplyOffsetHeights` | 82.99% | Work in progress |
| `0x004cbd10` | `TerrainObject::GetTerrainHoles` | 50.34% | Work in progress |
| `0x004cbf30` | `TerrainObject::WriteTerrainData` | 48.93% | Work in progress |
| `0x004cc300` | `TerrainObject::ReadTerrainData` | 42.82% | Work in progress |
| `0x004cc7b0` | `TerrainObject::HasTerrainDataFile` | 100.00% | Verified exact |
| `0x004cc800` | `$CRT_CPP_Initializer(1618)` | 100.00% | Verified exact |
| `0x004cc810` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004cc820` | `WheelObject::WheelObject` | 76.32% | Work in progress |
| `0x004cc940` | `InitializeWheel` | 63.16% | Work in progress |
| `0x004cca50` | `GetWheelParent` | 100.00% | Verified exact |
| `0x004cca80` | `TakeWheelContact` | 26.53% | Work in progress |
| `0x004ccb10` | `ApplyWheelForces` | 88.27% | Work in progress |
| `0x004ccc40` | `MoveWheel` | 53.85% | Work in progress |
| `0x004cd2d0` | `WheelObject::GetWheelSteeringRotation` | 42.59% | Work in progress |
| `0x004cd3e0` | `WheelObject::UpdateSpin` | 60.64% | Work in progress |
| `0x004cd720` | `$CRT_CPP_Initializer(1620)` | 100.00% | Verified exact |
| `0x004cd730` | `$CRT_CPP_Initializer(1621)` | 100.00% | Verified exact |
| `0x004cd7a0` | `$CRT_CPP_Initializer(1622)` | 100.00% | Verified exact |
| `0x004cd7b0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004cd7c0` | `CachedConstraint::CachedConstraint` | 26.23% | Work in progress |
| `0x004cd820` | `CachedConstraint::IsInactive` | 71.64% | Work in progress |
| `0x004cd870` | `CachedConstraint::GetPositionDifference` | 100.00% | Verified exact |
| `0x004cd8c0` | `CachedConstraint::GetVelocityDifference` | 100.00% | Verified exact |
| `0x004cd910` | `CachedConstraint::ApplyForces` | 30.08% | Work in progress |
| `0x004cdb00` | `CachedConstraint::CopyContact` | 67.02% | Work in progress |
| `0x004cdc10` | `CachedConstraint::GetAccelerationDifference` | 100.00% | Verified exact |
| `0x004cdc60` | `CachedConstraint::ComputeNormalForce` | 79.61% | Work in progress |
| `0x004cdd00` | `CachedConstraint::RebuildEffectiveMassMatrix` | 100.00% | Verified exact |
| `0x004cdd50` | `$CRT_CPP_Initializer(1624)` | 100.00% | Verified exact |
| `0x004cdd60` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004cdd70` | `ConstraintEndpoint::SetBinding` | 28.89% | Work in progress |
| `0x004cde00` | `ConstraintEndpoint::SetWorldBinding` | 50.00% | Work in progress |
| `0x004cde60` | `ConstraintEndpoint::GetWorldPosition` | 100.00% | Verified exact |
| `0x004cdec0` | `ConstraintEndpoint::UpdateWorldOffset` | 40.00% | Work in progress |
| `0x004cdf10` | `ConstraintEndpoint::GetPointVelocity` | 8.89% | Work in progress |
| `0x004cdff0` | `ConstraintEndpoint::UpdatePointAcceleration` | 6.63% | Work in progress |
| `0x004ce1c0` | `ConstraintEndpoint::GetPointAcceleration` | 55.76% | Work in progress |
| `0x004ce300` | `ConstraintEndpoint::GetEffectiveMassMatrix` | 53.33% | Work in progress |
| `0x004ce3a0` | `$CRT_CPP_Initializer(1626)` | 100.00% | Verified exact |
| `0x004ce3b0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ce3c0` | `WaterFall::WaterFall` | 21.24% | Work in progress |
| `0x004ce500` | `WaterFallInitialiseObject` | 60.47% | Work in progress |
| `0x004ce5f0` | `WaterFallShutDownObject` | 95.24% | Work in progress |
| `0x004ce640` | `WaterFall::FreeParticles` | 100.00% | Verified exact |
| `0x004ce6c0` | `UpdateWaterFall` | 80.99% | Work in progress |
| `0x004ce7a0` | `WaterFall::FindEdges` | 50.83% | Work in progress |
| `0x004cef80` | `WaterFall::UpdateModel` | 72.37% | Work in progress |
| `0x004cf1f0` | `WaterFall::FindEdgePosition` | 100.00% | Verified exact |
| `0x004cf2b0` | `WaterFall::CreateWaterSplashes` | 47.90% | Work in progress |
| `0x004cf740` | `WaterFall::UpdateWaterSplashes` | 32.28% | Work in progress |
| `0x004cf900` | `WaterFall::CreateWaterDrops` | 51.08% | Work in progress |
| `0x004cfb80` | `WaterFall::UpdateWaterDrops` | 100.00% | Verified exact |
| `0x004cfcf0` | `WaterFallRenderDirectly` | 100.00% | Verified exact |
| `0x004cfe00` | `$CRT_CPP_Initializer(1628)` | 100.00% | Verified exact |
| `0x004cfe10` | `Static initializer for g_waterFallFactoryRegistration` | 100.00% | Verified exact |
| `0x004cfe60` | `SteamPoint::SteamPoint` | 53.10% | Work in progress |
| `0x004d0400` | `RemoveSteamPoint` | 94.59% | Work in progress |
| `0x004d0480` | `UpdateSteamPoint` | 46.42% | Work in progress |
| `0x004d0940` | `RenderSteamPoint` | 100.00% | Verified exact |
| `0x004d09d0` | `SteamPoint::Attach` | 100.00% | Verified exact |
| `0x004d0a00` | `SteamPoint::FollowParent` | 32.88% | Work in progress |
| `0x004d0ae0` | `$CRT_CPP_Initializer(1630)` | 100.00% | Verified exact |
| `0x004d0af0` | `Static initializer for g_steamPointFactoryRegistration` | 100.00% | Verified exact |
| `0x004d0b40` | `$CRT_CPP_Initializer(1632)` | 100.00% | Verified exact |
| `0x004d0b50` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004d0b60` | `$CRT_CPP_Initializer(1634)` | 100.00% | Verified exact |
| `0x004d0b70` | `Static initializer for g_splineFactoryRegistration` | 100.00% | Verified exact |
| `0x004d0b90` | `ConstructSpline` | 85.71% | Work in progress |
| `0x004d0bd0` | `$CRT_CPP_Initializer(1636)` | 100.00% | Verified exact |
| `0x004d0be0` | `Static initializer for g_splineDefaultBasis` | 100.00% | Verified exact |
| `0x004d0c60` | `$CRT_CPP_Initializer(1640)` | 100.00% | Verified exact |
| `0x004d0c70` | `Static initializer for g_splineControlPointModelPath` | 100.00% | Verified exact |
| `0x004d0c80` | `SplineObject::SplineObject` | 35.51% | Work in progress |
| `0x004d0e70` | `DestroySplineObject` | 100.00% | Verified exact |
| `0x004d0ee0` | `SplineObject::~SplineObject` | 87.50% | Work in progress |
| `0x004d0f60` | `SplinePath::FUN_004d0f60` | 48.34% | Work in progress |
| `0x004d11c0` | `SplinePath::FUN_004d11c0` | 47.13% | Work in progress |
| `0x004d1390` | `SplinePath::FUN_004d1390` | 47.00% | Work in progress |
| `0x004d15e0` | `SplineBasis::SplineBasis` | 100.00% | Verified exact |
| `0x004d1610` | `SplineBasis::FUN_004d1610` | 89.45% | Work in progress |
| `0x004d17d0` | `SplineBasis::FUN_004d17d0` | 100.00% | Verified exact |
| `0x004d1800` | `FUN_004d1800` | 65.28% | Work in progress |
| `0x004d18c0` | `SplineMakeModel` | 83.95% | Work in progress |
| `0x004d1980` | `SplinePath::AddSegmentArrows` | 100.00% | Verified exact |
| `0x004d1a20` | `SplinePath::FUN_004d1a20` | 100.00% | Verified exact |
| `0x004d1a70` | `SplinePath::FUN_004d1a70` | 100.00% | Verified exact |
| `0x004d1aa0` | `SplinePath::FUN_004d1aa0` | 39.73% | Work in progress |
| `0x004d1d90` | `SplinePath::FUN_004d1d90` | 48.93% | Work in progress |
| `0x004d1f70` | `SplinePath::AddStartArrow` | 100.00% | Verified exact |
| `0x004d1fc0` | `SplinePath::AddArrow` | 89.37% | Work in progress |
| `0x004d2670` | `SplinePath::MakeModel` | 49.43% | Work in progress |
| `0x004d2c90` | `$CRT_CPP_Initializer(1642)` | 100.00% | Verified exact |
| `0x004d2ca0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004d2cb0` | `TerrainOcclusion::TerrainOcclusion` | 48.03% | Work in progress |
| `0x004d34d0` | `TerrainOcclusion::~TerrainOcclusion` | 73.39% | Work in progress |
| `0x004d3590` | `TerrainOcclusion::ComputeNodeBounds` | 19.38% | Work in progress |
| `0x004d3a60` | `UpdateTerrainRegionVisibility` | 8.88% | Work in progress |
| `0x004d3e10` | `FindTerrainRegionCellData` | 40.00% | Work in progress |
| `0x004d3e60` | `IsTerrainRegionRayCell` | 27.12% | Work in progress |
| `0x004d3f00` | `CollectTerrainRegionCandidates` | 48.51% | Work in progress |
| `0x004d40a0` | `TestGameObjectRegion` | 32.72% | Work in progress |
| `0x004d42e0` | `TerrainVisibilityContext::GetCellState` | 26.84% | Work in progress |
| `0x004d4520` | `ClassifyTerrainRegionCell` | 37.84% | Work in progress |
| `0x004d46a0` | `RebuildTerrainRegionVisibility` | 23.90% | Work in progress |
| `0x004d48e0` | `UpdateTerrainRegionCellNeighbors` | 14.21% | Work in progress |
| `0x004d4a50` | `TerrainOcclusion::CreateStaticInformation` | 46.94% | Work in progress |
| `0x004d4f40` | `TerrainOcclusion::DetermineCellVisibility` | 51.55% | Work in progress |
| `0x004d5310` | `TerrainOcclusion::TestCellVisibility` | 100.00% | Verified exact |
| `0x004d54f0` | `TerrainOcclusion::BuildCellQuads` | 35.16% | Work in progress |
| `0x004d5720` | `TerrainOcclusion::IsPointBehindQuad` | 23.57% | Work in progress |
| `0x004d5be0` | `Vector3::Cross` | 17.02% | Work in progress |
| `0x004d5c30` | `TerrainOcclusion::GetCellCorners` | 100.00% | Verified exact |
| `0x004d5cd0` | `BuildTerrainCellCorners` | 17.60% | Work in progress |
| `0x004d5da0` | `TerrainOcclusionNode::GetCorners` | 17.50% | Work in progress |
| `0x004d5e50` | `TerrainOcclusion::Save` | 100.00% | Verified exact |
| `0x004d5f30` | `TerrainOcclusion::Load` | 100.00% | Verified exact |
| `0x004d6050` | `IntersectTerrainQuad` | 100.00% | Verified exact |
| `0x004d60d0` | `FUN_004d60d0` | 100.00% | Verified exact |
| `0x004d60e0` | `VisitTerrainSegmentCell` | 100.00% | Verified exact |
| `0x004d6160` | `Terrain::IntersectSurfaceSegment` | 91.78% | Work in progress |
| `0x004d6290` | `$CRT_CPP_Initializer(1646)` | 100.00% | Verified exact |
| `0x004d62a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004d62b0` | `FoyerSceneEventStateObject::FoyerSceneEventStateObject` | 45.78% | Work in progress |
| `0x004d6350` | `InitializeFoyerSceneEventStateObject` | 15.32% | Work in progress |
| `0x004d64d0` | `BindFoyerSceneEventResetTarget` | 30.00% | Work in progress |
| `0x004d6530` | `UpdateFoyerSceneEventResetTarget` | 21.21% | Work in progress |
| `0x004d65a0` | `ResetFoyerSceneEventResetObject` | 57.14% | Work in progress |
| `0x004d65d0` | `UpdateFoyerSceneEventStateObject` | 25.17% | Work in progress |
| `0x004d69d0` | `$CRT_CPP_Initializer(1648)` | 100.00% | Verified exact |
| `0x004d69e0` | `$CRT_CPP_Initializer(1649)` | 80.00% | Reviewed near match |
| `0x004d6a00` | `CreateFoyerSceneEventStateObject` | 78.26% | Work in progress |
| `0x004d6a30` | `PrepareFoyerSceneEventStateRecord` | 57.69% | Work in progress |
| `0x004d6aa0` | `SetFoyerSceneEventStateOffset` | 53.85% | Work in progress |
| `0x004d6ae0` | `$CRT_CPP_Initializer(1650)` | 100.00% | Verified exact |
| `0x004d6af0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004d6b00` | `GameTemplateInstance::GameTemplateInstance` | 33.80% | Work in progress |
| `0x004d6c00` | `InitializeGameTemplateInstance` | 27.65% | Work in progress |
| `0x004d6e30` | `UpdateGameTemplateInstance` | 100.00% | Verified exact |
| `0x004d6e60` | `GameTemplateInstance::UpdatePath` | 33.83% | Work in progress |
| `0x004d7260` | `SetSplineLinkerVelocity` | 100.00% | Verified exact |
| `0x004d7270` | `SetFoyerSceneActionParameters` | 24.66% | Work in progress |
| `0x004d7300` | `ClearFoyerSceneActionParameters` | 44.44% | Work in progress |
| `0x004d7330` | `$CRT_CPP_Initializer(1652)` | 100.00% | Verified exact |
| `0x004d7340` | `Static initializer for g_splineLinkerFactoryRegistration` | 100.00% | Verified exact |
| `0x004d7360` | `CreateGameTemplateInstance` | 78.26% | Work in progress |
| `0x004d7390` | `PrepareGameTemplateInstanceRecord` | 11.76% | Work in progress |
| `0x004d73d0` | `$CRT_CPP_Initializer(1654)` | 100.00% | Verified exact |
| `0x004d73e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004d73f0` | `ConstructSceneSpinner` | 86.84% | Work in progress |
| `0x004d7460` | `UpdateFoyerSceneTargetOscillation` | 37.21% | Work in progress |
| `0x004d7830` | `$CRT_CPP_Initializer(1656)` | 100.00% | Verified exact |
| `0x004d7840` | `$CRT_CPP_Initializer(1657)` | 100.00% | Verified exact |
| `0x004d7890` | `$CRT_CPP_Initializer(1658)` | 100.00% | Verified exact |
| `0x004d78a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004d78b0` | `CollisionResource::CollisionResource(struct CollisionBox const *)` | 97.22% | Work in progress |
| `0x004d7910` | `CollisionResource::SetBox` | 21.96% | Work in progress |
| `0x004d7bc0` | `CollisionResource::~CollisionResource` | 100.00% | Verified exact |
| `0x004d7be0` | `CollisionResource::CollisionResource(class Terrain *)` | 24.39% | Work in progress |
| `0x004d7eb0` | `CollisionProxy::CollisionProxy` | 67.77% | Work in progress |
| `0x004d7fa0` | `CollisionProxy::~CollisionProxy` | 100.00% | Verified exact |
| `0x004d7ff0` | `CollisionProxy::SetTransform` | 76.92% | Work in progress |
| `0x004d8090` | `CollisionProxy::SetChildTransform` | 60.00% | Work in progress |
| `0x004d8110` | `CollisionProxy::DetachFromIndex` | 95.00% | Reviewed near match |
| `0x004d8150` | `CollisionProxy::AttachToIndex` | 95.00% | Reviewed near match |
| `0x004d8190` | `CollisionModelView::IntersectSegment` | 100.00% | Verified exact |
| `0x004d81b0` | `CollisionProxy::IntersectSegment` | 34.45% | Work in progress |
| `0x004d8300` | `CollisionProxy::SetPrimitivePosition` | 100.00% | Verified exact |
| `0x004d8330` | `CollisionProxy::GetWorldBox` | 13.16% | Work in progress |
| `0x004d8460` | `SetCollisionProxyBeam` | 24.32% | Work in progress |
| `0x004d87e0` | `$CRT_CPP_Initializer(1660)` | 100.00% | Verified exact |
| `0x004d87f0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004d8800` | `DisplayRenderer::AddSupportedTextureFormat` | 50.00% | Work in progress |
| `0x004d8840` | `DisplayRenderer::InitializeTextureFormats` | 100.00% | Verified exact |
| `0x004d8950` | `DisplayRenderer::ResampleBitmapImage` | 7.59% | Work in progress |
| `0x004d8c90` | `DisplayRenderer::CopyBitmapMipToLockedSurface` | 4.29% | Work in progress |
| `0x004d9030` | `DisplayRenderer::GetTextureMipLevelCount` | 100.00% | Verified exact |
| `0x004d9050` | `DisplayRenderer::CreatePrimaryTexture` | 7.10% | Work in progress |
| `0x004d9160` | `DisplayRenderer::CreateSecondaryTexture` | 35.85% | Work in progress |
| `0x004d92a0` | `DisplayRenderer::UploadBitmapMipChain` | 26.20% | Work in progress |
| `0x004d9610` | `RendererTextureRecord::DropTopMip` | 11.57% | Work in progress |
| `0x004d9970` | `DisplayRenderer::SetTextureRecordDimensions` | 32.26% | Work in progress |
| `0x004d9ae0` | `DisplayRenderer::AdjustTextureDimensions` | 60.61% | Work in progress |
| `0x004d9b70` | `DisplayRenderer::PrepareBitmapForTexture` | 10.05% | Work in progress |
| `0x004d9cb0` | `DisplayRenderer::LoadTextureImage` | 91.87% | Work in progress |
| `0x004d9dc0` | `DisplayRenderer::LoadCubeTextureFace` | 85.23% | Work in progress |
| `0x004d9f20` | `DisplayRenderer::CreateTextureRecord` | 100.00% | Verified exact |
| `0x004da020` | `RendererTextureRecord::UpdateGpuTexture` | 10.97% | Work in progress |
| `0x004da1e0` | `DisplayRenderer::ReleaseTextureRecord` | 56.25% | Work in progress |
| `0x004da240` | `DisplayRenderer::SelectTextureFormat` | 40.00% | Work in progress |
| `0x004da490` | `RendererTextureRecord::LockPrimarySurface` | 57.89% | Work in progress |
| `0x004da500` | `RendererTextureRecord::UnlockPrimarySurface` | 80.85% | Work in progress |
| `0x004da540` | `RendererTextureRecord::UploadBitmapImage` | 43.81% | Work in progress |
| `0x004da5e0` | `DisplayRenderer::BuildMipSidecar` | 46.00% | Work in progress |
| `0x004da9f0` | `ReadBitmapInfoSettings` | 69.14% | Work in progress |
| `0x004dabe0` | `ParseBitmapInfoValue` | 40.31% | Work in progress |
| `0x004dac90` | `GenerateBitmapMipLevel` | 17.20% | Work in progress |
| `0x004db5c0` | `FindClosestPaletteColor` | 30.09% | Work in progress |
| `0x004db650` | `GenerateNormalMap` | 29.93% | Work in progress |
| `0x004db900` | `DisplayRenderer::SetTextureIndexMap` | 100.00% | Verified exact |
| `0x004db920` | `RendererTextureRecord::UpdateFormat` | 36.36% | Work in progress |
| `0x004db9c0` | `DisplayRenderer::ReleaseDeviceResources` | 91.25% | Work in progress |
| `0x004dbab0` | `DisplayRenderer::SetDeviceResourceMode` | 66.29% | Work in progress |
| `0x004dbbe0` | `DisplayRenderer::RefreshTextureFormats` | 13.39% | Work in progress |
| `0x004dbfb0` | `RendererTextureRecord::ReleaseTexture` | 66.67% | Work in progress |
| `0x004dc000` | `DisplayRenderer::RestoreDeviceResources` | 37.88% | Work in progress |
| `0x004dc210` | `DisplayRenderer::IsTextureFormatSupported` | 100.00% | Verified exact |
| `0x004dc250` | `DisplayRenderer::AdvanceDeviceFallback` | 41.45% | Work in progress |
| `0x004dc4c0` | `DisplayRenderer::ShouldUseHighResolutionTextures` | 98.11% | Reviewed near match |
| `0x004dc510` | `DisplayRenderer::SetTextureQuality` | 100.00% | Verified exact |
| `0x004dc570` | `$CRT_CPP_Initializer(1662)` | 100.00% | Verified exact |
| `0x004dc580` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004dc590` | `DisplayRenderer::SetTextureFiltering` | 45.95% | Work in progress |
| `0x004dc6e0` | `DisplayRenderer::SetFogEnabled` | 50.00% | Work in progress |
| `0x004dc740` | `DisplayRenderer::SetFogColor` | 57.14% | Work in progress |
| `0x004dc790` | `DisplayRenderer::SetFogRange` | 88.89% | Work in progress |
| `0x004dc7f0` | `DisplayRenderer::SetDepthState` | 100.00% | Verified exact |
| `0x004dc8c0` | `DisplayRenderer::SetDepthBias` | 100.00% | Verified exact |
| `0x004dc900` | `DisplayRenderer::SetDepthAlwaysWrite` | 100.00% | Verified exact |
| `0x004dc960` | `DisplayRenderer::AdjustSolidPassScope` | 100.00% | Verified exact |
| `0x004dc990` | `DisplayRenderer::IsSolidPassOverrideActive` | 31.58% | Work in progress |
| `0x004dc9b0` | `DisplayRenderer::ClearBuffers` | 60.32% | Work in progress |
| `0x004dccc0` | `DisplayRenderer::SetAlphaBlendMode` | 69.41% | Work in progress |
| `0x004dcf30` | `DisplayRenderer::PrepareDrawPacketState` | 47.41% | Work in progress |
| `0x004dd0b0` | `DisplayRenderer::ApplyAuxiliaryMaterial` | 100.00% | Verified exact |
| `0x004dd130` | `DisplayRenderer::BeginScene` | 70.37% | Work in progress |
| `0x004dd230` | `DisplayRenderer::EndScene` | 100.00% | Verified exact |
| `0x004dd240` | `RendererTimingStatisticsState::GetMetrics` | 100.00% | Verified exact |
| `0x004dd460` | `DisplayRenderer::DrawRendererPacket` | 45.23% | Work in progress |
| `0x004dd900` | `DisplayRenderer::DrawIndexedPacket` | 31.51% | Work in progress |
| `0x004dd9f0` | `DisplayRenderer::IsPointWithinViewport` | 38.76% | Work in progress |
| `0x004ddad0` | `MultiplyMatrix4` | 100.00% | Verified exact |
| `0x004ddb30` | `DisplayRenderer::ScaleProjectionCoordinate` | 100.00% | Verified exact |
| `0x004ddb70` | `TransformStaticWorldViewPoint` | 18.67% | Work in progress |
| `0x004ddc00` | `DisplayRenderer::TransformProjectedPoint` | 2.82% | Work in progress |
| `0x004ddce0` | `DisplayRenderer::TransformViewportPoint` | 2.82% | Work in progress |
| `0x004ddeb0` | `MultiplyTextureMatrixInPlace` | 86.27% | Work in progress |
| `0x004ddf30` | `DisplayRenderer::SetWorldTransform(class Quaternion const *, class Vector3 const *)` | 36.46% | Work in progress |
| `0x004de080` | `DisplayRenderer::SetWorldTransform(class Matrix3 const *, class Vector3 const *)` | 13.33% | Work in progress |
| `0x004de110` | `ApplyDefaultWorldTransform` | 70.83% | Work in progress |
| `0x004de160` | `DisplayRenderer::SetViewTransform` | 13.58% | Work in progress |
| `0x004de2e0` | `DisplayRenderer::SetProjection` | 72.73% | Work in progress |
| `0x004de460` | `DisplayRenderer::BuildBumpMapVectors` | 10.79% | Work in progress |
| `0x004de990` | `DisplayRenderer::ApplySpecialDrawPacketEffect` | 28.40% | Work in progress |
| `0x004dee20` | `DisplayRenderer::SetStencilBufferEnabled` | 59.09% | Work in progress |
| `0x004dee90` | `DisplayRenderer::ResetStencilOperations` | 100.00% | Verified exact |
| `0x004deed0` | `DisplayRenderer::SetStencilFunction` | 32.10% | Work in progress |
| `0x004deff0` | `DisplayRenderer::SetStencilOperation` | 30.38% | Work in progress |
| `0x004df190` | `DisplayRenderer::SetColorOverride` | 21.54% | Work in progress |
| `0x004df220` | `DisplayRenderer::DisableColorOverride` | 100.00% | Verified exact |
| `0x004df230` | `DisplayRenderer::SetBlendModeOverride` | 100.00% | Verified exact |
| `0x004df250` | `DisplayRenderer::ClearBlendModeOverride` | 100.00% | Verified exact |
| `0x004df260` | `DisplayRenderer::DrawGuiRectangle` | 27.24% | Work in progress |
| `0x004df6b0` | `DisplayRenderer::BeginSpriteBatch` | 100.00% | Verified exact |
| `0x004df6e0` | `DisplayRenderer::DrawSprite` | 75.00% | Work in progress |
| `0x004df720` | `DisplayRenderer::AllocateSpriteVertices` | 70.97% | Work in progress |
| `0x004df760` | `DisplayRenderer::FlushSpecularVertexStream` | 100.00% | Verified exact |
| `0x004df7d0` | `DisplayRenderer::DrawSpriteGeometry` | 14.29% | Work in progress |
| `0x004dfb20` | `DisplayRenderer::Present` | 100.00% | Verified exact |
| `0x004dfb60` | `DisplayRenderer::ApplyTextureTransform` | 100.00% | Verified exact |
| `0x004dfd10` | `DisplayRenderer::UpdateTextureStageFlags` | 100.00% | Verified exact |
| `0x004dfd80` | `DisplayRenderer::SetTextureRenderTarget` | 85.87% | Work in progress |
| `0x004dfec0` | `DisplayRenderer::SetAmbientColorFloats` | 68.42% | Work in progress |
| `0x004dff90` | `DisplayRenderer::GetStageFactorColor` | 100.00% | Verified exact |
| `0x004dffa0` | `DisplayRenderer::GetInverseStageFactorColor` | 100.00% | Verified exact |
| `0x004dffb0` | `DisplayRenderer::DrawStencilVolumes` | 90.11% | Work in progress |
| `0x004e00d0` | `DisplayRenderer::DrawStencilOverlay` | 59.06% | Work in progress |
| `0x004e02d0` | `DisplayRenderer::DrawUnlitLines` | 87.67% | Work in progress |
| `0x004e03d0` | `DisplayRenderer::DrawLitTriangles` | 26.67% | Work in progress |
| `0x004e0560` | `DisplayRenderer::ApplyTextureOperation` | 34.12% | Work in progress |
| `0x004e0d40` | `DisplayRenderer::SetVertexStream` | 56.72% | Work in progress |
| `0x004e0db0` | `DisplayRenderer::DrawQuadPacket` | 19.81% | Work in progress |
| `0x004e18a0` | `DisplayRenderer::SetTextureTransform` | 6.59% | Work in progress |
| `0x004e1930` | `$CRT_CPP_Initializer(1664)` | 100.00% | Verified exact |
| `0x004e1940` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004e1950` | `PassThroughStageValidationResult` | 100.00% | Verified exact |
| `0x004e1960` | `RendererTextureStageManager::Initialize` | 92.36% | Work in progress |
| `0x004e1c30` | `RendererTextureStageManager::MaskWithoutHighestPriorityStage` | 100.00% | Verified exact |
| `0x004e1dd0` | `RendererTextureStageManager::AreTextureOperationsSupported` | 37.74% | Work in progress |
| `0x004e1e20` | `RendererTextureStageManager::ApplyStagePlanSubrecord` | 34.62% | Work in progress |
| `0x004e1e60` | `DisplayRenderer::BindMappedTexture` | 46.81% | Work in progress |
| `0x004e1f20` | `DisplayRenderer::ShouldUseTextureResourceIndex` | 20.69% | Work in progress |
| `0x004e1f50` | `DisplayRenderer::IsTextureResourceKindAccepted` | 32.26% | Work in progress |
| `0x004e1f80` | `DisplayRenderer::IsTextureResourceKindSpecial` | 26.67% | Work in progress |
| `0x004e1fa0` | `DisplayRenderer::RestoreTextureStageDefaults` | 34.00% | Work in progress |
| `0x004e2490` | `ResetTextureStageMipFilters` | 100.00% | Verified exact |
| `0x004e24c0` | `RendererTextureStageManager::FindSubrecordGroup` | 75.00% | Work in progress |
| `0x004e24f0` | `ResolveRendererTextureStagePlan` | 43.23% | Work in progress |
| `0x004e2730` | `RendererDefaultSlot::CopyTextureStageDefaultSlot` | 100.00% | Verified exact |
| `0x004e2750` | `RendererDefaultRecord::RemoveStageFromOperationPlan` | 25.88% | Work in progress |
| `0x004e27c0` | `RendererTextureStageManager::CreateSubrecordGroup` | 30.30% | Work in progress |
| `0x004e2850` | `RendererTextureStageManager::BuildDefaultStagePlan` | 8.93% | Work in progress |
| `0x004e4e80` | `InitializeTextureStageRecord` | 100.00% | Verified exact |
| `0x004e4ea0` | `TextureStageProfileIndexMapView::SetTextureStageProfileValue` | 100.00% | Verified exact |
| `0x004e4fd0` | `RendererTextureStageManager::BuildProfileStagePlan` | 10.37% | Work in progress |
| `0x004e5e70` | `InitializeAndLinkTextureStageRecord` | 16.00% | Work in progress |
| `0x004e5ea0` | `LinkTextureStageRecord` | 100.00% | Verified exact |
| `0x004e5eb0` | `AddTextureStageSubrecords` | 43.37% | Work in progress |
| `0x004e5f30` | `ApplyTextureStagePlanForManager` | 100.00% | Verified exact |
| `0x004e5f90` | `ApplyRendererTextureStagePlan` | 43.51% | Work in progress |
| `0x004e6360` | `RendererTextureStageManager::CopySubrecordGroupCacheEntry` | 100.00% | Verified exact |
| `0x004e6380` | `DisplayRenderer::SupportsDotProduct3` | 22.22% | Work in progress |
| `0x004e64c0` | `$CRT_CPP_Initializer(1668)` | 100.00% | Verified exact |
| `0x004e64d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004e64e0` | `$CRT_CPP_Initializer(1670)` | 100.00% | Verified exact |
| `0x004e64f0` | `Static initializer for g_layerManagerFactoryRegistration` | 100.00% | Verified exact |
| `0x004e6540` | `LayerManager::LayerManager` | 57.94% | Work in progress |
| `0x004e6610` | `CopyControllerSceneTypeMask` | 100.00% | Verified exact |
| `0x004e6690` | `$CRT_CPP_Initializer(1672)` | 100.00% | Verified exact |
| `0x004e66a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004e66b0` | `$CRT_CPP_Initializer(1674)` | 50.00% | Reviewed near match |
| `0x004e66c0` | `ContactCacheController::ContactCacheController` | 54.90% | Work in progress |
| `0x004e6730` | `ContactCacheAllocationSize` | 100.00% | Verified exact |
| `0x004e6740` | `DeleteContactCacheController` | 68.97% | Work in progress |
| `0x004e6780` | `$CRT_CPP_Initializer(1676)` | 75.00% | Reviewed near match |
| `0x004e67c0` | `GameManager::MoveObjects` | 43.35% | Work in progress |
| `0x004e6a00` | `GameManager::PrepareComponents` | 94.74% | Work in progress |
| `0x004e6a30` | `GameObject::RefreshCollisionState` | 46.15% | Work in progress |
| `0x004e6aa0` | `GameManager::RefreshCollisionStates` | 100.00% | Verified exact |
| `0x004e6ad0` | `GameManager::SolveContacts` | 27.44% | Work in progress |
| `0x004e71a0` | `$CRT_CPP_Initializer(1679)` | 100.00% | Verified exact |
| `0x004e71b0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004e71c0` | `BeginProfileRange` | 45.23% | Work in progress |
| `0x004e74c0` | `TimeBarProfiler::TimeBarProfiler` | 32.33% | Work in progress |
| `0x004e77f0` | `EndProfileRange` | 44.13% | Work in progress |
| `0x004e7ac0` | `$CRT_CPP_Initializer(1681)` | 100.00% | Verified exact |
| `0x004e7ad0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004e7ae0` | `GameManager::SetControllerFrame` | 72.00% | Work in progress |
| `0x004e7b10` | `InitializeRendererFloatingPoint` | 71.43% | Work in progress |
| `0x004e7b30` | `SaveFloatingPointControl` | 100.00% | Verified exact |
| `0x004e7b40` | `RestoreFloatingPointControl` | 100.00% | Verified exact |
| `0x004e7b50` | `ShowDiagnosticDialog` | 100.00% | Verified exact |
| `0x004e7b90` | `AllocateAlignedMemory` | 100.00% | Verified exact |
| `0x004e7bb0` | `DecompressGtcBlock` | 9.78% | Work in progress |
| `0x004e7de0` | `GetCarDisplayIndexedRecord` | 100.00% | Verified exact |
| `0x004e7df0` | `$CRT_CPP_Initializer(1685)` | 100.00% | Verified exact |
| `0x004e7e00` | `Static initializer for g_surfaceManagerFactoryRegistration` | 100.00% | Verified exact |
| `0x004e7e20` | `ConstructCarDisplayIndexedRecordOwner` | 81.16% | Work in progress |
| `0x004e7e80` | `GetCarDisplayIndexedRecordOwnerSize` | 100.00% | Verified exact |
| `0x004e7e90` | `CarDisplayIndexedRecordOwnerDestroy` | 100.00% | Verified exact |
| `0x004e7ec0` | `NormalizeCarDisplayIndexedRecords` | 100.00% | Verified exact |
| `0x004e7ef0` | `$CRT_CPP_Initializer(1687)` | 100.00% | Verified exact |
| `0x004e7f00` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004e7f10` | `ModelSkin::ModelSkin` | 65.05% | Work in progress |
| `0x004e8030` | `ModelSkin::ReleaseStorage` | 42.11% | Work in progress |
| `0x004e8090` | `UpdateFoyerMeshVertices` | 7.52% | Work in progress |
| `0x004e82b0` | `UploadFoyerMeshVertices` | 4.04% | Work in progress |
| `0x004e83b0` | `$CRT_CPP_Initializer(1689)` | 100.00% | Verified exact |
| `0x004e83c0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004e83d0` | `$CRT_CPP_Initializer(1691)` | 100.00% | Verified exact |
| `0x004e83e0` | `Static initializer for g_vizTransform` | 100.00% | Verified exact |
| `0x004e8490` | `$CRT_CPP_Initializer(1693)` | 100.00% | Verified exact |
| `0x004e84a0` | `Static initializer for g_vizColour` | 100.00% | Verified exact |
| `0x004e84c0` | `$CRT_CPP_Initializer(1695)` | 100.00% | Verified exact |
| `0x004e84d0` | `Static initializer for g_vizViewerPosition` | 100.00% | Verified exact |
| `0x004e84f0` | `$CRT_CPP_Initializer(1697)` | 100.00% | Verified exact |
| `0x004e8500` | `Static initializer for g_vizApplicationValue0x5c` | 100.00% | Verified exact |
| `0x004e8520` | `$CRT_CPP_Initializer(1699)` | 100.00% | Verified exact |
| `0x004e8530` | `Static initializer for g_vizApplicationValue0x60` | 100.00% | Verified exact |
| `0x004e8550` | `$CRT_CPP_Initializer(1701)` | 100.00% | Verified exact |
| `0x004e8560` | `Static initializer for g_vizVertexSource` | 100.00% | Verified exact |
| `0x004e8570` | `$CRT_CPP_Initializer(1703)` | 100.00% | Verified exact |
| `0x004e8580` | `Static initializer for g_vizTriangleSource` | 100.00% | Verified exact |
| `0x004e8590` | `$CRT_CPP_Initializer(1705)` | 100.00% | Verified exact |
| `0x004e85a0` | `Static initializer for g_vizDefaultTransform` | 100.00% | Verified exact |
| `0x004e8650` | `$CRT_CPP_Initializer(1707)` | 100.00% | Verified exact |
| `0x004e8660` | `Static initializer for g_vizDefaultColour` | 100.00% | Verified exact |
| `0x004e8680` | `$CRT_CPP_Initializer(1709)` | 100.00% | Verified exact |
| `0x004e8690` | `Static initializer for g_vizDefaultViewerPosition` | 100.00% | Verified exact |
| `0x004e86b0` | `IsVizActive` | 100.00% | Verified exact |
| `0x004e86c0` | `SetVizVertices` | 100.00% | Verified exact |
| `0x004e86f0` | `SetVizTriangles` | 100.00% | Verified exact |
| `0x004e8720` | `VizAddMesh` | 80.47% | Work in progress |
| `0x004e8830` | `VizFinishFrame` | 100.00% | Verified exact |
| `0x004e8890` | `VizAddShape` | 100.00% | Verified exact |
| `0x004e8900` | `VizAddWorldMesh` | 100.00% | Verified exact |
| `0x004e89e0` | `VizDrawCylinder` | 100.00% | Verified exact |
| `0x004e8a80` | `VizDrawSphere` | 100.00% | Verified exact |
| `0x004e8b40` | `VizSetColour` | 100.00% | Verified exact |
| `0x004e8b60` | `VizSetTransparent` | 100.00% | Verified exact |
| `0x004e8b80` | `VizResetState` | 82.14% | Work in progress |
| `0x004e8c00` | `VizIsViewerInsideCylinder` | 61.36% | Work in progress |
| `0x004e8d60` | `VizIsViewerInsideSphere` | 100.00% | Verified exact |
| `0x004e8e80` | `$CRT_CPP_Initializer(1711)` | 100.00% | Verified exact |
| `0x004e8e90` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004e8ea0` | `SkyBox::SkyBox` | 72.73% | Work in progress |
| `0x004e8f60` | `DestroySkyBox` | 100.00% | Verified exact |
| `0x004e8f80` | `SkyBox::~SkyBox` | 86.49% | Work in progress |
| `0x004e9360` | `RemoveSkyBox` | 100.00% | Verified exact |
| `0x004e9390` | `ForwardPositionToChildGeometry` | 100.00% | Verified exact |
| `0x004e93a0` | `$CRT_CPP_Initializer(1713)` | 100.00% | Verified exact |
| `0x004e93b0` | `$CRT_CPP_Initializer(1714)` | 100.00% | Verified exact |
| `0x004e9400` | `$CRT_CPP_Initializer(1715)` | 100.00% | Verified exact |
| `0x004e9410` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004e9420` | `DisplayRenderer::TryReuseVertexStorage` | 67.89% | Work in progress |
| `0x004e94b0` | `DisplayRenderer::CreateVertexBuffer` | 59.02% | Work in progress |
| `0x004e9540` | `RendererVertexBuffer::Release` | 100.00% | Verified exact |
| `0x004e9640` | `DisplayRenderer::AllocateVertexStorage` | 55.38% | Work in progress |
| `0x004e96a0` | `RendererVertexBuffer::ConfigureFromStorage` | 26.97% | Work in progress |
| `0x004e9770` | `RendererVertexBuffer::Lock` | 82.44% | Work in progress |
| `0x004e9810` | `RendererVertexBuffer::Unlock` | 67.73% | Work in progress |
| `0x004e9960` | `RendererVertexBuffer::CopyFromVertexData` | 45.18% | Work in progress |
| `0x004e9b20` | `RendererVertexBuffer::CopyVerticesFrom` | 41.92% | Work in progress |
| `0x004e9d00` | `RendererVertexBuffer::CopyToVertexData` | 62.39% | Work in progress |
| `0x004e9d80` | `RendererVertexBuffer::SetBufferPolicy` | 31.58% | Work in progress |
| `0x004e9db0` | `DisplayRenderer::PrepareDrawPlan` | 82.61% | Work in progress |
| `0x004e9df0` | `RendererVertexBuffer::SetMode` | 100.00% | Verified exact |
| `0x004e9e10` | `DisplayRenderer::CreateIndexBuffer` | 30.86% | Work in progress |
| `0x004e9f20` | `RendererIndexBuffer::ReleaseDeviceBuffer` | 100.00% | Verified exact |
| `0x004e9f40` | `RendererIndexBuffer::Upload` | 69.57% | Work in progress |
| `0x004e9fa0` | `RendererIndexBuffer::SetBufferPolicy` | 37.84% | Work in progress |
| `0x004e9fd0` | `GetVertexFormat` | 100.00% | Verified exact |
| `0x004ea000` | `GetVertexFormatStride` | 100.00% | Verified exact |
| `0x004ea080` | `RendererVertexStorage::Initialize` | 66.02% | Work in progress |
| `0x004ea1e0` | `RendererVertexStorage::Reserve` | 92.68% | Work in progress |
| `0x004ea220` | `RendererVertexStorage::Lock` | 94.94% | Work in progress |
| `0x004ea2d0` | `RendererVertexStorage::Unlock` | 100.00% | Verified exact |
| `0x004ea2f0` | `RendererVertexStorage::ReleaseReference` | 92.59% | Work in progress |
| `0x004ea340` | `RendererVertexStorage::ReleaseDeviceBuffer` | 100.00% | Verified exact |
| `0x004ea360` | `RendererIndexStorage::Initialize` | 100.00% | Verified exact |
| `0x004ea3b0` | `RendererIndexStorage::Reserve` | 100.00% | Verified exact |
| `0x004ea3e0` | `RendererIndexStorage::ReleaseReference` | 91.30% | Work in progress |
| `0x004ea420` | `$CRT_CPP_Initializer(1717)` | 100.00% | Verified exact |
| `0x004ea430` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ea440` | `RendererAnimationResourceRecord::ReleaseResourceReference` | 100.00% | Verified exact |
| `0x004ea460` | `DisplayRenderer::FindOrAllocateAnimationResource` | 42.67% | Work in progress |
| `0x004ea530` | `$CRT_CPP_Initializer(1719)` | 100.00% | Verified exact |
| `0x004ea540` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ea550` | `UpdateTerrainGridEdgeSelections` | 17.68% | Work in progress |
| `0x004ea690` | `DisplayRenderer::DrawTerrain` | 29.77% | Work in progress |
| `0x004eb530` | `DisplayRenderer::BuildTerrainGridStream` | 6.52% | Work in progress |
| `0x004eb9d0` | `BuildTerrainGeometry` | 32.25% | Work in progress |
| `0x004ec2c0` | `DisplayRenderer::ConfigureStreamResources` | 33.58% | Work in progress |
| `0x004ec3d0` | `$CRT_CPP_Initializer(1721)` | 100.00% | Verified exact |
| `0x004ec3e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ec3f0` | `MouseInputDevice::SetRelativeAxisRange` | 100.00% | Verified exact |
| `0x004ec450` | `EnumerateMouseAxisObject` | 100.00% | Verified exact |
| `0x004ec470` | `MouseInputDevice::ReadState` | 100.00% | Verified exact |
| `0x004ec4d0` | `MouseInputDevice::IsButtonPressed` | 100.00% | Verified exact |
| `0x004ec500` | `MouseInputDevice::GetAxisValue` | 47.76% | Work in progress |
| `0x004ec570` | `$CRT_CPP_Initializer(1723)` | 100.00% | Verified exact |
| `0x004ec580` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ec590` | `KeyboardInputDevice::ReadState` | 88.33% | Work in progress |
| `0x004ec630` | `KeyboardInputDevice::IsKeyPressed` | 100.00% | Verified exact |
| `0x004ec650` | `$CRT_CPP_Initializer(1725)` | 100.00% | Verified exact |
| `0x004ec660` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ec670` | `JoystickEffect::JoystickEffect(void)` | 100.00% | Verified exact |
| `0x004ec680` | `JoystickEffect::JoystickEffect(struct IDirectInputDevice8A *, unsigned int, unsigned int)` | 91.09% | Work in progress |
| `0x004ec820` | `BuildConstantForceDescription` | 64.69% | Work in progress |
| `0x004eca50` | `BuildSpringDescription` | 94.53% | Work in progress |
| `0x004ecbe0` | `BuildFrictionDescription` | 94.53% | Work in progress |
| `0x004ecd70` | `BuildEnvelopedConstantDescription` | 82.74% | Work in progress |
| `0x004ed030` | `BuildSineDescription` | 89.53% | Work in progress |
| `0x004ed250` | `BuildEnvelopedSineDescription` | 85.01% | Work in progress |
| `0x004ed520` | `JoystickEffect::SetConstantForce` | 61.76% | Work in progress |
| `0x004ed580` | `JoystickEffect::SetSpringCoefficient` | 67.65% | Work in progress |
| `0x004ed5e0` | `JoystickEffect::SetFrictionCoefficient` | 67.65% | Work in progress |
| `0x004ed640` | `JoystickEffect::SetEnvelopeConstantForce` | 58.82% | Work in progress |
| `0x004ed6a0` | `JoystickEffect::SetPeriodicParameters` | 52.78% | Work in progress |
| `0x004ed700` | `JoystickEffect::SetEnvelopePeriodicParameters` | 77.78% | Work in progress |
| `0x004ed760` | `JoystickEffect::SetSquareParameters` | 75.00% | Work in progress |
| `0x004ed7c0` | `JoystickEffect::Stop` | 78.43% | Work in progress |
| `0x004ed810` | `JoystickEffect::Release` | 100.00% | Verified exact |
| `0x004ed850` | `JoystickInputDevice::Shutdown` | 100.00% | Verified exact |
| `0x004ed8c0` | `JoystickInputDevice::JoystickInputDevice` | 68.66% | Work in progress |
| `0x004ed940` | `JoystickInputDevice::HasForceFeedbackAxes` | 100.00% | Verified exact |
| `0x004ed950` | `JoystickInputDevice::BindAxes` | 100.00% | Verified exact |
| `0x004ed9a0` | `JoystickInputDevice::Initialize` | 94.78% | Work in progress |
| `0x004edb50` | `EnumerateJoystickDevice` | 95.24% | Work in progress |
| `0x004edbd0` | `EnumerateJoystickAxisObject` | 100.00% | Verified exact |
| `0x004edbf0` | `JoystickAxis::JoystickAxis` | 100.00% | Verified exact |
| `0x004edc10` | `JoystickAxis::Bind` | 100.00% | Verified exact |
| `0x004edc50` | `JoystickAxis::SetRange` | 53.70% | Work in progress |
| `0x004edcf0` | `JoystickAxis::GetNormalizedValue` | 100.00% | Verified exact |
| `0x004edd20` | `JoystickInputDevice::CountForceFeedbackAxis` | 100.00% | Verified exact |
| `0x004edd50` | `JoystickInputDevice::ReadState` | 82.68% | Work in progress |
| `0x004edec0` | `JoystickInputDevice::StopAllEffects` | 100.00% | Verified exact |
| `0x004edee0` | `JoystickInputDevice::EnableForceFeedback` | 100.00% | Verified exact |
| `0x004edf10` | `JoystickInputDevice::GetAxisCount` | 100.00% | Verified exact |
| `0x004edf20` | `JoystickInputDevice::UpdateAutoRange` | 42.42% | Work in progress |
| `0x004edfc0` | `JoystickAxis::ExpandRange` | 100.00% | Verified exact |
| `0x004ee020` | `JoystickInputDevice::IsButtonPressed` | 100.00% | Verified exact |
| `0x004ee050` | `InputDeviceRecord::GetButtonValue` | 95.24% | Reviewed near match |
| `0x004ee080` | `JoystickInputDevice::GetAxisValue` | 100.00% | Verified exact |
| `0x004ee0c0` | `JoystickInputDevice::Acquire` | 100.00% | Verified exact |
| `0x004ee110` | `JoystickInputDevice::Unacquire` | 100.00% | Verified exact |
| `0x004ee160` | `JoystickInputDevice::ResetForceFeedback` | 100.00% | Verified exact |
| `0x004ee190` | `JoystickInputDevice::InitializeEffects` | 76.92% | Work in progress |
| `0x004ee3d0` | `JoystickInputDevice::SetConstantForce` | 32.00% | Work in progress |
| `0x004ee430` | `JoystickInputDevice::SetSpring` | 100.00% | Verified exact |
| `0x004ee450` | `JoystickInputDevice::SetFriction` | 100.00% | Verified exact |
| `0x004ee470` | `JoystickInputDevice::SetSine` | 100.00% | Verified exact |
| `0x004ee4a0` | `JoystickInputDevice::SetEnvelopedConstantForce` | 100.00% | Verified exact |
| `0x004ee4c0` | `JoystickInputDevice::SetSquare` | 100.00% | Verified exact |
| `0x004ee4f0` | `JoystickInputDevice::SetEnvelopedSine` | 100.00% | Verified exact |
| `0x004ee520` | `JoystickInputDevice::StopConstantForce` | 100.00% | Verified exact |
| `0x004ee540` | `JoystickInputDevice::StopEnvelopedSine` | 100.00% | Verified exact |
| `0x004ee560` | `JoystickInputDevice::StopSpring` | 100.00% | Verified exact |
| `0x004ee580` | `JoystickInputDevice::StopFriction` | 100.00% | Verified exact |
| `0x004ee5a0` | `JoystickInputDevice::StopSine` | 100.00% | Verified exact |
| `0x004ee5c0` | `JoystickInputDevice::StopSquare` | 100.00% | Verified exact |
| `0x004ee5e0` | `JoystickInputDevice::StopEnvelopedConstantForce` | 100.00% | Verified exact |
| `0x004ee600` | `JoystickInputDevice::ReleaseEffects` | 100.00% | Verified exact |
| `0x004ee660` | `JoystickInputDevice::SetAutoCenter` | 100.00% | Verified exact |
| `0x004ee6e0` | `$CRT_CPP_Initializer(1729)` | 100.00% | Verified exact |
| `0x004ee6f0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ee700` | `InitializeAudioCommentary` | 66.67% | Work in progress |
| `0x004ee7a0` | `ShutdownAudioCommentary` | 51.28% | Work in progress |
| `0x004ee7e0` | `SetAudioCommentaryGain` | 21.05% | Work in progress |
| `0x004ee800` | `QueueAudioCommentary` | 24.00% | Work in progress |
| `0x004ee820` | `StopAudioCommentary` | 55.38% | Work in progress |
| `0x004ee880` | `AudioService::EnqueueAudioCommentary` | 46.58% | Work in progress |
| `0x004ee900` | `AudioService::PlayNextAudioCommentary` | 12.05% | Work in progress |
| `0x004ee9b0` | `InitializeAudioPcmBuffer` | 74.70% | Work in progress |
| `0x004eeaa0` | `ShutdownAudioPcmBuffer` | 60.61% | Work in progress |
| `0x004eead0` | `AppendAudioPcmData` | 46.63% | Work in progress |
| `0x004eec10` | `$CRT_CPP_Initializer(1731)` | 100.00% | Verified exact |
| `0x004eec20` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004eec30` | `AudioService::StopAndReleaseAudioMusic` | 100.00% | Verified exact |
| `0x004eec50` | `AudioService::PlayCdTrack` | 75.00% | Work in progress |
| `0x004eed90` | `AudioService::StopCdTrack` | 100.00% | Verified exact |
| `0x004eedf0` | `AudioService::SetMixerVolume` | 100.00% | Verified exact |
| `0x004ef060` | `AudioService::GetMixerVolume` | 75.00% | Work in progress |
| `0x004ef2a0` | `AudioService::SetCdPlayerMode` | 66.67% | Work in progress |
| `0x004ef360` | `AudioService::SetDigitalAudioPath` | 100.00% | Verified exact |
| `0x004ef3b0` | `AudioService::StartDigitalMusicTrack` | 91.36% | Work in progress |
| `0x004ef520` | `AudioService::StopDigitalMusic` | 100.00% | Verified exact |
| `0x004ef550` | `UpdateCharacterPassiveAnimation` | 100.00% | Verified exact |
| `0x004ef560` | `AudioService::SetDigitalMusicGain` | 100.00% | Verified exact |
| `0x004ef5a0` | `AudioService::GetDigitalMusicGain` | 100.00% | Verified exact |
| `0x004ef5c0` | `AudioService::ReleaseDigitalMusic` | 100.00% | Verified exact |
| `0x004ef630` | `AudioService::CheckMediaResult` | 15.99% | Work in progress |
| `0x004ef910` | `$CRT_CPP_Initializer(1733)` | 100.00% | Verified exact |
| `0x004ef920` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ef930` | `ThreeDimensionalDirectSoundProvider::ThreeDimensionalDirectSoundProvider` | 77.78% | Work in progress |
| `0x004ef970` | `DeleteThreeDimensionalDirectSoundProvider` | 100.00% | Verified exact |
| `0x004ef990` | `AudioBackendStateView::DestroyThreeDimensionalDirectSoundProvider` | 100.00% | Verified exact |
| `0x004ef9b0` | `DeleteBaseAudioProvider` | 100.00% | Verified exact |
| `0x004ef9d0` | `ThreeDimensionalDirectSoundProvider::Initialize` | 95.60% | Work in progress |
| `0x004efab0` | `ThreeDimensionalDirectSoundProvider::ReleaseDeviceInterfaces` | 100.00% | Verified exact |
| `0x004efb20` | `CreateThreeDimensionalSourceBuffer` | 3.23% | Work in progress |
| `0x004efd60` | `ReleaseThreeDimensionalSourceBuffer` | 100.00% | Verified exact |
| `0x004efdd0` | `GetWaveSampleRate` | 100.00% | Verified exact |
| `0x004efe40` | `StopAudioPlaybackObject` | 100.00% | Verified exact |
| `0x004efee0` | `UpdateThreeDimensionalAudioSource` | 33.66% | Work in progress |
| `0x004f02f0` | `AudioBackendStateView::EnsureThreeDimensionalBuffer` | 64.96% | Work in progress |
| `0x004f03b0` | `UpdateThreeDimensionalListener` | 100.00% | Verified exact |
| `0x004f04c0` | `$CRT_CPP_Initializer(1735)` | 100.00% | Verified exact |
| `0x004f04d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f04e0` | `StereoDirectSoundProvider::StereoDirectSoundProvider` | 84.62% | Work in progress |
| `0x004f0510` | `DeleteStereoDirectSoundProvider` | 100.00% | Verified exact |
| `0x004f0530` | `AudioBackendStateView::DestroyStereoDirectSoundProvider` | 100.00% | Verified exact |
| `0x004f0550` | `StereoDirectSoundProvider::Initialize` | 1.42% | Work in progress |
| `0x004f0690` | `ReleaseDirectSoundOutputInterfaces` | 100.00% | Verified exact |
| `0x004f06c0` | `ReleaseStereoSourceBuffer` | 100.00% | Verified exact |
| `0x004f06f0` | `AudioBackendStateView::CanStopStereoAudioBuffer` | 97.87% | Reviewed near match |
| `0x004f0730` | `UpdateStereoAudioSource` | 36.29% | Work in progress |
| `0x004f0a80` | `$CRT_CPP_Initializer(1737)` | 100.00% | Verified exact |
| `0x004f0a90` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f0aa0` | `MonoDirectSoundProvider::MonoDirectSoundProvider` | 84.62% | Work in progress |
| `0x004f0b10` | `MonoDirectSoundProvider::Initialize` | 4.48% | Work in progress |
| `0x004f0c50` | `CreatePcmSourceBuffer` | 3.37% | Work in progress |
| `0x004f0e30` | `MonoDirectSoundProvider::ReleasePlaybackObject` | 100.00% | Verified exact |
| `0x004f0ea0` | `MonoDirectSoundProvider::ReleaseSourcePlaybackBuffer` | 100.00% | Verified exact |
| `0x004f0ed0` | `StartAudioPlaybackObject` | 100.00% | Verified exact |
| `0x004f0f20` | `IsAudioPlaybackObjectActive` | 100.00% | Verified exact |
| `0x004f0f50` | `SetAudioPlaybackFrequency` | 70.00% | Work in progress |
| `0x004f0fb0` | `ResetAudioPlaybackPosition` | 100.00% | Verified exact |
| `0x004f0fd0` | `UpdateMonoAudioSource` | 53.23% | Work in progress |
| `0x004f1180` | `$CRT_CPP_Initializer(1739)` | 100.00% | Verified exact |
| `0x004f1190` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f11a0` | `FindAudioGameObject` | 100.00% | Verified exact |
| `0x004f11c0` | `HasAudioGameObjectPosition` | 100.00% | Verified exact |
| `0x004f11e0` | `GetAudioGameObjectPosition` | 58.06% | Work in progress |
| `0x004f1240` | `CopyAudioSpatialWorldPosition` | 100.00% | Verified exact |
| `0x004f1270` | `CopyAudioSpatialBasis` | 17.91% | Work in progress |
| `0x004f12e0` | `AudioService::GetAudioFrameDuration` | 100.00% | Verified exact |
| `0x004f1300` | `$CRT_CPP_Initializer(1741)` | 100.00% | Verified exact |
| `0x004f1310` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f1320` | `DigitalMusicThreadProc` | 75.00% | Work in progress |
| `0x004f1340` | `RunDigitalMusicWorker` | 77.59% | Work in progress |
| `0x004f13e0` | `DigitalMusicController::DigitalMusicController` | 100.00% | Verified exact |
| `0x004f1470` | `DigitalMusicController::Shutdown` | 100.00% | Verified exact |
| `0x004f14e0` | `DigitalMusicController::OpenWaveFile` | 55.94% | Work in progress |
| `0x004f1800` | `DigitalMusicController::CloseWaveFile` | 100.00% | Verified exact |
| `0x004f1860` | `DigitalMusicController::StartPlayback` | 92.59% | Work in progress |
| `0x004f18c0` | `DigitalMusicController::StopPlaybackIfActive` | 100.00% | Verified exact |
| `0x004f1900` | `DigitalMusicController::SetEnabled` | 82.76% | Work in progress |
| `0x004f1970` | `DigitalMusicController::ResetFileAndStreamState` | 88.00% | Work in progress |
| `0x004f19b0` | `DigitalMusicController::StopAndReset` | 100.00% | Verified exact |
| `0x004f19d0` | `DigitalMusicController::UpdatePlaybackBuffer` | 61.81% | Work in progress |
| `0x004f1bc0` | `DigitalMusicController::StopAndReleasePlaybackBuffer` | 100.00% | Verified exact |
| `0x004f1c00` | `RestoreDigitalMusicOutput` | 32.79% | Work in progress |
| `0x004f1d10` | `DigitalMusicController::Reopen` | 100.00% | Verified exact |
| `0x004f1d40` | `DigitalMusicController::SetDigitalMusicBufferGain` | 100.00% | Verified exact |
| `0x004f1d70` | `DigitalMusicController::DecodeAdpcmBlock` | 26.89% | Work in progress |
| `0x004f1fa0` | `DigitalMusicController::CopyDecodedSamples` | 33.13% | Work in progress |
| `0x004f2070` | `DigitalMusicController::ReadFileBytes` | 75.36% | Work in progress |
| `0x004f20c0` | `DigitalMusicController::SkipFileBytes` | 100.00% | Verified exact |
| `0x004f20f0` | `$CRT_CPP_Initializer(1743)` | 100.00% | Verified exact |
| `0x004f2100` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f2110` | `CommentaryAudioStream::CommentaryAudioStream` | 17.39% | Work in progress |
| `0x004f2250` | `CommentaryAudioStream::~CommentaryAudioStream` | 100.00% | Verified exact |
| `0x004f2270` | `CommentaryAudioStream::UpdateBuffer` | 39.82% | Work in progress |
| `0x004f2450` | `CommentaryAudioStream::Play` | 23.88% | Work in progress |
| `0x004f24e0` | `CommentaryAudioStream::Stop` | 67.39% | Work in progress |
| `0x004f2560` | `CommentaryAudioStream::SetGain` | 100.00% | Verified exact |
| `0x004f2590` | `CommentaryAudioStream::IsReading` | 100.00% | Verified exact |
| `0x004f25a0` | `BeginAudioRead` | 80.46% | Work in progress |
| `0x004f2610` | `WaitForAudioRead` | 100.00% | Verified exact |
| `0x004f2690` | `CountPendingAudioReads` | 100.00% | Verified exact |
| `0x004f26b0` | `FindCompletedAudioRead` | 97.96% | Reviewed near match |
| `0x004f2730` | `GetAudioReadRequest` | 100.00% | Verified exact |
| `0x004f2740` | `CommentaryAudioStream::StartRead` | 44.68% | Work in progress |
| `0x004f2990` | `CommentaryAudioStream::FinishRead` | 75.00% | Work in progress |
| `0x004f29f0` | `CommentaryAudioStream::DecodePcm` | 17.96% | Work in progress |
| `0x004f2ea0` | `CommentaryAudioStream::ReleasePlaybackBuffer` | 100.00% | Verified exact |
| `0x004f2ec0` | `CommentaryAudioStream::RestorePlaybackBuffer` | 30.08% | Work in progress |
| `0x004f2fd0` | `ControllerRecordingPeerMessageHandler` | 100.00% | Verified exact |
| `0x004f2ff0` | `ControllerRecordingLobbyMessageHandler` | 100.00% | Verified exact |
| `0x004f3010` | `ControllerRecordingService::DispatchDirectPlayMessage` | 41.10% | Work in progress |
| `0x004f3080` | `GetDirectPlayMessagePayloadSize` | 46.88% | Work in progress |
| `0x004f3100` | `ControllerRecordingService::HandleDirectPlayMessage` | 50.48% | Work in progress |
| `0x004f3550` | `ControllerRecordingService::ProcessSpecialInputCommand` | 55.00% | Work in progress |
| `0x004f3620` | `ControllerRecordingService::RecordPeerState` | 94.34% | Work in progress |
| `0x004f3670` | `ControllerRecordingService::ProcessValue` | 50.35% | Work in progress |
| `0x004f37d0` | `ControllerRecordingService::GetProviderKeyValue` | 100.00% | Verified exact |
| `0x004f37f0` | `ControllerRecordingService::RemoveProviderKey` | 100.00% | Verified exact |
| `0x004f3820` | `ControllerRecordingObjectMap::Initialize` | 20.49% | Work in progress |
| `0x004f3930` | `ControllerRecordingObjectMap::Shutdown` | 100.00% | Verified exact |
| `0x004f3980` | `ControllerRecordingObjectMap::CreatePacket` | 61.43% | Work in progress |
| `0x004f3a30` | `ControllerRecordingObjectMap::AllocatePacket` | 33.77% | Work in progress |
| `0x004f3a90` | `ControllerRecordingObjectMap::ClearMatchingId` | 69.33% | Work in progress |
| `0x004f3b00` | `ControllerRecordingProviderEntry::CancelPending` | 100.00% | Verified exact |
| `0x004f3b20` | `ControllerRecordingProviderEntry::SetKey` | 100.00% | Verified exact |
| `0x004f3b40` | `ControllerRecordingProviderMap::Initialize` | 36.59% | Work in progress |
| `0x004f3ba0` | `ControllerRecordingProviderMap::Shutdown` | 41.12% | Work in progress |
| `0x004f3c20` | `ControllerRecordingProviderMap::Add` | 61.73% | Work in progress |
| `0x004f3c90` | `ControllerRecordingProviderMap::SetState` | 95.00% | Reviewed near match |
| `0x004f3d00` | `ControllerRecordingProviderMap::FindValue` | 65.75% | Work in progress |
| `0x004f3d60` | `ControllerRecordingProviderMap::Remove` | 94.29% | Work in progress |
| `0x004f3dd0` | `ControllerRecordingProviderMap::PruneExpiredEntries` | 89.71% | Work in progress |
| `0x004f3e70` | `ControllerRecordingMessageQueue::Initialize` | 100.00% | Verified exact |
| `0x004f3eb0` | `ControllerRecordingMessageQueue::Shutdown` | 74.29% | Work in progress |
| `0x004f3ef0` | `ControllerRecordingMessageQueue::EnsureBytes` | 78.57% | Work in progress |
| `0x004f3f20` | `ControllerRecordingMessageQueue::Enqueue` | 63.56% | Work in progress |
| `0x004f40d0` | `ControllerRecordingMessageQueue::Dequeue` | 69.70% | Work in progress |
| `0x004f4190` | `ControllerRecordingService::RecordInput` | 25.79% | Work in progress |
| `0x004f4450` | `ControllerRecordingService::UpdateInputRecord` | 43.24% | Work in progress |
| `0x004f44c0` | `ControllerRecordingService::ReceiveRemoteInput` | 57.29% | Work in progress |
| `0x004f4600` | `ControllerRecordingService::SendRequestedInput` | 23.85% | Work in progress |
| `0x004f46a0` | `ControllerRecordingService::HasInputFrame` | 18.42% | Work in progress |
| `0x004f4710` | `ControllerRecordingService::RequestInputFrame` | 60.38% | Work in progress |
| `0x004f47c0` | `ControllerRecordingService::PollRequestedInput` | 69.23% | Work in progress |
| `0x004f4870` | `ControllerRecordingProviderAssociations::Initialize` | 100.00% | Verified exact |
| `0x004f4890` | `ControllerRecordingProviderAssociations::AllocateAssociation` | 100.00% | Verified exact |
| `0x004f48c0` | `ControllerRecordingProviderAssociations::PruneStaleAssociations` | 47.76% | Work in progress |
| `0x004f4930` | `$CRT_CPP_Initializer(1749)` | 100.00% | Verified exact |
| `0x004f4940` | `Static initializer for g_splineDefaultPoint` | 100.00% | Verified exact |
| `0x004f4960` | `$CRT_CPP_Initializer(1751)` | 100.00% | Verified exact |
| `0x004f4970` | `Static initializer for g_splineDefaultTangent` | 100.00% | Verified exact |
| `0x004f4a00` | `$CRT_CPP_Initializer(1755)` | 100.00% | Verified exact |
| `0x004f4a10` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f4a20` | `$CRT_CPP_Initializer(1757)` | 100.00% | Verified exact |
| `0x004f4a30` | `Static initializer for g_multimediaTimerStorage` | 100.00% | Verified exact |
| `0x004f4a40` | `InitializeMultimediaTimerService` | 53.01% | Work in progress |
| `0x004f4ad0` | `ShutdownMultimediaTimerService` | 100.00% | Verified exact |
| `0x004f4af0` | `MultimediaTimerService::EndPeriod` | 100.00% | Verified exact |
| `0x004f4b10` | `MultimediaTimerService::CreatePeriodicEvent` | 100.00% | Verified exact |
| `0x004f4b40` | `MultimediaTimerService::KillPeriodicEvent` | 100.00% | Verified exact |
| `0x004f4b60` | `MultimediaTimerService::CreateNamedMutex` | 100.00% | Verified exact |
| `0x004f4b90` | `MultimediaTimerService::CloseMutex` | 100.00% | Verified exact |
| `0x004f4bb0` | `MultimediaTimerService::AcquireNamedMutex` | 67.80% | Work in progress |
| `0x004f4c00` | `MultimediaTimerService::ReleaseNamedMutex` | 100.00% | Verified exact |
| `0x004f4c30` | `$CRT_CPP_Initializer(1759)` | 100.00% | Verified exact |
| `0x004f4c40` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f4c50` | `CollisionServiceDetachAll` | 100.00% | Verified exact |
| `0x004f4c80` | `CollisionServiceSetPrimitivePosition` | 100.00% | Verified exact |
| `0x004f4ca0` | `CollisionServiceSetTransform` | 100.00% | Verified exact |
| `0x004f4cc0` | `CollisionServiceObject::RelocateResourceData` | 100.00% | Verified exact |
| `0x004f4cf0` | `CollisionServiceObject::CreateProxy` | 70.00% | Work in progress |
| `0x004f4d30` | `CollisionServiceObject::AddTerrainInternal` | 100.00% | Verified exact |
| `0x004f4dc0` | `CollisionServiceObject::DestroyProxy` | 100.00% | Verified exact |
| `0x004f4df0` | `CollisionServiceObject::DetachProxy` | 100.00% | Verified exact |
| `0x004f4e00` | `CollisionServiceObject::AttachProxy` | 100.00% | Verified exact |
| `0x004f4e10` | `CollisionServiceObject::FreeResourceData` | 69.23% | Work in progress |
| `0x004f4e40` | `CollisionServicePrepareQuery` | 100.00% | Verified exact |
| `0x004f4e70` | `CollisionServiceQuerySphere` | 100.00% | Verified exact |
| `0x004f4e90` | `CollisionServiceQuerySegment` | 100.00% | Verified exact |
| `0x004f4eb0` | `CollisionServiceSweep` | 24.60% | Work in progress |
| `0x004f4ff0` | `CollisionServiceObject::GenerateBoundingBoxInternal` | 72.06% | Work in progress |
| `0x004f50c0` | `$CRT_CPP_Initializer(1761)` | 100.00% | Verified exact |
| `0x004f50d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f50e0` | `CollisionModelTransform::ResetIdentity` | 31.58% | Work in progress |
| `0x004f5120` | `$CRT_CPP_Initializer(1763)` | 100.00% | Verified exact |
| `0x004f5130` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f5140` | `SpatialLinkRegistry::SpatialLinkRegistry` | 100.00% | Verified exact |
| `0x004f5160` | `SpatialLinkRegistry::Insert` | 80.00% | Work in progress |
| `0x004f5180` | `SpatialLinkRegistry::Remove` | 100.00% | Verified exact |
| `0x004f51b0` | `CollisionSpatialIndex::CollisionSpatialIndex` | 81.89% | Work in progress |
| `0x004f5260` | `CollisionSpatialIndex::InsertStatic` | 100.00% | Verified exact |
| `0x004f5290` | `CollisionSpatialIndex::InsertDynamic` | 100.00% | Verified exact |
| `0x004f52d0` | `CollisionSpatialIndex::RemoveStatic` | 100.00% | Verified exact |
| `0x004f52f0` | `CollisionSpatialIndex::RemoveDynamic` | 100.00% | Verified exact |
| `0x004f5330` | `CollisionSpatialIndex::UpdateStatic` | 100.00% | Verified exact |
| `0x004f5340` | `CollisionSpatialIndex::UpdateDynamic` | 100.00% | Verified exact |
| `0x004f5370` | `PrepareCollisionSpatialQueries` | 100.00% | Verified exact |
| `0x004f53a0` | `CollisionSpatialIndex::QuerySphere` | 100.00% | Verified exact |
| `0x004f53e0` | `CollisionSpatialIndex::QuerySegment` | 98.25% | Work in progress |
| `0x004f5480` | `$CRT_CPP_Initializer(1765)` | 100.00% | Verified exact |
| `0x004f5490` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f54a0` | `BitmapImage::LoadFile` | 16.92% | Work in progress |
| `0x004f59c0` | `BitmapImage::ReleaseStorage` | 95.24% | Reviewed near match |
| `0x004f5a00` | `BitmapImage::Destroy` | 100.00% | Verified exact |
| `0x004f5a10` | `BitmapImage::WriteBitmapTgaFile` | 28.33% | Work in progress |
| `0x004f5c40` | `BitmapImage::GetPixel` | 50.00% | Work in progress |
| `0x004f5cc0` | `BitmapImage::GetPixelColor` | 48.48% | Work in progress |
| `0x004f5d40` | `$CRT_CPP_Initializer(1767)` | 100.00% | Verified exact |
| `0x004f5d50` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f5d60` | `GetFoyerMeshUpdateService` | 100.00% | Verified exact |
| `0x004f5da0` | `DestroyFoyerMeshUpdateService` | 100.00% | Verified exact |
| `0x004f5dc0` | `OnFoyerMeshUpdateServiceExit` | 100.00% | Verified exact |
| `0x004f5dd0` | `UpdateFoyerMeshAndUpload` | 5.05% | Work in progress |
| `0x004f60d0` | `$CRT_CPP_Initializer(1769)` | 100.00% | Verified exact |
| `0x004f60e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f60f0` | `FoyerSkeletonRecord::BindFoyerSkeletonRecord` | 35.79% | Work in progress |
| `0x004f61a0` | `FoyerSkeletonRecord::RebuildFoyerSkeletonRecordTransform` | 40.20% | Work in progress |
| `0x004f62f0` | `$CRT_CPP_Initializer(1771)` | 100.00% | Verified exact |
| `0x004f6300` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f6310` | `InitializePlatformServices` | 86.96% | Work in progress |
| `0x004f6360` | `ShutdownPlatformServices` | 100.00% | Verified exact |
| `0x004f63a0` | `$CRT_CPP_Initializer(1773)` | 100.00% | Verified exact |
| `0x004f63b0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f63c0` | `AcquireFoyerAnimationMasterCache` | 85.71% | Work in progress |
| `0x004f6410` | `ReleaseFoyerAnimationMasterCache` | 60.00% | Work in progress |
| `0x004f6440` | `FoyerAnimationMasterCache::FoyerAnimationMasterCache` | 100.00% | Verified exact |
| `0x004f6490` | `FoyerAnimationMasterCache::~FoyerAnimationMasterCache` | 75.56% | Work in progress |
| `0x004f64d0` | `FoyerAnimationMasterCache::FindOrAdd` | 66.14% | Work in progress |
| `0x004f6610` | `FoyerAnimationMasterCache::ActivateAnim` | 70.97% | Work in progress |
| `0x004f67e0` | `FoyerAnimationMasterCache::Release` | 84.85% | Work in progress |
| `0x004f6820` | `$CRT_CPP_Initializer(1775)` | 100.00% | Verified exact |
| `0x004f6830` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f6840` | `FoyerAnimationPlayer::FoyerAnimationPlayer` | 34.62% | Work in progress |
| `0x004f68a0` | `FoyerAnimationPlayer::~FoyerAnimationPlayer` | 53.33% | Work in progress |
| `0x004f68c0` | `FoyerAnimationPlayer::Bind` | 100.00% | Verified exact |
| `0x004f68f0` | `FoyerAnimationPlayer::Update` | 27.39% | Work in progress |
| `0x004f6dc0` | `FUN_004f6dc0` | 100.00% | Verified exact |
| `0x004f6dd0` | `$CRT_CPP_Initializer(1777)` | 100.00% | Verified exact |
| `0x004f6de0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f6df0` | `TerrainObject::InitEditorData` | 73.50% | Work in progress |
| `0x004f6eb0` | `TerrainObject::SaveOffsetHeights` | 100.00% | Verified exact |
| `0x004f6f50` | `$CRT_CPP_Initializer(1779)` | 100.00% | Verified exact |
| `0x004f6f60` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f6f70` | `WaterSheet::WaterSheet` | 32.43% | Work in progress |
| `0x004f71c0` | `DestroyWaterSheet` | 100.00% | Verified exact |
| `0x004f71e0` | `WaterSheet::~WaterSheet` | 100.00% | Verified exact |
| `0x004f71f0` | `InitializeWaterSheet` | 38.03% | Work in progress |
| `0x004f75c0` | `RemoveWaterSheet` | 90.91% | Work in progress |
| `0x004f7690` | `WaterSheet::AddRipple` | 48.65% | Work in progress |
| `0x004f7c90` | `WaterSheet::UpdateCell` | 51.16% | Work in progress |
| `0x004f7d10` | `WaterSheet::BuildVertices` | 40.94% | Work in progress |
| `0x004f81b0` | `GetWaterSheetBackSortKey` | 100.00% | Verified exact |
| `0x004f8260` | `$CRT_CPP_Initializer(1781)` | 100.00% | Verified exact |
| `0x004f8270` | `$CRT_CPP_Initializer(1782)` | 100.00% | Verified exact |
| `0x004f8450` | `$CRT_CPP_Initializer(1783)` | 100.00% | Verified exact |
| `0x004f8460` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f8470` | `IntersectTerrainTriangle` | 76.23% | Work in progress |
| `0x004f88f0` | `TraverseTerrainGridRay` | 77.74% | Work in progress |
| `0x004f8ab0` | `ClipTerrainGridSegment` | 100.00% | Verified exact |
| `0x004f8c40` | `ClipTerrainGridBoundary` | 82.05% | Work in progress |
| `0x004f8da0` | `TraverseCollisionGridRay` | 78.79% | Work in progress |
| `0x004f8e30` | `FUN_004f8e30` | 100.00% | Verified exact |
| `0x004f8e50` | `FUN_004f8e50` | 100.00% | Verified exact |
| `0x004f8e70` | `FUN_004f8e70` | 100.00% | Verified exact |
| `0x004f8e90` | `FUN_004f8e90` | 100.00% | Verified exact |
| `0x004f8eb0` | `FUN_004f8eb0` | 100.00% | Verified exact |
| `0x004f8ed0` | `FUN_004f8ed0` | 100.00% | Verified exact |
| `0x004f8ef0` | `FUN_004f8ef0` | 100.00% | Verified exact |
| `0x004f8f10` | `FUN_004f8f10` | 100.00% | Verified exact |
| `0x004f9030` | `$CRT_CPP_Initializer(1805)` | 100.00% | Verified exact |
| `0x004f9040` | `Static initializer for g_spatialGridOrigin` | 100.00% | Verified exact |
| `0x004f90c0` | `$CRT_CPP_Initializer(1809)` | 100.00% | Verified exact |
| `0x004f90d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004f90e0` | `GetSpatialGridShift` | 100.00% | Verified exact |
| `0x004f9110` | `CollisionGeometryStorage::InitializeTerrain` | 100.00% | Verified exact |
| `0x004f9150` | `CollisionGeometryStorage::Clear` | 100.00% | Verified exact |
| `0x004f9170` | `MinimizeCollisionVector` | 100.00% | Verified exact |
| `0x004f91b0` | `MaximizeCollisionVector` | 100.00% | Verified exact |
| `0x004f91f0` | `CollisionShapeSet::GetMinimum` | 65.28% | Work in progress |
| `0x004f9340` | `CollisionShapeSet::GetMaximum` | 63.21% | Work in progress |
| `0x004f9490` | `CollisionGeometryStorage::Allocate` | 25.93% | Work in progress |
| `0x004f9640` | `CollisionGeometryStorage::Release` | 100.00% | Verified exact |
| `0x004f96a0` | `CollisionGeometryView::TestCollisionGeometryPair` | 21.90% | Work in progress |
| `0x004f97f0` | `CollisionGeometryView::TestCollisionGeometryAgainstSphere` | 19.91% | Work in progress |
| `0x004f9cb0` | `RemoveOpposedMeshContacts` | 78.20% | Work in progress |
| `0x004f9d50` | `CollisionGeometryView::TestCollisionGeometryAgainstBox` | 20.22% | Work in progress |
| `0x004fa210` | `CollisionGeometryView::IntersectSegment` | 67.72% | Work in progress |
| `0x004fa2b0` | `CollisionGeometryView::TestGeometryBoxContact` | 28.94% | Work in progress |
| `0x004fa5c0` | `$CRT_CPP_Initializer(1811)` | 100.00% | Verified exact |
| `0x004fa5d0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fa5e0` | `CollisionResourceChildren::Clear` | 0.00% | Work in progress |
| `0x004fa600` | `CollisionResourceChildren::Release` | 100.00% | Verified exact |
| `0x004fa670` | `CollisionResourceChildren::Serialize` | 58.01% | Work in progress |
| `0x004fa790` | `CollisionResourceChildren::Relocate` | 85.71% | Work in progress |
| `0x004fa7f0` | `CollisionChildDefinitions::CreateProxies` | 68.66% | Work in progress |
| `0x004fa8f0` | `CollisionResource::Relocate` | 100.00% | Verified exact |
| `0x004fa930` | `CollisionGeometryStorage::Relocate` | 100.00% | Verified exact |
| `0x004fa9a0` | `CollisionCompoundTriangles::Relocate` | 100.00% | Verified exact |
| `0x004fa9e0` | `CollisionTriangleRecord::RemapCollisionTriangleVertices` | 34.38% | Work in progress |
| `0x004faa50` | `CollisionTriangleMesh::RemapVertices` | 100.00% | Verified exact |
| `0x004faa90` | `CollisionTriangleMesh::Relocate` | 59.26% | Work in progress |
| `0x004fab00` | `CollisionResource::Serialize` | 53.49% | Work in progress |
| `0x004fab80` | `CollisionGeometryStorage::Serialize` | 69.53% | Work in progress |
| `0x004facd0` | `CollisionCompoundTriangles::Serialize` | 83.95% | Work in progress |
| `0x004fad30` | `CollisionSimpleTriangles::Relocate` | 100.00% | Verified exact |
| `0x004fad40` | `CollisionTriangleMesh::Serialize` | 70.00% | Work in progress |
| `0x004fade0` | `CollisionSimpleTriangles::Serialize` | 100.00% | Verified exact |
| `0x004fae00` | `$CRT_CPP_Initializer(1817)` | 100.00% | Verified exact |
| `0x004fae10` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fae20` | `CollisionSimpleTriangles::Release` | 100.00% | Verified exact |
| `0x004fae40` | `CollisionSimpleTriangles::FillTerrainSphereTriangles` | 100.00% | Verified exact |
| `0x004fae70` | `CollisionSimpleTriangles::CollectTerrainSphereContacts` | 100.00% | Verified exact |
| `0x004faea0` | `CollisionSimpleTriangles::CollectTerrainBoxContacts` | 100.00% | Verified exact |
| `0x004faef0` | `CollisionSimpleTriangles::InitializeTerrain` | 100.00% | Verified exact |
| `0x004faf20` | `CollisionSimpleTriangles::GetMinimum` | 100.00% | Verified exact |
| `0x004faf40` | `CollisionSimpleTriangles::GetMaximum` | 100.00% | Verified exact |
| `0x004faf60` | `IntersectTerrainCollisionSegment` | 29.31% | Work in progress |
| `0x004fb020` | `$CRT_CPP_Initializer(1819)` | 100.00% | Verified exact |
| `0x004fb030` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fb040` | `CollisionTriangleMesh::Clear` | 100.00% | Verified exact |
| `0x004fb050` | `CollisionTriangleMesh::Free` | 100.00% | Verified exact |
| `0x004fb080` | `CollisionTriangleMesh::Allocate` | 14.29% | Work in progress |
| `0x004fb180` | `CollisionTriangleRecordBase::CollectIndexedTriangleSphereContacts` | 100.00% | Verified exact |
| `0x004fb240` | `CollisionTriangleRecordBase::CollectIndexedTriangleBoxContacts` | 76.09% | Work in progress |
| `0x004fb2c0` | `CollisionTriangleArrayView::CollectTriangleArraySphereContacts` | 41.74% | Work in progress |
| `0x004fb380` | `CollisionTriangleArrayView::CollectTriangleArrayBoxContacts` | 100.00% | Verified exact |
| `0x004fb3e0` | `TestIndexedCollisionTriangles` | 49.48% | Work in progress |
| `0x004fb460` | `TestCollisionTriangleArray` | 76.54% | Work in progress |
| `0x004fb4d0` | `$CRT_CPP_Initializer(1821)` | 100.00% | Verified exact |
| `0x004fb4e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fb4f0` | `SpatialIndexLink::Initialize` | 100.00% | Verified exact |
| `0x004fb550` | `CollisionQueryBounds::InitializeCollisionQueryBoundsFromEndpoints` | 100.00% | Verified exact |
| `0x004fb610` | `CollisionQueryBounds::InitializeCollisionQueryBoundsFromRadius` | 100.00% | Verified exact |
| `0x004fb680` | `SpatialIndexLink::Destroy` | 100.00% | Verified exact |
| `0x004fb690` | `SpatialIndexLink::Detach` | 36.00% | Work in progress |
| `0x004fb6e0` | `SpatialIndexLink::RefreshBounds` | 77.78% | Work in progress |
| `0x004fb710` | `SpatialIndexLink::Attach` | 100.00% | Verified exact |
| `0x004fb740` | `SpatialIndexLink::SetFilter` | 75.36% | Work in progress |
| `0x004fb7a0` | `SpatialIndexLink::Update` | 100.00% | Verified exact |
| `0x004fb7d0` | `$CRT_CPP_Initializer(1823)` | 100.00% | Verified exact |
| `0x004fb7e0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fb7f0` | `RendererAuxiliaryResourceRecord::CopyToDeviceMaterial` | 78.87% | Work in progress |
| `0x004fb860` | `$CRT_CPP_Initializer(1825)` | 100.00% | Verified exact |
| `0x004fb870` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fb880` | `ClipGuiRectangle` | 77.94% | Work in progress |
| `0x004fba10` | `$CRT_CPP_Initializer(1827)` | 100.00% | Verified exact |
| `0x004fba20` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fba30` | `CachedCollisionContact::PrepareContact` | 38.36% | Work in progress |
| `0x004fbab0` | `CachedCollisionContact::UpdateContact` | 40.08% | Work in progress |
| `0x004fbe50` | `ContactCacheController::ResetContacts` | 100.00% | Verified exact |
| `0x004fbe60` | `ContactCacheController::CollectContacts` | 51.03% | Work in progress |
| `0x004fbf50` | `ContactCacheController::PrepareContacts` | 100.00% | Verified exact |
| `0x004fbf90` | `ContactCacheController::UpdateContacts` | 100.00% | Verified exact |
| `0x004fbfd0` | `$CRT_CPP_Initializer(1829)` | 100.00% | Verified exact |
| `0x004fbfe0` | `Static initializer for g_forceSpringFactoryRegistration` | 100.00% | Verified exact |
| `0x004fc000` | `$CRT_CPP_Initializer(1831)` | 100.00% | Verified exact |
| `0x004fc010` | `Static initializer for g_forceUniJointFactoryRegistration` | 100.00% | Verified exact |
| `0x004fc030` | `$CRT_CPP_Initializer(1833)` | 100.00% | Verified exact |
| `0x004fc040` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fc050` | `ComputeSingleBodyContactImpulse` | 30.36% | Work in progress |
| `0x004fc1f0` | `ComputeTwoBodyContactImpulse` | 9.67% | Work in progress |
| `0x004fc4e0` | `ComputePenetrationCorrectionScale` | 100.00% | Verified exact |
| `0x004fc530` | `ComputeContactSeparationWeights` | 100.00% | Verified exact |
| `0x004fc580` | `SeparateContactBodies` | 87.65% | Work in progress |
| `0x004fc680` | `SeparateContactFromStaticBody` | 96.92% | Work in progress |
| `0x004fc750` | `$CRT_CPP_Initializer(1835)` | 100.00% | Verified exact |
| `0x004fc760` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fc770` | `LightningBolt::Initialize` | 62.76% | Work in progress |
| `0x004fcba0` | `LightningBolt::UpdateWander` | 67.74% | Work in progress |
| `0x004fce60` | `LightningBolt::Update` | 24.05% | Work in progress |
| `0x004fd400` | `LightningBolt::FillVertices` | 77.51% | Work in progress |
| `0x004fd580` | `LightningBolt::Render` | 85.37% | Work in progress |
| `0x004fd600` | `LightningBolt::Release` | 100.00% | Verified exact |
| `0x004fd630` | `Lightning::Lightning` | 27.69% | Work in progress |
| `0x004fdb20` | `DrawLightning` | 77.36% | Work in progress |
| `0x004fdc10` | `RemoveLightning` | 100.00% | Verified exact |
| `0x004fdcb0` | `$CRT_CPP_Initializer(1837)` | 100.00% | Verified exact |
| `0x004fdcc0` | `$CRT_CPP_Initializer(1838)` | 100.00% | Verified exact |
| `0x004fdd10` | `$CRT_CPP_Initializer(1839)` | 100.00% | Verified exact |
| `0x004fdd20` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004fdd30` | `Sea::Sea` | 29.27% | Work in progress |
| `0x004fe320` | `RemoveSea` | 100.00% | Verified exact |
| `0x004fe440` | `DrawSea` | 23.81% | Work in progress |
| `0x004fe600` | `Sea::Flush` | 21.23% | Work in progress |
| `0x004fe700` | `Sea::DrawPatch` | 27.37% | Work in progress |
| `0x004fed90` | `Sea::CreateGrids` | 27.25% | Work in progress |
| `0x004ff850` | `$CRT_CPP_Initializer(1841)` | 100.00% | Verified exact |
| `0x004ff860` | `$CRT_CPP_Initializer(1842)` | 100.00% | Verified exact |
| `0x004ff8e0` | `$CRT_CPP_Initializer(1843)` | 100.00% | Verified exact |
| `0x004ff8f0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ff900` | `$CRT_CPP_Initializer(1845)` | 100.00% | Verified exact |
| `0x004ff910` | `Static initializer for g_worldSoundFactoryRegistration` | 100.00% | Verified exact |
| `0x004ff970` | `$CRT_CPP_Initializer(1847)` | 100.00% | Verified exact |
| `0x004ff980` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x004ff990` | `$CRT_CPP_Initializer(1849)` | 100.00% | Verified exact |
| `0x004ff9a0` | `Static initializer for g_directionalLightFactoryRegistration` | 100.00% | Verified exact |
| `0x004ff9c0` | `ConstructDirectionalLight` | 92.96% | Work in progress |
| `0x004ffac0` | `$CRT_CPP_Initializer(1851)` | 100.00% | Verified exact |
| `0x004ffad0` | `Static initializer for g_pointLightFactoryRegistration` | 100.00% | Verified exact |
| `0x004ffaf0` | `ConstructPointLight` | 83.12% | Work in progress |
| `0x004ffbe0` | `$CRT_CPP_Initializer(1853)` | 100.00% | Verified exact |
| `0x004ffbf0` | `Static initializer for g_spotLightFactoryRegistration` | 100.00% | Verified exact |
| `0x004ffc10` | `ConstructSpotLight` | 76.53% | Work in progress |
| `0x004ffd60` | `InitializeSpotLight` | 55.00% | Work in progress |
| `0x004ffdb0` | `$CRT_CPP_Initializer(1855)` | 100.00% | Verified exact |
| `0x004ffdc0` | `Static initializer for g_modelAndSpotLightFactoryRegistration` | 100.00% | Verified exact |
| `0x004fff70` | `SetModelAndSpotLightDirection` | 100.00% | Verified exact |
| `0x005000e0` | `DestroyModelAndSpotLight` | 45.45% | Work in progress |
| `0x00500120` | `$CRT_CPP_Initializer(1857)` | 100.00% | Verified exact |
| `0x00500130` | `Static initializer for g_ambientLightFactoryRegistration` | 100.00% | Verified exact |
| `0x00500150` | `ConstructAmbientLight` | 77.42% | Work in progress |
| `0x00500270` | `$CRT_CPP_Initializer(1859)` | 100.00% | Verified exact |
| `0x00500280` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00500290` | `WaterCourseTemplate::WaterCourseTemplate` | 88.06% | Work in progress |
| `0x005004e0` | `WaterCourse::WaterCourse` | 100.00% | Verified exact |
| `0x00500580` | `WaterCourseInitialiseObject` | 44.23% | Work in progress |
| `0x00500d20` | `WaterCourseSegment::WaterCourseSegment` | 100.00% | Verified exact |
| `0x00500d40` | `RemoveWaterCourse` | 69.88% | Work in progress |
| `0x00500f30` | `WaterCourseSegment::BuildVertices` | 37.40% | Work in progress |
| `0x00501230` | `DrawWaterCourse` | 67.80% | Work in progress |
| `0x00501460` | `WaterCourse::EvaluateCurve` | 30.56% | Work in progress |
| `0x00501580` | `WaterCourse::SampleEdge` | 19.05% | Work in progress |
| `0x00501880` | `WaterCourseSegment::ComputeBounds` | 47.25% | Work in progress |
| `0x00501ac0` | `$CRT_CPP_Initializer(1861)` | 100.00% | Verified exact |
| `0x00501ad0` | `$CRT_CPP_Initializer(1862)` | 100.00% | Verified exact |
| `0x00501b20` | `$CRT_CPP_Initializer(1863)` | 100.00% | Verified exact |
| `0x00501b30` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00501b40` | `SpotLightLinker::SpotLightLinker` | 100.00% | Verified exact |
| `0x00501c70` | `SpotLightLinker::FollowSpline` | 92.54% | Work in progress |
| `0x00501d50` | `$CRT_CPP_Initializer(1865)` | 100.00% | Verified exact |
| `0x00501d60` | `Static initializer for g_spotLightLinkerFactoryRegistration` | 100.00% | Verified exact |
| `0x00501de0` | `FUN_00501de0` | 100.00% | Verified exact |
| `0x00501e00` | `FUN_00501e00` | 100.00% | Verified exact |
| `0x00501e20` | `FUN_00501e20` | 100.00% | Verified exact |
| `0x00501e40` | `FUN_00501e40` | 100.00% | Verified exact |
| `0x00501e60` | `FUN_00501e60` | 100.00% | Verified exact |
| `0x00501e70` | `VizCubeGeneric` | 55.17% | Work in progress |
| `0x00502000` | `VizConeGeneric` | 64.84% | Work in progress |
| `0x00502180` | `VizSphereGeneric` | 42.40% | Work in progress |
| `0x00502340` | `VizArrowGeneric` | 69.48% | Work in progress |
| `0x00502550` | `VizCylinderGeneric` | 48.47% | Work in progress |
| `0x00502790` | `$CRT_CPP_Initializer(1879)` | 100.00% | Verified exact |
| `0x005027a0` | `Static initializer for g_vizCubeBuilt` | 100.00% | Verified exact |
| `0x005027d0` | `$CRT_CPP_Initializer(1881)` | 100.00% | Verified exact |
| `0x005027e0` | `Static initializer for g_vizCylinderBuilt` | 100.00% | Verified exact |
| `0x00502810` | `$CRT_CPP_Initializer(1883)` | 100.00% | Verified exact |
| `0x00502820` | `Static initializer for g_vizSphereBuilt` | 100.00% | Verified exact |
| `0x00502850` | `$CRT_CPP_Initializer(1885)` | 100.00% | Verified exact |
| `0x00502860` | `Static initializer for g_vizConeBuilt` | 100.00% | Verified exact |
| `0x00502890` | `$CRT_CPP_Initializer(1887)` | 100.00% | Verified exact |
| `0x005028a0` | `Static initializer for g_vizArrowBuilt` | 100.00% | Verified exact |
| `0x005028d0` | `VizSource::Set` | 100.00% | Verified exact |
| `0x005028f0` | `VizSource::WriteVertices` | 100.00% | Verified exact |
| `0x005029f0` | `VizSource::VizSource` | 100.00% | Verified exact |
| `0x00502a10` | `ControllerLoadingProgress::SetControllerSelectionProgressValue` | 100.00% | Verified exact |
| `0x00502a20` | `VizSource::WriteTriangles` | 63.53% | Work in progress |
| `0x00502a90` | `RendererIndexBuffer::AppendTriangles` | 76.27% | Work in progress |
| `0x00502b30` | `VizTransform::VizTransform` | 100.00% | Verified exact |
| `0x00502b80` | `VizTransform::ApplyToFrame` | 100.00% | Verified exact |
| `0x00502bf0` | `VizTransform::ApplyInverse` | 100.00% | Verified exact |
| `0x00502c40` | `VizTransform::Apply` | 100.00% | Verified exact |
| `0x00502c90` | `VizSource::WouldOverflowVertices` | 100.00% | Verified exact |
| `0x00502cc0` | `VizSource::WouldOverflowTriangles` | 100.00% | Verified exact |
| `0x00502cf0` | `$CRT_CPP_Initializer(1889)` | 100.00% | Verified exact |
| `0x00502d00` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00502d10` | `ParseAiffAudioData` | 28.42% | Work in progress |
| `0x00502f00` | `SwapBigEndianDword` | 8.33% | Work in progress |
| `0x00502f20` | `SwapBigEndianWord` | 14.29% | Work in progress |
| `0x00502f40` | `ConvertBigEndianPcm` | 31.58% | Work in progress |
| `0x00502fc0` | `ParseWaveOrAiffAudioData` | 47.15% | Work in progress |
| `0x00503050` | `ParseWaveAudioData` | 29.80% | Work in progress |
| `0x00503180` | `GetDirectSoundErrorText` | 100.00% | Verified exact |
| `0x005032f0` | `ReportDirectSoundError` | 100.00% | Verified exact |
| `0x00503340` | `MapGameAudioGain` | 100.00% | Verified exact |
| `0x00503390` | `CopyAudioBytes` | 23.08% | Work in progress |
| `0x005033c0` | `ClearAudioBytes` | 34.62% | Work in progress |
| `0x00505300` | `CollisionBox::CollisionBox` | 15.38% | Work in progress |
| `0x00505370` | `CollisionBoxRecord::GetBoxSupportPoint` | 20.75% | Work in progress |
| `0x005054d0` | `CollisionBoxRecord::GetOpposingBoxSupportPoint` | 21.70% | Work in progress |
| `0x00505630` | `CollisionBoxRecord::TestBoxAgainstSphereRecord` | 13.76% | Work in progress |
| `0x00505ae0` | `CollisionBoxRecord::TestOrientedBoxAxes` | 60.92% | Work in progress |
| `0x00506580` | `CollisionBoxRecord::SelectMinimumBoxAxis` | 96.69% | Work in progress |
| `0x005066f0` | `CollisionBoxRecord::TestBoxAgainstBoxRecord` | 76.67% | Work in progress |
| `0x005069e0` | `CollisionBoxRecord::BuildBoxBoundingSphere` | 59.26% | Work in progress |
| `0x00506a30` | `CollisionBox::GetMinimum` | 82.65% | Work in progress |
| `0x00506b90` | `CollisionBox::GetMaximum` | 82.65% | Work in progress |
| `0x00506cf0` | `CollisionBoxRecord::GetBoxRayDepth` | 36.65% | Work in progress |
| `0x00506e60` | `CollisionBox::SetFromProxies` | 40.49% | Work in progress |
| `0x005071c0` | `FinishMeshEdgeContact` | 53.68% | Work in progress |
| `0x005072f0` | `$CRT_CPP_Initializer(1895)` | 100.00% | Verified exact |
| `0x00507300` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00507310` | `SpatialSlotNode::Initialize` | 18.18% | Work in progress |
| `0x00507320` | `SpatialSlotNode::InsertBefore` | 80.00% | Work in progress |
| `0x00507350` | `SpatialSlotNode::InsertAfter` | 45.71% | Work in progress |
| `0x00507380` | `SpatialSlotNode::Unlink` | 100.00% | Verified exact |
| `0x005073a0` | `SpatialSlotAllocator::SpatialSlotAllocator` | 27.03% | Work in progress |
| `0x00507410` | `SpatialSlotAllocator::Reset` | 100.00% | Verified exact |
| `0x00507420` | `SpatialSlotAllocator::AllocateBefore` | 68.97% | Work in progress |
| `0x00507470` | `SpatialSlotAllocator::RemoveValue` | 78.43% | Work in progress |
| `0x005074b0` | `SpatialSlotAllocator::ReleaseNode` | 100.00% | Verified exact |
| `0x005074f0` | `SpatialSlotAllocator::GetNodeIndex` | 100.00% | Verified exact |
| `0x00507510` | `SpatialSlotAllocator::GetNodeAtIndex` | 100.00% | Verified exact |
| `0x00507520` | `SpatialSlotAllocator::GetNodeValue` | 100.00% | Verified exact |
| `0x00507530` | `FindSpatialSlot` | 100.00% | Verified exact |
| `0x00507550` | `SpatialSlotAllocator::AllocateAfter` | 68.97% | Work in progress |
| `0x005075a0` | `SpatialLinkRegistry::InitializeList` | 66.67% | Work in progress |
| `0x005075d0` | `SpatialLinkRegistry::ClearHead` | 100.00% | Verified exact |
| `0x005075e0` | `SpatialLinkRegistry::InsertValue` | 70.18% | Work in progress |
| `0x00507670` | `SpatialLinkRegistry::UpdateNode` | 78.32% | Work in progress |
| `0x00507720` | `SpatialLinkRegistry::RemoveValue` | 100.00% | Verified exact |
| `0x00507740` | `SpatialLinkRegistry::RemoveNode` | 88.00% | Work in progress |
| `0x00507770` | `SpatialLinkRegistry::GetNodeIndex` | 100.00% | Verified exact |
| `0x00507780` | `SpatialLinkRegistry::GetNodeValue` | 100.00% | Verified exact |
| `0x00507790` | `$CRT_CPP_Initializer(1897)` | 100.00% | Verified exact |
| `0x005077a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x005077b0` | `FUN_005077b0` | 100.00% | Verified exact |
| `0x005078b0` | `FUN_005078b0` | 100.00% | Verified exact |
| `0x005078c0` | `SpatialPairList::Initialize` | 75.56% | Work in progress |
| `0x00507910` | `SpatialPairList::AddPair` | 13.02% | Work in progress |
| `0x00507a00` | `SpatialPairList::CanPair` | 36.07% | Work in progress |
| `0x00507a80` | `SpatialPairList::ProcessCommonPairs` | 18.75% | Work in progress |
| `0x00507be0` | `SpatialAxisIndex::InitializeFirst` | 100.00% | Verified exact |
| `0x00507ca0` | `SpatialAxisIndex::Remove` | 100.00% | Verified exact |
| `0x00507cb0` | `SpatialAxisIndex::InitializeSecond` | 100.00% | Verified exact |
| `0x00507d00` | `FUN_00507d00` | 100.00% | Verified exact |
| `0x00507d10` | `DynamicSpatialIndex::DynamicSpatialIndex` | 100.00% | Verified exact |
| `0x00507d60` | `DynamicSpatialIndex::ResetQuery` | 100.00% | Verified exact |
| `0x00507dc0` | `IntersectCollisionCandidateArrays` | 20.59% | Work in progress |
| `0x00507e10` | `DynamicSpatialIndex::CollectCandidates` | 100.00% | Verified exact |
| `0x00507e60` | `DynamicSpatialIndex::IntersectSegment` | 100.00% | Verified exact |
| `0x00507ef0` | `SpatialAxisIndex::BuildXAxisCollisionPairs` | 36.19% | Work in progress |
| `0x00507f80` | `SpatialAxisIndex::BuildZAxisCollisionPairs` | 36.19% | Work in progress |
| `0x00508010` | `SpatialAxisIndex::UpdateFirst` | 10.43% | Work in progress |
| `0x00508100` | `SpatialAxisIndex::UpdateSecond` | 10.43% | Work in progress |
| `0x005081f0` | `SpatialAxisIndex::CollectZAxisCandidates` | 8.33% | Work in progress |
| `0x00508290` | `SpatialAxisIndex::CollectXAxisCandidates` | 8.33% | Work in progress |
| `0x00508330` | `SpatialAxisIndex::InsertFirst` | 4.82% | Work in progress |
| `0x005083e0` | `SpatialAxisIndex::InsertSecond` | 4.82% | Work in progress |
| `0x00508490` | `$CRT_CPP_Initializer(1899)` | 100.00% | Verified exact |
| `0x005084a0` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x005084b0` | `SpatialGridCell::Initialize` | 100.00% | Verified exact |
| `0x005084c0` | `SpatialGridCell::Insert` | 100.00% | Verified exact |
| `0x005084e0` | `SpatialGridCell::Remove` | 100.00% | Verified exact |
| `0x00508500` | `StaticSpatialGrid::GetCell` | 100.00% | Verified exact |
| `0x00508520` | `StaticSpatialGrid::CollectGridCollisionCandidates` | 25.37% | Work in progress |
| `0x00508690` | `StaticSpatialGrid::StaticSpatialGrid` | 71.07% | Work in progress |
| `0x00508740` | `StaticSpatialGrid::Insert` | 82.47% | Work in progress |
| `0x00508840` | `StaticSpatialGrid::Remove` | 88.89% | Work in progress |
| `0x00508890` | `StaticSpatialGrid::Update` | 100.00% | Verified exact |
| `0x005088b0` | `StaticSpatialGrid::PrepareQuery` | 100.00% | Verified exact |
| `0x005088f0` | `StaticSpatialGrid::IntersectSegment` | 97.44% | Reviewed near match |
| `0x00508970` | `VisitCollisionSegmentCell` | 98.00% | Reviewed near match |
| `0x00508a10` | `CollisionPairQueryState::TryRecordCollisionPair` | 25.85% | Work in progress |
| `0x00508ca0` | `CollisionPairQueryState::TryAppendBoxContact` | 61.90% | Work in progress |
| `0x00508d70` | `$CRT_CPP_Initializer(1901)` | 100.00% | Verified exact |
| `0x00508d80` | `Static initializer for g_twoPi` | 100.00% | Verified exact |
| `0x00508da0` | `CollisionTriangleCandidates::CollisionTriangleCandidates` | 31.25% | Work in progress |
| `0x00508e10` | `ReleaseTriangleCandidates` | 60.00% | Work in progress |
| `0x00508e50` | `CollisionCompoundTriangles::Clear` | 87.10% | Work in progress |
| `0x00508ec0` | `CollisionCompoundTriangles::Release` | 100.00% | Verified exact |
| `0x00508ee0` | `CollisionCompoundTriangles::RebuildBounds` | 18.48% | Work in progress |
| `0x00509600` | `CollisionSphereRecord::AppendSphereSphereContact` | 20.09% | Work in progress |
| `0x00509760` | `CollisionSphereRecord::IntersectRayWithCollisionSphere` | 62.42% | Work in progress |
| `0x00509920` | `CollisionSphereRecord::GetSphereRayDepth` | 63.22% | Work in progress |
| `0x00509a40` | `CollisionSphereRecord::TransformCollisionSphereRecord` | 100.00% | Verified exact |
| `0x00509a90` | `CollisionCompoundTriangles::CollectCompoundBoxContacts` | 70.23% | Work in progress |
| `0x00509c40` | `CollisionCompoundTriangles::CollectCompoundSphereContacts` | 100.00% | Verified exact |
| `0x00509d00` | `CollisionCompoundTriangles::CollectCompoundBoxTriangles` | 23.24% | Work in progress |
| `0x0050a110` | `CollisionTriangleCandidates::AddRange` | 5.78% | Work in progress |
| `0x0050a280` | `CollisionTreeQueue::Reset` | 80.00% | Work in progress |
| `0x0050a2e0` | `CollisionTreeQueue::AdvanceRead` | 100.00% | Verified exact |
| `0x0050a300` | `AddLeafTriangles` | 10.14% | Work in progress |
| `0x0050a470` | `CollisionCompoundTriangles::CollectCompoundAreaTriangles` | 28.98% | Work in progress |
| `0x0050a710` | `CollisionTriangleCandidates::Insert` | 19.54% | Work in progress |
| `0x0050a810` | `CollisionTriangleCandidates::AppendRange` | 63.16% | Work in progress |
| `0x0050a890` | `CollisionTreeQueue::AdvanceWrite` | 100.00% | Verified exact |
| `0x0050a8b0` | `CollisionCompoundTriangles::CollectCompoundVolumeTriangles` | 19.12% | Work in progress |
| `0x0050ab60` | `CollisionCompoundTriangles::GetCompoundVolumeSides` | 94.25% | Work in progress |
| `0x0050abf0` | `SplitCompoundLine` | 22.38% | Work in progress |
| `0x0050ad20` | `CollisionTriangleTree::IntersectCollisionTreeSegment` | 100.00% | Verified exact |
| `0x0050ad60` | `IntersectSegmentBounds` | 18.43% | Work in progress |
| `0x0050b090` | `CollisionTriangleTree::CollectCollisionSegmentTriangles` | 30.62% | Work in progress |
| `0x0050b380` | `CollisionTriangleTree::GetCollisionChildHalfExtent` | 12.77% | Work in progress |
| `0x0050b4a0` | `AddTriangleSphereContact` | 66.29% | Work in progress |
| `0x0050b910` | `CollisionSphereContactSet::AddVertexContact` | 28.03% | Work in progress |
| `0x0050ba00` | `AddTriangleFaceContact` | 58.67% | Work in progress |
| `0x0050bbd0` | `CollisionSphereContactSet::FindEdgeWithVertex` | 58.82% | Work in progress |
| `0x0050bc00` | `CollisionSphereContactSet::FindVertex` | 31.25% | Work in progress |
| `0x0050bc30` | `CollisionSphereContactSet::RemoveEdge` | 100.00% | Verified exact |
| `0x0050bc70` | `AddTriangleEdgeContact` | 18.69% | Work in progress |
| `0x0050bea0` | `CollisionSphereContactSet::FindFaceWithVertex` | 35.48% | Work in progress |
| `0x0050bef0` | `CollisionSphereContactSet::FindEdge` | 65.00% | Work in progress |
| `0x0050bf30` | `CollisionSphereContactSet::RemoveVertices` | 11.76% | Work in progress |
| `0x0050bfd0` | `CollisionTriangleRecord::IntersectRayWithCollisionTriangle` | 54.93% | Work in progress |
