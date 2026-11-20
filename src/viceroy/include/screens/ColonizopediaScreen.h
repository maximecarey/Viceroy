#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include <string>
#include <vector>

namespace Viceroy {

enum class ColonizopediaCategory {
    MainCategories = 0,
    Cargo,
    Units,
    Terrain,
    Skills,
    Buildings,
    FoundingFathers,
    Concepts
};

/**
 * Interactive Colonizopedia Encyclopedia Screen (Story 10.2).
 *
 * Full-featured in-game reference covering Cargo, Units, Terrain,
 * Skills, Buildings, Founding Fathers, and Game Concepts from PEDIA.TXT.
 */
class ColonizopediaScreen : public Screen {
public:
    struct PediaTopic {
        std::string title;
        std::string entryTag; // e.g. "@BUILDING0", "@FATHER3", "@CARGO2"
        size_t spriteIndex = 0;
        std::string spriteSheet;
    };

    ColonizopediaScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData = nullptr,
        ColonizopediaCategory initialCategory = ColonizopediaCategory::MainCategories,
        int initialTopicIndex = -1
    );
    ~ColonizopediaScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;

    void selectCategory(ColonizopediaCategory category);
    void selectTopic(int topicIndex);

    ColonizopediaCategory getCurrentCategory() const { return _currentCategory; }
    int getCurrentTopicIndex() const { return _currentTopicIndex; }
    const std::vector<PediaTopic>& getTopics() const { return _topics; }
    int getTopicPage() const { return _topicPage; }

private:
    void populateTopicsForCategory(ColonizopediaCategory cat);
    void renderMainCategories(SDL_Renderer* renderer);
    void renderTopicList(SDL_Renderer* renderer);
    void renderArticle(SDL_Renderer* renderer);

    std::string getLabel(size_t index, const std::string& fallback = "") const;

    const GameState& _gameState;
    const Colonize::GameData* _gameData;

    ColonizopediaCategory _currentCategory{ColonizopediaCategory::MainCategories};
    int _currentTopicIndex = -1; // -1 = viewing topic list or main menu, >= 0 = viewing article
    int _topicPage = 0;
    static constexpr int kTopicsPerPage = 12;

    std::vector<PediaTopic> _topics;
    std::vector<SDL_Rect> _clickRects;
};

} // namespace Viceroy
