#include "game/CongressSystem.h"
#include "game/FogOfWarSystem.h"
#include "game/NativeSystem.h"
#include "models/Colony.h"
#include <algorithm>

namespace Viceroy {

int CongressSystem::getFatherCategory(Colonize::FoundingFatherId fatherId) {
    return static_cast<int>(fatherId) / 5;
}

int CongressSystem::calculateBellsRequired(const GameState& state, Colonize::Nation nation) {
    const int n = static_cast<int>(nation);
    if (n < 0 || n >= Colonize::NUM_NATIONS) {
        return 9999;
    }

    const int diff = static_cast<int>(state.getDifficulty());
    if (state.isRevolution()) {
        return diff * 1500 + 2000;
    }
    const bool isHuman = (state.getHumanPlayerIndex() == n);

    // Human: S = (D + 3) * 16
    // AI:    S = (14 - D) * 8
    int scale = isHuman ? ((diff + 3) * 16) : ((14 - diff) * 8);

    const int year = state.getYear();
    if (year >= 1600) scale += (scale / 2);
    if (year >= 1650) scale += (scale / 2);
    if (year >= 1700) scale += (scale / 2);
    if (year >= 1750) scale += (scale / 2);

    int count = state.getFoundingFatherCount(nation);
    int required = (count + 1) * scale + 1;
    if (count == 0) {
        required /= 2; // Very first Founding Father is half-price!
    }
    return required;
}

std::vector<Colonize::FoundingFatherId> CongressSystem::getEligibleCandidates(
    const GameState& state,
    Colonize::Nation /*nation*/,
    const Colonize::GameData& gameData
) {
    std::vector<Colonize::FoundingFatherId> candidates;
    const int year = state.getYear();
    const auto& fathers = gameData.getFoundingFathers();

    // Iterate through the 5 categories (Trade, Exploration, Military, Political, Religious)
    for (int cat = 0; cat < 5; ++cat) {
        std::vector<int> availableInCat;
        for (int i = 0; i < 5; ++i) {
            int fid = cat * 5 + i;
            if (state.getFoundingFatherOwner(fid) == -1) {
                availableInCat.push_back(fid);
            }
        }

        if (!availableInCat.empty()) {
            int bestFid = availableInCat[0];
            int maxWeight = -1;
            for (int fid : availableInCat) {
                int w = 1;
                if (fid < static_cast<int>(fathers.size())) {
                    if (year < 1600) {
                        w = fathers[fid].weight1500;
                    } else if (year < 1700) {
                        w = fathers[fid].weight1600;
                    } else {
                        w = fathers[fid].weight1700;
                    }
                }
                if (w > maxWeight) {
                    maxWeight = w;
                    bestFid = fid;
                }
            }
            candidates.push_back(static_cast<Colonize::FoundingFatherId>(bestFid));
        }
    }

    return candidates;
}

void CongressSystem::nominateCandidate(
    GameState& state,
    Colonize::Nation nation,
    Colonize::FoundingFatherId fatherId
) {
    const int n = static_cast<int>(nation);
    if (n >= 0 && n < Colonize::NUM_NATIONS) {
        state.getNation(n).nextFoundingFather = static_cast<int16_t>(fatherId);
    }
}

void CongressSystem::electFather(
    GameState& state,
    Colonize::Nation nation,
    Colonize::FoundingFatherId fatherId,
    const Colonize::GameData& /*gameData*/
) {
    const int n = static_cast<int>(nation);
    if (n < 0 || n >= Colonize::NUM_NATIONS) return;

    state.setFoundingFatherOwner(fatherId, static_cast<int8_t>(n));
    state.setFoundingFatherCount(nation, state.getFoundingFatherCount(nation) + 1);
    state.setLibertyBellsTotal(nation, 0);
    if (n == state.getHumanPlayerIndex()) {
        state.setLastKingBuyBells(0);
    }
    state.getNation(n).nextFoundingFather = -1;
    for (int o = 0; o < Colonize::NUM_NATIONS; ++o) {
        if (o != n && state.getNation(o).nextFoundingFather == static_cast<int16_t>(fatherId)) {
            state.getNation(o).nextFoundingFather = -1;
        }
    }

    // Apply immediate one-time historical traits
    switch (fatherId) {
        case Colonize::FoundingFatherId::JohnPaulJones: {
            // Free Frigate
            Colonize::UnitData frigate{};
            frigate.owner = static_cast<uint8_t>(nation);
            frigate.type = static_cast<uint8_t>(Colonize::UnitType::Frigate);
            frigate.moves = 0;
            frigate.order = 0;

            bool placed = false;
            for (const auto& col : state.getColonies()) {
                if (col.nation == static_cast<uint8_t>(nation) && Colony::isCoastal(col, state)) {
                    frigate.x = col.x;
                    frigate.y = col.y;
                    placed = true;
                    break;
                }
            }
            if (!placed) {
                frigate.setEuropeTransitState(Colonize::EuropeTransitState::InEurope, static_cast<uint8_t>(nation));
            }
            state.addUnit(frigate);
            break;
        }
        case Colonize::FoundingFatherId::Pocahontas: {
            NativeSystem::applyPocahontas(state, n);
            break;
        }
        case Colonize::FoundingFatherId::WilliamBrewster: {
            for (int slot = 0; slot < 3; ++slot) {
                uint8_t rec = state.getRecruit(nation, slot);
                if (rec == static_cast<uint8_t>(Colonize::Profession::PettyCriminal) ||
                    rec == static_cast<uint8_t>(Colonize::Profession::IndenturedServant)) {
                    state.setRecruit(nation, slot, static_cast<uint8_t>(Colonize::Profession::FreeColonist));
                }
            }
            break;
        }
        case Colonize::FoundingFatherId::BartolomeDeLasCasas: {
            // Converts all Indian converts currently living in colonies into Free Colonists
            for (auto& col : state.getColonies()) {
                if (col.nation == static_cast<uint8_t>(nation)) {
                    for (int i = 0; i < col.population; ++i) {
                        if (col.profession[i] == static_cast<uint8_t>(Colonize::Profession::IndianConvert)) {
                            col.profession[i] = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
                        }
                    }
                }
            }
            break;
        }
        case Colonize::FoundingFatherId::JakobFugger: {
            // Erases memory of all boycotted goods
            state.getNation(n).boycottBitmap = 0;
            break;
        }
        case Colonize::FoundingFatherId::FranciscoCoronado: {
            // Reveal all colonies and surrounding tiles
            for (const auto& col : state.getColonies()) {
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        int tx = col.x + dx;
                        int ty = col.y + dy;
                        if (tx >= 0 && tx < state.getMapWidth() && ty >= 0 && ty < state.getMapHeight()) {
                            FogOfWarSystem::revealTile(state, n, tx, ty);
                        }
                    }
                }
            }
            break;
        }
        default:
            break;
    }
}

bool CongressSystem::isElectionThresholdReached(const GameState& state, Colonize::Nation nation) {
    const int n = static_cast<int>(nation);
    if (n < 0 || n >= Colonize::NUM_NATIONS) return false;
    if (state.getNation(n).nextFoundingFather < 0) return false;
    return state.getLibertyBellsTotal(nation) >= calculateBellsRequired(state, nation);
}

bool CongressSystem::isNominationNeeded(const GameState& state, Colonize::Nation nation) {
    const int n = static_cast<int>(nation);
    if (n < 0 || n >= Colonize::NUM_NATIONS) return false;
    if (state.getNation(n).nextFoundingFather >= 0) return false;

    // Initial nomination requires at least one bell produced (or having a colony)
    if (state.getFoundingFatherCount(nation) == 0 &&
        state.getLibertyBellsTotal(nation) == 0 &&
        state.getLibertyBellsLastTurn(nation) == 0) {
        return false;
    }
    return true;
}

} // namespace Viceroy

