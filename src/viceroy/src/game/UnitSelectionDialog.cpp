#include "game/UnitSelectionDialog.h"
#include "game/MovementSystem.h"
#include "game/UnitActionSystem.h"
#include "widgets/Dialog.h"
#include <algorithm>
#include <unordered_set>

namespace Viceroy {

namespace {

std::string singularizeTitle(std::string title) {
    if (title.size() >= 3 && title.compare(title.size() - 3, 3, "men") == 0) {
        title[title.size() - 2] = 'a';
    } else if (title.size() >= 3 && title.compare(title.size() - 3, 3, "ies") == 0) {
        title.replace(title.size() - 3, 3, "y");
    } else if (!title.empty() && title.back() == 's') {
        title.pop_back();
    }
    return title;
}

} // namespace

std::string formatTileUnitName(const Colonize::UnitData& unit, const Colonize::GameData* gameData) {
    std::string country;
    if (unit.owner < 4) {
        if (gameData && unit.owner < gameData->getCountries().size()) {
            country = gameData->getCountries()[unit.owner].nationality;
        } else {
            static const char* kEuropeanNations[] = {"English", "French", "Spanish", "Dutch"};
            country = kEuropeanNations[unit.owner];
        }
    } else {
        const int tribeIdx = unit.owner - 4;
        if (gameData && tribeIdx >= 0 && tribeIdx < static_cast<int>(gameData->getTribes().size())) {
            country = gameData->getTribes()[tribeIdx].singularName;
        } else {
            static const char* kIndianTribes[] = {"Inca", "Aztec", "Arawak", "Iroquois", "Cherokee", "Apache", "Sioux", "Tupi"};
            country = (tribeIdx >= 0 && tribeIdx < 8) ? kIndianTribes[tribeIdx] : "Indian";
        }
    }

    std::string unitType;
    if (gameData && unit.type < gameData->getUnits().size()) {
        const std::string& rawName = gameData->getUnits()[unit.type].name;
        unitType = (unit.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon))
            ? rawName
            : singularizeTitle(rawName);
    } else if (unit.type == 4) { // Dragoons
        unitType = "Dragoons";
    } else if (unit.type == 1) { // Soldier
        unitType = "Soldier";
    } else {
        static const char* kFallbackUnitTypes[] = {
            "Colonist", "Soldier", "Pioneer", "Missionary", "Dragoons", "Scout",
            "Regular", "Cont. Cav.", "Cavalry", "Cont. Army", "Treasure", "Artillery",
            "Wagon Train", "Caravel", "Merchantman", "Galleon", "Privateer", "Frigate",
            "Man-O-War", "Brave", "Armed Brave", "Mtd. Brave", "Mtd. Warrior"
        };
        unitType = (unit.type < 23) ? kFallbackUnitTypes[unit.type] : "Unit";
    }

    std::string result = country.empty() ? unitType : (country + " " + unitType);

    // Append ({Colonist profession}) for colonist-based units (types 0..5)
    if (unit.type <= 5) {
        std::string profName;
        if (gameData && unit.profession < gameData->getProfessions().size()) {
            profName = gameData->getProfessions()[unit.profession].name;
        } else {
            static const char* kFallbackJobNames[] = {
                "Farmer", "Sugar Planter", "Tobacco Planter", "Cotton Planter",
                "Fur Trapper", "Lumberjack", "Ore Miner", "Silver Miner",
                "Fisherman", "Distiller", "Tobacconist", "Weaver",
                "Fur Trader", "Carpenter", "Blacksmith", "Gunsmith",
                "Preacher", "Statesman", "Teacher", "Colonist",
                "Pioneer", "Soldier", "Scout", "Dragoon",
                "Missionary", "Ind. Servant", "Criminal", "Convert"
            };
            profName = (unit.profession < 28) ? kFallbackJobNames[unit.profession] : "Colonist";
        }
        if (!profName.empty()) {
            result += " (" + profName + ")";
        }
    }

    return result;
}

std::vector<int> getPlayerUnitsAtTile(const GameState& gameState, int humanNation, int tileX, int tileY) {
    std::vector<int> result;
    if (humanNation < 0) return result;

    const auto& units = gameState.getUnits();
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        const auto& u = units[i];
        if (u.type != 0xFF && u.owner == static_cast<uint8_t>(humanNation) &&
            u.x == tileX && u.y == tileY) {
            result.push_back(i);
        }
    }
    return result;
}

std::vector<int> sortUnitsForTileSelection(const GameState& gameState, const Colonize::GameData* gameData, const std::vector<int>& unitIndices) {
    std::vector<int> sorted;
    sorted.reserve(unitIndices.size());
    std::unordered_set<int> added;

    auto hasActiveOrder = [](const Colonize::UnitData* u) {
        return u != nullptr && u->order != UnitActionSystem::kOrderNone;
    };
    auto isNaval = [&](const Colonize::UnitData* u) {
        if (gameData) {
            return MovementSystem::isNavalUnit(*gameData, u->type);
        }
        return (u->type >= 13 && u->type <= 18);
    };
    auto getContained = [&](int idx) {
        if (gameData) {
            return MovementSystem::getContainedUnits(gameState, *gameData, idx);
        }
        return MovementSystem::getContainedUnits(gameState, idx);
    };

    auto appendPhase = [&](bool orderedPhase) {
        // 1. Carrier ships matching orderedPhase, followed immediately by their carried units
        // (with unordered passengers placed before passengers that have active orders)
        for (int idx : unitIndices) {
            const auto* u = gameState.getUnit(idx);
            if (!u || u->type == 0xFF || !isNaval(u) || hasActiveOrder(u) != orderedPhase) {
                continue;
            }
            if (added.insert(idx).second) {
                sorted.push_back(idx);
            }
            std::vector<int> contained = getContained(idx);
            std::stable_partition(contained.begin(), contained.end(), [&](int cIdx) {
                return !hasActiveOrder(gameState.getUnit(cIdx));
            });
            for (int cIdx : contained) {
                if (added.insert(cIdx).second) {
                    sorted.push_back(cIdx);
                }
            }
        }

        // 2. Remaining units at the tile matching orderedPhase
        for (int idx : unitIndices) {
            if (added.count(idx)) {
                continue;
            }
            const auto* u = gameState.getUnit(idx);
            if (!u || u->type == 0xFF || hasActiveOrder(u) != orderedPhase) {
                continue;
            }
            if (added.insert(idx).second) {
                sorted.push_back(idx);
            }
        }
    };

    appendPhase(false);
    appendPhase(true);

    // Defensive fallback in case any remaining entry was unhandled
    for (int idx : unitIndices) {
        if (added.insert(idx).second) {
            sorted.push_back(idx);
        }
    }

    return sorted;
}

std::unique_ptr<Dialog> createTileUnitSelectionDialog(
    DialogManager& dialogManager,
    const GameState& gameState,
    const Colonize::GameData* gameData,
    const std::vector<int>& unitIndices,
    int activeUnitIndex,
    const Colonize::Font* font
) {
    if (unitIndices.empty()) {
        return nullptr;
    }

    const auto sortedIndices = sortUnitsForTileSelection(gameState, gameData, unitIndices);

    DialogSpec spec;
    spec.name = "SELECT_UNIT";
    spec.smallFont = false;

    int maxTextW = 160;
    std::optional<int> defaultOpt;

    for (size_t i = 0; i < sortedIndices.size(); ++i) {
        int uIdx = sortedIndices[i];
        const auto* u = gameState.getUnit(uIdx);
        if (!u || u->type == 0xFF) continue;

        DialogSpec::Option opt;
        opt.text = formatTileUnitName(*u, gameData);
        opt.unitIcon = *u;
        opt.isActiveUnit = (uIdx == activeUnitIndex);
        opt.unitIndex = uIdx;
        opt.enabled = true;

        if (uIdx == activeUnitIndex) {
            defaultOpt = static_cast<int>(i) + 1; // 1-indexed
        }

        if (font) {
            int w = 0;
            for (char c : opt.text) {
                int cw = font->getCharWidth(c);
                w += (cw > 0 ? cw : (c == ' ' ? 4 : 6));
            }
            if (w > maxTextW) {
                maxTextW = w;
            }
        } else {
            int approxW = static_cast<int>(opt.text.size()) * 6;
            if (approxW > maxTextW) {
                maxTextW = approxW;
            }
        }

        spec.options.push_back(std::move(opt));
    }

    spec.defaultOption = defaultOpt.value_or(1);
    // Tile icon (16) + icon margin (4) + left/right dialog margins (36)
    spec.width = std::max(190, maxTextW + 36);

    return dialogManager.createDialog(spec);
}

} // namespace Viceroy
