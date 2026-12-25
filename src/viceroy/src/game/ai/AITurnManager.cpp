#include "AITurnManager.h"
#include "ClassicColonyGovernor.h"
#include "ClassicDiplomacyStrategy.h"
#include "ClassicEuropeLogistics.h"
#include "ClassicEuropeanController.h"
#include "ClassicNativeController.h"
#include "ClassicSiteEvaluator.h"
#include "ClassicUnitTactics.h"
#include "../FogOfWarSystem.h"
#include "../GameState.h"
#include "../MovementSystem.h"
#include "../NativeSystem.h"
#include "../UnitActionSystem.h"
#include <algorithm>
#include <cmath>

namespace Viceroy::AI {

namespace {

bool hasTribePresence(const GameState& state, int tribeId) {
    for (const auto& v : state.getTribes()) {
        if (static_cast<int>(NativeSystem::getNormalizedNation(v.nation)) == tribeId) {
            return true;
        }
    }
    for (const auto& u : state.getUnits()) {
        if (u.type != 0xFF && u.owner == static_cast<uint8_t>(4 + tribeId)) {
            return true;
        }
    }
    return false;
}

bool isHumanObserverUnit(const GameState& state, const Colonize::UnitData& u, int humanNation) {
    if (u.type == 0xFF || u.isInEuropeOrTransit()) {
        return false;
    }
    return static_cast<int>(u.owner) == humanNation && !UnitActionSystem::isREFUnit(state, u);
}

bool isWithinDistanceOfEitherTile(
    int px, int py, int fromX, int fromY, int toX, int toY, int maxDist
) {
    const int dFrom = std::max(std::abs(px - fromX), std::abs(py - fromY));
    if (dFrom <= maxDist) {
        return true;
    }
    const int dTo = std::max(std::abs(px - toX), std::abs(py - toY));
    return dTo <= maxDist;
}

} // namespace

AITurnManager::AITurnManager()
    : registry_(AIPersonalityRegistry::createDefault()),
      rng_(std::make_unique<StdRandomSource>()),
      siteEvaluator_(std::make_unique<ClassicSiteEvaluator>()),
      colonyGovernor_(std::make_unique<ClassicColonyGovernor>()),
      europeLogistics_(std::make_unique<ClassicEuropeLogistics>()),
      unitTactics_(std::make_unique<ClassicUnitTactics>(*siteEvaluator_)),
      diplomacyStrategy_(std::make_unique<ClassicDiplomacyStrategy>()) {
    auto nativeCtrl = std::make_unique<ClassicNativeController>();
    nativeDiplomacyPtr_ = nativeCtrl.get();
    nativeController_ = std::move(nativeCtrl);
    rewireEuropeanController();
}

AITurnManager::~AITurnManager() = default;

void AITurnManager::initializeDefaults(const GameState& state, const Colonize::GameData& gameData) {
    blackboard_.resetForNewGame();
    blackboard_.rebuildContinentCache(state);

    const auto diff = state.getDifficulty();
    for (int n = 0; n < 4; ++n) {
        europeanPersonalities_[n] = registry_.createEuropean("classic", n, gameData, diff);
        auto& natAI = blackboard_.nations[n];
        const auto& natData = state.getNation(n);
        natAI.europeMusketsReserve = natData.aiEuropeMusketsReserve;
        natAI.europeHorsesReserve = natData.aiEuropeHorsesReserve;
        natAI.spanishSuccessionHandled = (state.getHeader().kingRefNation >= 0);
        for (int other = 0; other < Colonize::NUM_NATIONS; ++other) {
            natAI.diplomacyWith[other].peaceLockTurns = natData.treatyCooldown[other];
            const bool metFlag =
                (natData.euroRelation[other] & Colonize::kEuroRelMet) != 0 ||
                (state.getNation(other).euroRelation[n] & Colonize::kEuroRelMet) != 0;
            natAI.diplomacyWith[other].firstContactDone = (n != other) && metFlag;
        }
    }
    for (int t = 0; t < 8; ++t) {
        nativePersonalities_[t] = registry_.createNative("classic_native", t, gameData, diff);
        auto& tribeAI = blackboard_.tribes[t];
        if (const auto* rel = state.getIndianRelations(t)) {
            tribeAI.horsePool = std::max(0, static_cast<int>(rel->horsePool));
            tribeAI.joinedTories = (rel->aiFlags & Colonize::kIndianAiFlagJoinedTories) != 0;
            tribeAI.extinctNotified = (rel->aiFlags & Colonize::kIndianAiFlagExtinct) != 0;
            const int human = state.getHumanPlayerIndex();
            if (human >= 0 && human < 4 && (rel->aiFlags & Colonize::kIndianAiFlagGrudge) != 0) {
                tribeAI.hasGrudge[human] = true;
            }
        }
        for (const auto& v : state.getTribes()) {
            if (v.population > 0 && static_cast<int>(NativeSystem::getNormalizedNation(v.nation)) == t) {
                for (int n = 0; n < 4; ++n) {
                    tribeAI.alarmTowardNation[n] = std::max(
                        tribeAI.alarmTowardNation[n], static_cast<int>(v.getAlarm(n)));
                }
            }
        }
    }
    defaultsInitialized_ = true;
}

void AITurnManager::ensureInitialized(const GameState& state, const Colonize::GameData& gameData) {
    if (!defaultsInitialized_) {
        initializeDefaults(state, gameData);
    }
}

void AITurnManager::rewireEuropeanController() {
    if (!europeanController_) {
        europeanController_ = std::make_unique<ClassicEuropeanController>(
            *colonyGovernor_,
            *europeLogistics_,
            *unitTactics_,
            *diplomacyStrategy_
        );
        return;
    }
    if (auto* classic = dynamic_cast<ClassicEuropeanController*>(europeanController_.get())) {
        classic->setGovernor(*colonyGovernor_);
        classic->setLogistics(*europeLogistics_);
        classic->setTactics(*unitTactics_);
        classic->setDiplomacy(*diplomacyStrategy_);
    }
}

void AITurnManager::setEuropeanPersonality(int nation, std::shared_ptr<IEuropeanPersonality> personality) {
    if (nation >= 0 && nation < 4 && personality) {
        europeanPersonalities_[nation] = std::move(personality);
    }
}

bool AITurnManager::setEuropeanPersonalityById(
    int nation,
    const std::string& id,
    const Colonize::GameData& gameData,
    Colonize::Difficulty difficulty
) {
    if (nation < 0 || nation >= 4 || !registry_.hasEuropean(id)) {
        return false;
    }
    europeanPersonalities_[nation] = registry_.createEuropean(id, nation, gameData, difficulty);
    return true;
}

std::shared_ptr<IEuropeanPersonality> AITurnManager::getEuropeanPersonality(int nation) const {
    if (nation >= 0 && nation < 4) {
        return europeanPersonalities_[nation];
    }
    return nullptr;
}

void AITurnManager::setNativePersonality(int tribe, std::shared_ptr<INativePersonality> personality) {
    if (tribe >= 0 && tribe < 8 && personality) {
        nativePersonalities_[tribe] = std::move(personality);
    }
}

bool AITurnManager::setNativePersonalityById(
    int tribe,
    const std::string& id,
    const Colonize::GameData& gameData,
    Colonize::Difficulty difficulty
) {
    if (tribe < 0 || tribe >= 8 || !registry_.hasNative(id)) {
        return false;
    }
    nativePersonalities_[tribe] = registry_.createNative(id, tribe, gameData, difficulty);
    return true;
}

std::shared_ptr<INativePersonality> AITurnManager::getNativePersonality(int tribe) const {
    if (tribe >= 0 && tribe < 8) {
        return nativePersonalities_[tribe];
    }
    return nullptr;
}

void AITurnManager::setSiteEvaluator(std::unique_ptr<ISiteEvaluator> evaluator) {
    if (!evaluator) return;
    siteEvaluator_ = std::move(evaluator);
    if (auto* classic = dynamic_cast<ClassicUnitTactics*>(unitTactics_.get())) {
        classic->setSiteEvaluator(*siteEvaluator_);
    } else {
        unitTactics_ = std::make_unique<ClassicUnitTactics>(*siteEvaluator_);
        rewireEuropeanController();
    }
}

void AITurnManager::setColonyGovernor(std::unique_ptr<IColonyGovernor> governor) {
    if (!governor) return;
    colonyGovernor_ = std::move(governor);
    rewireEuropeanController();
}

void AITurnManager::setEuropeLogistics(std::unique_ptr<IEuropeLogisticsStrategy> logistics) {
    if (!logistics) return;
    europeLogistics_ = std::move(logistics);
    rewireEuropeanController();
}

void AITurnManager::setUnitTactics(std::unique_ptr<IUnitTacticsStrategy> tactics) {
    if (!tactics) return;
    unitTactics_ = std::move(tactics);
    rewireEuropeanController();
}

void AITurnManager::setDiplomacyStrategy(std::unique_ptr<IEuropeanDiplomacyStrategy> diplomacy) {
    if (!diplomacy) return;
    diplomacyStrategy_ = std::move(diplomacy);
    rewireEuropeanController();
}

void AITurnManager::setNativeController(std::unique_ptr<INativeTribeController> nativeController) {
    if (!nativeController) return;
    if (auto* dip = dynamic_cast<INativeDiplomacyStrategy*>(nativeController.get())) {
        nativeDiplomacyPtr_ = dip;
        ownedNativeDiplomacy_.reset();
    } else {
        if (!ownedNativeDiplomacy_) {
            ownedNativeDiplomacy_ = std::make_unique<ClassicNativeController>();
        }
        nativeDiplomacyPtr_ = ownedNativeDiplomacy_.get();
    }
    nativeController_ = std::move(nativeController);
}

void AITurnManager::setNativeDiplomacy(std::unique_ptr<INativeDiplomacyStrategy> nativeDiplomacy) {
    if (!nativeDiplomacy) return;
    ownedNativeDiplomacy_ = std::move(nativeDiplomacy);
    nativeDiplomacyPtr_ = ownedNativeDiplomacy_.get();
}

void AITurnManager::setEuropeanController(std::unique_ptr<IEuropeanNationController> europeanController) {
    if (!europeanController) return;
    europeanController_ = std::move(europeanController);
}

void AITurnManager::setRandomSource(std::unique_ptr<IAIRandomSource> rng) {
    if (rng) {
        rng_ = std::move(rng);
    }
}

bool AITurnManager::isForeignMoveVisibleToPlayer(
    const GameState& state,
    uint8_t movingOwner,
    int fromX, int fromY,
    int toX, int toY,
    bool isCombat,
    bool cheatReveal
) {
    const int humanNation = state.getHumanPlayerIndex();
    if (humanNation < 0 || humanNation >= Colonize::NUM_NATIONS) {
        return false;
    }

    // MS-DOS VICEROY.EXE (0x03f15a..0x03f2aa, 0x007156, 0x006ec0):
    // Layer 3 permanent map exploration alone does NOT make distant AI moves visible.
    // A move is observed when Cheat -> Reveal Map is active, or when either endpoint
    // is within Chebyshev distance <= 1 of a human colony or on-map non-REF human unit.
    // When GameState::getForeignMoveSightRadius() > 1, explored tiles up to that configured
    // Chebyshev radius around human colonies/units are also observed (never piercing
    // unexplored Fog of War beyond distance 1).
    bool isObserved = cheatReveal || (state.getHeader().cheatMapRevealed != 0);
    if (!isObserved) {
        const int configuredRadius = state.getForeignMoveSightRadius();
        int effectiveRadius = 1;
        if (configuredRadius > 1 &&
            (FogOfWarSystem::isTileVisible(state, humanNation, fromX, fromY) ||
             FogOfWarSystem::isTileVisible(state, humanNation, toX, toY))) {
            effectiveRadius = configuredRadius;
        }
        for (const auto& col : state.getColonies()) {
            if (static_cast<int>(col.nation) == humanNation &&
                isWithinDistanceOfEitherTile(col.x, col.y, fromX, fromY, toX, toY, effectiveRadius)) {
                isObserved = true;
                break;
            }
        }
        if (!isObserved) {
            for (const auto& u : state.getUnits()) {
                if (isHumanObserverUnit(state, u, humanNation) &&
                    isWithinDistanceOfEitherTile(u.x, u.y, fromX, fromY, toX, toY, effectiveRadius)) {
                    isObserved = true;
                    break;
                }
            }
        }
    }

    if (!isObserved) {
        return false;
    }
    if (isCombat) {
        return true;
    }
    if (movingOwner >= Colonize::NUM_NATIONS) {
        return state.isShowIndianMovesEnabled();
    }
    return state.isShowForeignMovesEnabled();
}

AITurnReport AITurnManager::executeAITurn(
    GameState& state,
    const Colonize::GameData& gameData,
    IAIEventSink* sink,
    bool cheatMapRevealed
) {
    ensureInitialized(state, gameData);

    NullAIEventSink nullSink;
    IAIEventSink& activeSink = sink ? *sink : nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());

    AIContext ctx{state, gameData, blackboard_, *rng_, activeSink, report, cheatMapRevealed};

    // 1. MS-DOS Turn Order: Native American Tribes (0..7) act FIRST
    for (int t = 0; t < 8; ++t) {
        const auto* rel = state.getIndianRelations(t);
        const bool hadPriorCapital =
            rel && (rel->capitalX != 0 || rel->capitalY != 0) &&
            !blackboard_.tribes[t].extinctNotified;
        if (hasTribePresence(state, t) || hadPriorCapital) {
            ++report.nativeTribesProcessed;
            nativeController_->executeNativeTurn(ctx, t, *nativePersonalities_[t]);
        }
    }

    // 2. European AI Powers (0..3: England -> France -> Spain -> Netherlands)
    for (int n = 0; n < 4; ++n) {
        if (state.getPlayerControl(n) == Colonize::PlayerControl::AI) {
            ++report.activeNationsProcessed;
            europeanController_->executeNationTurn(ctx, n, *europeanPersonalities_[n]);
        }
    }

    // 3. Royal Expeditionary Force invasion AI during War of Independence
    if (state.isRevolution()) {
        unitTactics_->executeREFInvasion(ctx);
    }

    // 4. Macro-level European crown wars, AI-vs-AI treaties, Spanish Succession & rival independence
    diplomacyStrategy_->evaluateMacroEvents(ctx);

    state.markDosStatsDirty(true);
    return report;
}

AITurnReport AITurnManager::executeNativeTribeTurn(
    GameState& state,
    const Colonize::GameData& gameData,
    int tribeId,
    IAIEventSink* sink,
    bool cheatMapRevealed
) {
    ensureInitialized(state, gameData);

    NullAIEventSink nullSink;
    IAIEventSink& activeSink = sink ? *sink : nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());

    if (tribeId >= 0 && tribeId < 8) {
        const auto* rel = state.getIndianRelations(tribeId);
        const bool hadPriorCapital =
            rel && (rel->capitalX != 0 || rel->capitalY != 0) &&
            !blackboard_.tribes[tribeId].extinctNotified;
        if (hasTribePresence(state, tribeId) || hadPriorCapital) {
            AIContext ctx{state, gameData, blackboard_, *rng_, activeSink, report, cheatMapRevealed};
            ++report.nativeTribesProcessed;
            nativeController_->executeNativeTurn(ctx, tribeId, *nativePersonalities_[tribeId]);
            state.markDosStatsDirty(true);
        }
    }
    return report;
}

AITurnReport AITurnManager::executeEuropeanNationTurn(
    GameState& state,
    const Colonize::GameData& gameData,
    int nation,
    IAIEventSink* sink,
    bool cheatMapRevealed
) {
    ensureInitialized(state, gameData);

    NullAIEventSink nullSink;
    IAIEventSink& activeSink = sink ? *sink : nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());

    if (nation >= 0 && nation < 4 &&
        state.getPlayerControl(nation) == Colonize::PlayerControl::AI) {
        AIContext ctx{state, gameData, blackboard_, *rng_, activeSink, report, cheatMapRevealed};
        ++report.activeNationsProcessed;
        europeanController_->executeNationTurn(ctx, nation, *europeanPersonalities_[nation]);
        state.markDosStatsDirty(true);
    }
    return report;
}

AITurnReport AITurnManager::executeREFTurn(
    GameState& state,
    const Colonize::GameData& gameData,
    IAIEventSink* sink,
    bool cheatMapRevealed
) {
    ensureInitialized(state, gameData);

    NullAIEventSink nullSink;
    IAIEventSink& activeSink = sink ? *sink : nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());

    if (state.isRevolution()) {
        AIContext ctx{state, gameData, blackboard_, *rng_, activeSink, report, cheatMapRevealed};
        unitTactics_->executeREFInvasion(ctx);
        state.markDosStatsDirty(true);
    }
    return report;
}

AITurnReport AITurnManager::executeMacroEvents(
    GameState& state,
    const Colonize::GameData& gameData,
    IAIEventSink* sink,
    bool cheatMapRevealed
) {
    ensureInitialized(state, gameData);

    NullAIEventSink nullSink;
    IAIEventSink& activeSink = sink ? *sink : nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());

    AIContext ctx{state, gameData, blackboard_, *rng_, activeSink, report, cheatMapRevealed};
    diplomacyStrategy_->evaluateMacroEvents(ctx);
    state.markDosStatsDirty(true);
    return report;
}

AITurnReport AITurnManager::openEuropeanAudience(
    GameState& state,
    const Colonize::GameData& gameData,
    int aiNation,
    int humanNation,
    IAIEventSink* sink
) {
    ensureInitialized(state, gameData);
    NullAIEventSink nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());
    AIContext ctx{state, gameData, blackboard_, *rng_, sink ? *sink : nullSink, report};
    if (aiNation >= 0 && aiNation < Colonize::NUM_NATIONS) {
        diplomacyStrategy_->initiateEuropeanAudience(ctx, aiNation, humanNation, *europeanPersonalities_[aiNation]);
        state.markDosStatsDirty(true);
    }
    return report;
}

AITurnReport AITurnManager::handleEuropeanLandEncounter(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    IAIEventSink* sink
) {
    ensureInitialized(state, gameData);
    NullAIEventSink nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());

    const auto* unit = state.getUnit(unitIndex);
    if (!unit || unit->type == 0xFF || unit->isInEuropeOrTransit() ||
        unit->owner >= Colonize::NUM_NATIONS) {
        return report;
    }

    const int humanNation = static_cast<int>(unit->owner);
    if (state.getPlayerControl(humanNation) != Colonize::PlayerControl::Human) {
        return report;
    }

    // MS-DOS OVL15:0x317e: only non-naval units standing on land trigger European contact
    if (MovementSystem::isNavalUnit(gameData, unit->type) ||
        MovementSystem::isWaterTile(state, unit->x, unit->y)) {
        return report;
    }

    AIContext ctx{state, gameData, blackboard_, *rng_, sink ? *sink : nullSink, report};
    bool triggered = false;
    for (int aiNation = 0; aiNation < Colonize::NUM_NATIONS; ++aiNation) {
        if (aiNation == humanNation) continue;
        if (state.getPlayerControl(aiNation) != Colonize::PlayerControl::AI) continue;
        if (!europeanPersonalities_[aiNation]) continue;
        if (diplomacyStrategy_->checkFirstContact(
                ctx, aiNation, humanNation, *europeanPersonalities_[aiNation])) {
            triggered = true;
        }
    }
    if (triggered) {
        state.markDosStatsDirty(true);
    }
    return report;
}

AITurnReport AITurnManager::handleScoutColonyEntry(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int colonyIndex,
    IAIEventSink* sink
) {
    ensureInitialized(state, gameData);
    NullAIEventSink nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());
    AIContext ctx{state, gameData, blackboard_, *rng_, sink ? *sink : nullSink, report};
    diplomacyStrategy_->resolveScoutColonyEntry(ctx, unitIndex, colonyIndex);
    state.markDosStatsDirty(true);
    return report;
}

AITurnReport AITurnManager::handleMerchantColonyEntry(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int colonyIndex,
    IAIEventSink* sink
) {
    ensureInitialized(state, gameData);
    NullAIEventSink nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());
    AIContext ctx{state, gameData, blackboard_, *rng_, sink ? *sink : nullSink, report};
    diplomacyStrategy_->resolveMerchantColonyEntry(ctx, unitIndex, colonyIndex);
    state.markDosStatsDirty(true);
    return report;
}

AITurnReport AITurnManager::handleChiefAudience(
    GameState& state,
    const Colonize::GameData& gameData,
    int unitIndex,
    int villageIndex,
    IAIEventSink* sink
) {
    ensureInitialized(state, gameData);
    NullAIEventSink nullSink;
    AITurnReport report;
    report.turnNumber = static_cast<int>(state.getTurn());
    if (villageIndex < 0 || villageIndex >= static_cast<int>(state.getTribes().size())) {
        return report;
    }
    AIContext ctx{state, gameData, blackboard_, *rng_, sink ? *sink : nullSink, report};
    const int tribeId = static_cast<int>(
        NativeSystem::getNormalizedNation(state.getTribes()[villageIndex].nation));
    if (nativeDiplomacyPtr_ && tribeId >= 0 && tribeId < Colonize::NUM_INDIAN_NATIONS) {
        nativeDiplomacyPtr_->initiateChiefAudience(ctx, unitIndex, villageIndex, *nativePersonalities_[tribeId]);
        state.markDosStatsDirty(true);
    }
    return report;
}

} // namespace Viceroy::AI
