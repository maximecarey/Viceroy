#pragma once

#include "Screen.h"
#include "game/GameState.h"
#include "colonize/GameData.h"
#include <string>
#include <unordered_map>
#include <vector>

namespace Colonize {
class SpriteSheet;
}

namespace Viceroy {

enum class ColonizopediaCategory {
    Complete = 0,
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
 * Skills, Buildings, Founding Fathers, Miscellaneous Concepts, and
 * Complete index from PEDIA.TXT.
 */
class ColonizopediaScreen : public Screen {
public:
    struct PediaTopic {
        int topicId = -1;
        std::string title;
        std::string entryTag; // e.g. "BUILDING0", "FATHER3", "CARGO2"
        size_t spriteIndex = 0;
        std::string spriteSheet;
        ColonizopediaCategory sourceCategory = ColonizopediaCategory::Cargo;
        std::string overlaySheet;
        size_t overlaySpriteIndex = 0;
        bool hasOverlay = false;
    };

    struct CargoProductionRow {
        int cargoId = 0; // 0..15 regular cargo, -1 = Fish (sprite 57), 16 = Hammers (sprite 54)
        int profId = -1; // 0..27 profession index, -1 = none (Horses, Trade Goods)
    };

    static std::vector<CargoProductionRow> getCargoProductionRows(int cargoId);
    static std::vector<size_t> getUnitVariationSprites(int unitTypeId);
    std::string formatUnitVariationLabel(int unitTypeId, const std::string& unitTitle) const;
    std::string formatUnitStatsLine(int unitTypeId) const;

    ColonizopediaScreen(
        const GameState& gameState,
        const Colonize::GameData* gameData,
        ColonizopediaCategory initialCategory = ColonizopediaCategory::Complete,
        int initialTopicIndex = -1
    );
    ~ColonizopediaScreen() override = default;

    void onEnter() override;
    ScreenResult handleEvent(const SDL_Event& event) override;
    void render(SDL_Renderer* renderer) override;
    bool supportsWindowedSubScreen() const override { return true; }

    void selectCategory(ColonizopediaCategory category);
    void selectTopic(int topicIndex);

    ColonizopediaCategory getCurrentCategory() const { return _currentCategory; }
    int getCurrentTopicIndex() const { return _currentTopicIndex; }
    const std::vector<PediaTopic>& getTopics() const { return _topics; }
    int getTopicPage() const { return _topicPage; }
    bool hasPressedButton() const;
    std::string getResolvedLabel(size_t index) const {
        return getLabel(index);
    }

private:
    enum class PressedButton {
        None = 0,
        TopicCard,
        More,
        ListExit,
        ArticleBack,
        ArticleExit,
        PrevArticle,
        NextArticle
    };

    void populateTopicsForCategory(ColonizopediaCategory cat);
    void appendTopicsForCategory(ColonizopediaCategory cat);
    std::string getCategoryTitle(ColonizopediaCategory cat) const;
    std::string getCategorySingularLabel(ColonizopediaCategory cat) const;
    int getVisibleTopicCount() const;
    SDL_Rect getTopicCardRect(int slot) const;
    void clearPressedButton();
    bool getPressedButtonRect(SDL_Rect& outRect) const;
    bool isButtonPressed(PressedButton btn, int topicSlot = -1) const;
    int getCenteredTinyTextY(const SDL_Rect& rect, bool pressed) const;
    SDL_Rect getSpriteOpaqueBounds(const std::string& sheetName, size_t spriteIdx,
                                   const Colonize::SpriteSheet* spriteData, int rawW, int rawH);
    void drawSpriteFit(SDL_Renderer* renderer, const std::string& sheetName, size_t spriteIdx,
                       const SDL_Rect& box, bool allowUpscale = false, bool trimTransparent = true,
                       bool alignBottom = false);
    void drawWoodenBevelBox(const SDL_Rect& rect, bool pressed = false);
    int renderCargoProductionRows(SDL_Renderer* renderer, int cargoId, int startY);
    int renderUnitShowcase(SDL_Renderer* renderer, int unitTypeId, const std::string& unitTitle, int startY);
    void renderTopicList(SDL_Renderer* renderer);
    void renderArticle(SDL_Renderer* renderer);

    std::string getLabel(size_t index) const;

    const Colonize::GameData* _gameData;

    ColonizopediaCategory _currentCategory{ColonizopediaCategory::Complete};
    int _currentTopicIndex = -1; // -1 = viewing topic list, >= 0 = viewing article
    int _topicPage = 0;
    static constexpr int kTopicsPerPage = 12;

    std::vector<PediaTopic> _topics;
    PressedButton _pressedButton{PressedButton::None};
    int _pressedTopicSlot = -1;
    bool _pressedInside = false;
    std::unordered_map<std::string, SDL_Rect> _opaqueBoundsCache;
};

} // namespace Viceroy
