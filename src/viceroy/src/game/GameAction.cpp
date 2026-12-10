#include "game/GameAction.h"

#include <array>
#include <cctype>
#include <utility>

namespace Viceroy {

namespace {

constexpr std::array<std::pair<ActionId, std::string_view>, 74> kActionNameTable{{
    {ActionId::None, "None"},
    {ActionId::OpenGameOptionsDialog, "OpenGameOptionsDialog"},
    {ActionId::OpenColonyReportOptionsDialog, "OpenColonyReportOptionsDialog"},
    {ActionId::OpenSoundOptionsDialog, "OpenSoundOptionsDialog"},
    {ActionId::OpenPickMusicDialog, "OpenPickMusicDialog"},
    {ActionId::OpenSaveGameDialog, "OpenSaveGameDialog"},
    {ActionId::OpenLoadGameDialog, "OpenLoadGameDialog"},
    {ActionId::DeclareIndependence, "DeclareIndependence"},
    {ActionId::OpenRetireDialog, "OpenRetireDialog"},
    {ActionId::OpenExitToDosDialog, "OpenExitToDosDialog"},
    {ActionId::FocusNextMovableUnit, "FocusNextMovableUnit"},
    {ActionId::ViewPieces, "ViewPieces"},
    {ActionId::OpenEuropeScreen, "OpenEuropeScreen"},
    {ActionId::OpenFindColonyDialog, "OpenFindColonyDialog"},
    {ActionId::ZoomIn, "ZoomIn"},
    {ActionId::ZoomOut, "ZoomOut"},
    {ActionId::SetZoom120x96, "SetZoom120x96"},
    {ActionId::SetZoom60x48, "SetZoom60x48"},
    {ActionId::SetZoom30x24, "SetZoom30x24"},
    {ActionId::SetZoom15x12, "SetZoom15x12"},
    {ActionId::ToggleHiddenTerrain, "ToggleHiddenTerrain"},
    {ActionId::CenterView, "CenterView"},
    {ActionId::ActivateUnitAtSelection, "ActivateUnitAtSelection"},
    {ActionId::WaitForNextUnit, "WaitForNextUnit"},
    {ActionId::FortifyActiveUnit, "FortifyActiveUnit"},
    {ActionId::SentryActiveUnit, "SentryActiveUnit"},
    {ActionId::OpenBuildColonyDialog, "OpenBuildColonyDialog"},
    {ActionId::JoinColony, "JoinColony"},
    {ActionId::ClearForest, "ClearForest"},
    {ActionId::PlowFields, "PlowFields"},
    {ActionId::BuildRoad, "BuildRoad"},
    {ActionId::LoadCargo, "LoadCargo"},
    {ActionId::UnloadCargo, "UnloadCargo"},
    {ActionId::Pillage, "Pillage"},
    {ActionId::OpenSailToPortDialog, "OpenSailToPortDialog"},
    {ActionId::OpenTravelPlaceDialog, "OpenTravelPlaceDialog"},
    {ActionId::OpenTradeStartDialog, "OpenTradeStartDialog"},
    {ActionId::BeginTradeRoute, "BeginTradeRoute"},
    {ActionId::ReturnToEurope, "ReturnToEurope"},
    {ActionId::NoOrders, "NoOrders"},
    {ActionId::DumpCargoOverboard, "DumpCargoOverboard"},
    {ActionId::OpenSureDisbandDialog, "OpenSureDisbandDialog"},
    {ActionId::OpenTerrainInfoScreen, "OpenTerrainInfoScreen"},
    {ActionId::OpenReligiousAdviserScreen, "OpenReligiousAdviserScreen"},
    {ActionId::OpenCongressScreen, "OpenCongressScreen"},
    {ActionId::OpenLaborAdviserScreen, "OpenLaborAdviserScreen"},
    {ActionId::OpenEconomicAdviserScreen, "OpenEconomicAdviserScreen"},
    {ActionId::OpenColonyAdviserScreen, "OpenColonyAdviserScreen"},
    {ActionId::OpenNavalAdviserScreen, "OpenNavalAdviserScreen"},
    {ActionId::OpenForeignAffairsScreen, "OpenForeignAffairsScreen"},
    {ActionId::OpenIndianAdviserScreen, "OpenIndianAdviserScreen"},
    {ActionId::OpenScoreScreen, "OpenScoreScreen"},
    {ActionId::OpenTradeSelectDialog, "OpenTradeSelectDialog"},
    {ActionId::OpenTradeDeleteDialog, "OpenTradeDeleteDialog"},
    {ActionId::CheatRevealMap, "CheatRevealMap"},
    {ActionId::CheatCreateUnit, "CheatCreateUnit"},
    {ActionId::CheatDebugInfoFlags, "CheatDebugInfoFlags"},
    {ActionId::CheatSetHumanPlayer, "CheatSetHumanPlayer"},
    {ActionId::CheatKillIndians, "CheatKillIndians"},
    {ActionId::CheatAdvanceRevolutionStatus, "CheatAdvanceRevolutionStatus"},
    {ActionId::CheatSoundTest, "CheatSoundTest"},
    {ActionId::CheatMemoryCheck, "CheatMemoryCheck"},
    {ActionId::CheatShowStrategy, "CheatShowStrategy"},
    {ActionId::CheatShowColonySites, "CheatShowColonySites"},
    {ActionId::CheatTestRoutine, "CheatTestRoutine"},
    {ActionId::OpenCargoPediaScreen, "OpenCargoPediaScreen"},
    {ActionId::OpenUnitPediaScreen, "OpenUnitPediaScreen"},
    {ActionId::OpenTerrainPediaScreen, "OpenTerrainPediaScreen"},
    {ActionId::OpenSkillPediaScreen, "OpenSkillPediaScreen"},
    {ActionId::OpenBuildingPediaScreen, "OpenBuildingPediaScreen"},
    {ActionId::OpenFatherPediaScreen, "OpenFatherPediaScreen"},
    {ActionId::OpenMiscPediaScreen, "OpenMiscPediaScreen"},
    {ActionId::OpenCompletePediaScreen, "OpenCompletePediaScreen"},
    {ActionId::EndTurn, "EndTurn"},
}};

bool equalsIgnoreCaseAscii(std::string_view lhs, std::string_view rhs) {
    if (lhs.size() != rhs.size()) {
        return false;
    }
    for (size_t i = 0; i < lhs.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(lhs[i])) !=
            std::tolower(static_cast<unsigned char>(rhs[i]))) {
            return false;
        }
    }
    return true;
}

} // namespace

std::optional<ActionId> actionIdFromName(std::string_view name) {
    for (const auto& [id, label] : kActionNameTable) {
        if (equalsIgnoreCaseAscii(name, label)) {
            return id;
        }
    }
    return std::nullopt;
}

std::string_view actionIdName(ActionId id) {
    for (const auto& [entryId, label] : kActionNameTable) {
        if (entryId == id) {
            return label;
        }
    }
    return "None";
}

} // namespace Viceroy
