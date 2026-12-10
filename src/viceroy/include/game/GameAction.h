#pragma once

#include <optional>
#include <string_view>

namespace Viceroy {

enum class ActionId {
    None,
    OpenGameOptionsDialog,
    OpenColonyReportOptionsDialog,
    OpenSoundOptionsDialog,
    OpenPickMusicDialog,
    OpenSaveGameDialog,
    OpenLoadGameDialog,
    DeclareIndependence,
    OpenRetireDialog,
    OpenExitToDosDialog,
    FocusNextMovableUnit,
    ViewPieces,
    OpenEuropeScreen,
    OpenFindColonyDialog,
    ZoomIn,
    ZoomOut,
    SetZoom120x96,
    SetZoom60x48,
    SetZoom30x24,
    SetZoom15x12,
    ToggleHiddenTerrain,
    CenterView,
    ActivateUnitAtSelection,
    WaitForNextUnit,
    FortifyActiveUnit,
    SentryActiveUnit,
    OpenBuildColonyDialog,
    JoinColony,
    ClearForest,
    PlowFields,
    BuildRoad,
    LoadCargo,
    UnloadCargo,
    Pillage,
    OpenSailToPortDialog,
    OpenTravelPlaceDialog,
    OpenTradeStartDialog,
    BeginTradeRoute,
    ReturnToEurope,
    NoOrders,
    DumpCargoOverboard,
    OpenSureDisbandDialog,
    OpenTerrainInfoScreen,
    OpenReligiousAdviserScreen,
    OpenCongressScreen,
    OpenLaborAdviserScreen,
    OpenEconomicAdviserScreen,
    OpenColonyAdviserScreen,
    OpenNavalAdviserScreen,
    OpenForeignAffairsScreen,
    OpenIndianAdviserScreen,
    OpenScoreScreen,
    OpenTradeSelectDialog,
    OpenTradeDeleteDialog,
    CheatRevealMap,
    CheatCreateUnit,
    CheatDebugInfoFlags,
    CheatSetHumanPlayer,
    CheatKillIndians,
    CheatAdvanceRevolutionStatus,
    CheatSoundTest,
    CheatMemoryCheck,
    CheatShowStrategy,
    CheatShowColonySites,
    CheatTestRoutine,
    OpenCargoPediaScreen,
    OpenUnitPediaScreen,
    OpenTerrainPediaScreen,
    OpenSkillPediaScreen,
    OpenBuildingPediaScreen,
    OpenFatherPediaScreen,
    OpenMiscPediaScreen,
    OpenCompletePediaScreen,
    EndTurn
};

/**
 * Resolve a symbolic ActionId name (case-insensitive) from *.EXT @action= directives.
 */
std::optional<ActionId> actionIdFromName(std::string_view name);

/**
 * Return the canonical symbolic name for an ActionId.
 */
std::string_view actionIdName(ActionId id);

} // namespace Viceroy