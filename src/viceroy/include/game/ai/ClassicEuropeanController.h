#pragma once

#include "AIStrategies.h"

namespace Viceroy::AI {

/**
 * MS-DOS OVL13:6d16 5-stage European AI turn orchestrator:
 *   1. Colony Governance
 *   2. Founding Father Nomination & Election
 *   3. Europe Logistics & Subsidies
 *   4. Continental Unit Tactics
 *   5. Turn Diplomacy Evaluation
 */
class ClassicEuropeanController final : public IEuropeanNationController {
public:
    ClassicEuropeanController(
        IColonyGovernor& governor,
        IEuropeLogisticsStrategy& logistics,
        IUnitTacticsStrategy& tactics,
        IEuropeanDiplomacyStrategy& diplomacy
    );

    void executeNationTurn(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) override;

    void setGovernor(IColonyGovernor& governor) { governor_ = &governor; }
    void setLogistics(IEuropeLogisticsStrategy& logistics) { logistics_ = &logistics; }
    void setTactics(IUnitTacticsStrategy& tactics) { tactics_ = &tactics; }
    void setDiplomacy(IEuropeanDiplomacyStrategy& diplomacy) { diplomacy_ = &diplomacy; }

private:
    IColonyGovernor* governor_;
    IEuropeLogisticsStrategy* logistics_;
    IUnitTacticsStrategy* tactics_;
    IEuropeanDiplomacyStrategy* diplomacy_;

    void evaluateFoundingFatherElection(
        AIContext& ctx,
        int nation,
        const IEuropeanPersonality& personality
    ) const;
};

} // namespace Viceroy::AI
