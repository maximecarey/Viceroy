#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include <string>
#include <vector>

namespace Viceroy {

/**
 * F9 Indian Adviser Screen.
 *
 * Displays relations with the 8 indigenous American nations:
 * chieftain portraits, alarm levels, settlements discovered, active missions, and teachable skills.
 */
class IndianAdviserScreen : public Screen {
public:
    struct TribeInfo {
        int tribeIndex;
        std::string name;
        std::string levelName;
        std::string settlementTypeName; // "Cities", "Villages", "Camps"
        int attitudeLevel; // 0=Content, 1=Uneasy, 2=Restless, 3=Angry, 4=War
        int settlementsDiscovered;
        int activeMissions;
        int horseHerds = 0;
        int muskets = 0;
        std::string skillTaught;
    };

    IndianAdviserScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData = nullptr
    );
    ~IndianAdviserScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    const std::vector<TribeInfo>& getTribes() const { return _tribes; }

private:
    std::string getLabel(size_t index, const std::string& fallback = "") const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;
    std::vector<TribeInfo> _tribes;
};

} // namespace Viceroy
