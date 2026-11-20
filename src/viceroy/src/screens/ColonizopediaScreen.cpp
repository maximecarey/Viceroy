#include "screens/ColonizopediaScreen.h"
#include "managers/AssetManager.h"
#include "rendering/EntityRenderer.h"
#include "colonize/PhysSprites.h"
#include "colonize/SpriteSheet.h"
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace Viceroy {

namespace {

constexpr size_t kLabelOk = 46;
constexpr size_t kLabelVeteran = 65;
constexpr size_t kLabelAnd = 106;
constexpr size_t kLabelEncyclopediaTitle = 108;
constexpr size_t kLabelMore = 109;
constexpr size_t kLabelExit = 110;
constexpr size_t kLabelFish = 177;
constexpr size_t kLabelWith = 178;
constexpr size_t kLabelCombat = 179;
constexpr size_t kLabelAttack = 180;
constexpr size_t kLabelCargoHolds = 181;
constexpr size_t kLabelMoves = 182;
constexpr size_t kLabelDamaged = 201;

constexpr SDL_Rect kMoreBtnRect{ 190, 174, 58, 15 };
constexpr SDL_Rect kListExitBtnRect{ 260, 174, 46, 15 };
constexpr SDL_Rect kArticleBackBtnRect{ 16, 178, 44, 15 };
constexpr SDL_Rect kArticleExitBtnRect{ 260, 178, 46, 15 };
constexpr SDL_Rect kPrevArticleHitRect{ 96, 178, 40, 15 };
constexpr SDL_Rect kNextArticleHitRect{ 184, 178, 40, 15 };

bool pointInRect(int x, int y, const SDL_Rect& r) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

bool iequalsLess(const std::string& a, const std::string& b) {
    const size_t n = std::min(a.size(), b.size());
    for (size_t i = 0; i < n; ++i) {
        const unsigned char ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a[i])));
        const unsigned char cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b[i])));
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

std::string cleanPediaText(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    for (size_t i = 0; i < src.size(); ++i) {
        char c = src[i];
        if (c == '%' && i + 1 < src.size() && src[i + 1] == '%') {
            out += '%';
            ++i;
        } else if (c == '^' || c == '{' || c == '}') {
            continue;
        } else {
            out += c;
        }
    }
    return out;
}

struct StyledToken {
    std::string text;
    bool emphasized = false;
    bool spaceBefore = false;
};

struct StyledParagraphBlock {
    std::vector<StyledToken> tokens;
    bool extraGapBefore = false;
};

std::vector<StyledParagraphBlock> buildArticleParagraphs(const Colonize::TextEntry& entry) {
    std::vector<StyledParagraphBlock> paragraphs;
    std::vector<StyledToken> current;
    bool needSpace = false;
    bool pendingGap = false;

    auto flushCurrent = [&]() {
        if (!current.empty()) {
            paragraphs.push_back(StyledParagraphBlock{ std::move(current), pendingGap });
            current.clear();
            pendingGap = false;
        }
        needSpace = false;
    };

    for (size_t lineIdx = 0; lineIdx < entry.lines.size(); ++lineIdx) {
        const auto& line = entry.lines[lineIdx];

        if (lineIdx == 0 && (line.centered || line.newParagraph)) {
            if (!line.spans.empty()) {
                for (const auto& span : line.spans) {
                    std::string cleaned = cleanPediaText(span.text);
                    size_t pos = 0;
                    while (pos < cleaned.size()) {
                        if (cleaned[pos] == ' ' || cleaned[pos] == '\t') {
                            needSpace = true;
                            while (pos < cleaned.size() && (cleaned[pos] == ' ' || cleaned[pos] == '\t')) ++pos;
                            continue;
                        }
                        size_t end = pos;
                        while (end < cleaned.size() && cleaned[end] != ' ' && cleaned[end] != '\t') ++end;
                        StyledToken tok;
                        tok.text = cleaned.substr(pos, end - pos);
                        tok.emphasized = true;
                        tok.spaceBefore = !current.empty() && needSpace;
                        current.push_back(std::move(tok));
                        needSpace = false;
                        pos = end;
                    }
                }
                flushCurrent();
            }
            continue;
        }

        if (line.centered || line.newParagraph || line.spans.empty()) {
            flushCurrent();
            pendingGap = !paragraphs.empty();
            if (line.spans.empty()) {
                continue;
            }
        } else if (!current.empty()) {
            needSpace = true;
        }

        for (const auto& span : line.spans) {
            std::string cleaned = cleanPediaText(span.text);
            size_t pos = 0;
            while (pos < cleaned.size()) {
                if (cleaned[pos] == ' ' || cleaned[pos] == '\t') {
                    needSpace = true;
                    while (pos < cleaned.size() && (cleaned[pos] == ' ' || cleaned[pos] == '\t')) {
                        ++pos;
                    }
                    continue;
                }
                size_t end = pos;
                while (end < cleaned.size() && cleaned[end] != ' ' && cleaned[end] != '\t') {
                    ++end;
                }
                StyledToken tok;
                tok.text = cleaned.substr(pos, end - pos);
                tok.emphasized = span.emphasized;
                tok.spaceBefore = !current.empty() && needSpace;
                current.push_back(std::move(tok));
                needSpace = false;
                pos = end;
            }
        }
    }

    flushCurrent();
    return paragraphs;
}

} // namespace

ColonizopediaScreen::ColonizopediaScreen(
    const GameState& gameState,
    const Colonize::GameData* gameData,
    ColonizopediaCategory initialCategory,
    int initialTopicIndex
)
    : _gameState(gameState)
    , _gameData(gameData)
    , _currentCategory(initialCategory)
    , _currentTopicIndex(initialTopicIndex) {
    assert(_gameData != nullptr && "ColonizopediaScreen requires loaded GameData");
}

std::string ColonizopediaScreen::getLabel(size_t index) const {
    if (getLabelManager()) {
        std::string s = getLabelManager()->getLabel("MISC", index);
        if (!s.empty()) return s;
    }
    const auto* entry = _gameData->getLabels().getEntry("MISC");
    if (entry && index < entry->lines.size()) {
        return entry->lines[index].getPlainText();
    }
    return "";
}

std::string ColonizopediaScreen::getCategoryTitle(ColonizopediaCategory cat) const {
    size_t menuIdx = 7;
    switch (cat) {
        case ColonizopediaCategory::Cargo:           menuIdx = 0; break;
        case ColonizopediaCategory::Units:           menuIdx = 1; break;
        case ColonizopediaCategory::Terrain:         menuIdx = 2; break;
        case ColonizopediaCategory::Skills:          menuIdx = 3; break;
        case ColonizopediaCategory::Buildings:       menuIdx = 4; break;
        case ColonizopediaCategory::FoundingFathers: menuIdx = 5; break;
        case ColonizopediaCategory::Concepts:        menuIdx = 6; break;
        case ColonizopediaCategory::Complete:        menuIdx = 7; break;
    }

    const Colonize::TextFile& menuFile = _gameData->getMenu();
    if (const auto* entry = menuFile.getEntry("PEDIA")) {
        if (menuIdx < entry->options.size()) {
            return entry->options[menuIdx].text.getPlainText();
        }
    }
    return "";
}

std::string ColonizopediaScreen::getCategorySingularLabel(ColonizopediaCategory cat) const {
    size_t lineIdx = 6;
    switch (cat) {
        case ColonizopediaCategory::Cargo:           lineIdx = 0; break;
        case ColonizopediaCategory::Units:           lineIdx = 1; break;
        case ColonizopediaCategory::Terrain:         lineIdx = 2; break;
        case ColonizopediaCategory::Skills:          lineIdx = 3; break;
        case ColonizopediaCategory::Buildings:       lineIdx = 4; break;
        case ColonizopediaCategory::FoundingFathers: lineIdx = 5; break;
        case ColonizopediaCategory::Concepts:
        case ColonizopediaCategory::Complete:        lineIdx = 6; break;
    }

    if (const auto* entry = _gameData->getPedia().getEntry("PEDIA")) {
        if (lineIdx < entry->lines.size()) {
            return entry->lines[lineIdx].getPlainText();
        }
    }
    return "";
}

void ColonizopediaScreen::appendTopicsForCategory(ColonizopediaCategory cat) {
    switch (cat) {
        case ColonizopediaCategory::Cargo: {
            const auto& cargos = _gameData->getCargos();
            for (int i = 0; i < static_cast<int>(cargos.size()) && cargos[i].tradeable; ++i) {
                PediaTopic t;
                t.topicId = i;
                t.sourceCategory = ColonizopediaCategory::Cargo;
                t.title = cargos[i].name;
                t.entryTag = "CARGO" + std::to_string(i);
                t.spriteSheet = "ICONS.SS";
                t.spriteIndex = 22 + static_cast<size_t>(i);
                _topics.push_back(std::move(t));
            }
            break;
        }
        case ColonizopediaCategory::Units: {
            const auto& units = _gameData->getUnits();
            for (int i = 0; i < static_cast<int>(units.size()); ++i) {
                PediaTopic t;
                t.topicId = i;
                t.sourceCategory = ColonizopediaCategory::Units;
                t.title = units[i].name;
                t.entryTag = "UNIT" + std::to_string(i);
                t.spriteSheet = "ICONS.SS";
                Colonize::UnitData dummyUnit{};
                dummyUnit.type = static_cast<uint8_t>(i);
                dummyUnit.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
                t.spriteIndex = static_cast<size_t>(EntityRenderer::getUnitSpriteIndex(dummyUnit));
                _topics.push_back(std::move(t));
            }
            break;
        }
        case ColonizopediaCategory::Terrain: {
            const std::string forestWord = !_gameData->getOtherTerrainNames().empty()
                ? _gameData->getOtherTerrainNames()[0]
                : std::string();

            // Unforested terrain (0..7)
            const auto& unforested = _gameData->getUnforestedTerrain();
            for (int i = 0; i < static_cast<int>(unforested.size()); ++i) {
                PediaTopic t;
                t.topicId = i;
                t.sourceCategory = ColonizopediaCategory::Terrain;
                t.title = unforested[i].name;
                t.entryTag = "TERRAIN" + std::to_string(i);
                t.spriteSheet = "TERRAIN.SS";
                t.spriteIndex = static_cast<size_t>(i);
                _topics.push_back(std::move(t));
            }

            // Forested terrain (8..15); PEDIA.TXT 16..23 are duplicate forests skipped by DOS
            const auto& forested = _gameData->getForestedTerrain();
            for (int j = 0; j < static_cast<int>(forested.size()); ++j) {
                const int topicId = 8 + j;
                PediaTopic t;
                t.topicId = topicId;
                t.sourceCategory = ColonizopediaCategory::Terrain;
                std::string name = forested[j].name;
                if (!forestWord.empty() && name.find(forestWord) == std::string::npos) {
                    name += " " + forestWord;
                }
                t.title = std::move(name);
                t.entryTag = "TERRAIN" + std::to_string(topicId);
                t.spriteSheet = "TERRAIN.SS";
                t.spriteIndex = (topicId == 9) ? 8 : static_cast<size_t>(j);
                if (topicId != 9) {
                    t.overlaySheet = "PHYS0.SS";
                    t.overlaySpriteIndex = Colonize::PhysBase::Forest;
                    t.hasOverlay = true;
                }
                _topics.push_back(std::move(t));
            }

            // Other terrain (24..28): Arctic, Ocean, Sea Lane, Mountains, Hills
            const auto& otherTerrain = _gameData->getOtherTerrain();
            for (int j = 0; j < static_cast<int>(otherTerrain.size()); ++j) {
                const int topicId = 24 + j;
                PediaTopic t;
                t.topicId = topicId;
                t.sourceCategory = ColonizopediaCategory::Terrain;
                t.title = otherTerrain[j].name;
                t.entryTag = "TERRAIN" + std::to_string(topicId);
                t.spriteSheet = "TERRAIN.SS";
                if (topicId == 24) {
                    t.spriteIndex = 9;
                } else if (topicId == 25) {
                    t.spriteIndex = 10;
                } else if (topicId == 26) {
                    t.spriteIndex = 11;
                } else if (topicId == 27) {
                    t.spriteIndex = 2;
                    t.overlaySheet = "PHYS0.SS";
                    t.overlaySpriteIndex = Colonize::PhysBase::Mountain;
                    t.hasOverlay = true;
                } else {
                    t.spriteIndex = 2;
                    t.overlaySheet = "PHYS0.SS";
                    t.overlaySpriteIndex = Colonize::PhysBase::Hill;
                    t.hasOverlay = true;
                }
                _topics.push_back(std::move(t));
            }
            break;
        }
        case ColonizopediaCategory::Skills: {
            const auto& professions = _gameData->getProfessions();
            for (int i = 0; i < static_cast<int>(professions.size()); ++i) {
                if (i == static_cast<int>(Colonize::Profession::Student)) continue;
                PediaTopic t;
                t.topicId = i;
                t.sourceCategory = ColonizopediaCategory::Skills;
                t.title = !professions[i].expertTitle.empty()
                    ? professions[i].expertTitle
                    : professions[i].name;
                t.entryTag = "JOB" + std::to_string(i);
                t.spriteSheet = "ICONS.SS";
                t.spriteIndex = static_cast<size_t>(EntityRenderer::getCitizenSpriteIndex(static_cast<uint8_t>(i)));
                _topics.push_back(std::move(t));
            }
            break;
        }
        case ColonizopediaCategory::Buildings: {
            const auto& buildings = _gameData->getBuildings();
            for (int i = 0; i < static_cast<int>(buildings.size()); ++i) {
                // Skip unused Town Hall L2/L3 (10, 11) and Capitol/Expansion (30, 31)
                if (i == 10 || i == 11 || i == 30 || i == 31) continue;
                PediaTopic t;
                t.topicId = i;
                t.sourceCategory = ColonizopediaCategory::Buildings;
                t.title = buildings[i].name;
                t.entryTag = "BUILDING" + std::to_string(i);
                t.spriteSheet = "BUILDING.SS";
                t.spriteIndex = (i == 17) ? 46 : static_cast<size_t>(i);
                _topics.push_back(std::move(t));
            }
            break;
        }
        case ColonizopediaCategory::FoundingFathers: {
            const auto& fathers = _gameData->getFoundingFathers();
            for (int i = 0; i < static_cast<int>(fathers.size()); ++i) {
                PediaTopic t;
                t.topicId = i;
                t.sourceCategory = ColonizopediaCategory::FoundingFathers;
                t.title = fathers[i].name;
                t.entryTag = "FATHER" + std::to_string(i);
                char sheetBuf[16];
                std::snprintf(sheetBuf, sizeof(sheetBuf), "CC-%02d.SS", i);
                t.spriteSheet = sheetBuf;
                t.spriteIndex = 0;
                _topics.push_back(std::move(t));
            }
            break;
        }
        case ColonizopediaCategory::Concepts: {
            if (const auto* entry = _gameData->getPedia().getEntry("MISCELLANEOUS")) {
                size_t startIdx = 0;
                if (!entry->lines.empty()) {
                    std::string first = entry->lines[0].getPlainText();
                    if (!first.empty() && std::all_of(first.begin(), first.end(), [](unsigned char c) {
                            return std::isdigit(c) != 0 || std::isspace(c) != 0;
                        })) {
                        startIdx = 1;
                    }
                }
                int topicIdx = 0;
                for (size_t i = startIdx; i < entry->lines.size(); ++i) {
                    std::string title = entry->lines[i].getPlainText();
                    if (title.empty()) continue;
                    PediaTopic t;
                    t.topicId = topicIdx;
                    t.sourceCategory = ColonizopediaCategory::Concepts;
                    t.title = std::move(title);
                    t.entryTag = "MISC" + std::to_string(topicIdx);
                    t.spriteSheet = "ICONS.SS";
                    t.spriteIndex = 54 + static_cast<size_t>(topicIdx % 10);
                    _topics.push_back(std::move(t));
                    ++topicIdx;
                }
            }
            break;
        }
        case ColonizopediaCategory::Complete:
            break;
    }
}

void ColonizopediaScreen::populateTopicsForCategory(ColonizopediaCategory cat) {
    _topics.clear();
    _topicPage = 0;

    if (cat == ColonizopediaCategory::Complete) {
        appendTopicsForCategory(ColonizopediaCategory::Cargo);
        appendTopicsForCategory(ColonizopediaCategory::Units);
        appendTopicsForCategory(ColonizopediaCategory::Terrain);
        appendTopicsForCategory(ColonizopediaCategory::Skills);
        appendTopicsForCategory(ColonizopediaCategory::Buildings);
        appendTopicsForCategory(ColonizopediaCategory::FoundingFathers);
        appendTopicsForCategory(ColonizopediaCategory::Concepts);
        std::sort(_topics.begin(), _topics.end(), [](const PediaTopic& a, const PediaTopic& b) {
            if (iequalsLess(a.title, b.title)) return true;
            if (iequalsLess(b.title, a.title)) return false;
            return a.entryTag < b.entryTag;
        });
    } else {
        appendTopicsForCategory(cat);
    }
}

void ColonizopediaScreen::selectCategory(ColonizopediaCategory category) {
    _currentCategory = category;
    _currentTopicIndex = -1;
    clearPressedButton();
    populateTopicsForCategory(category);
}

void ColonizopediaScreen::selectTopic(int topicIndex) {
    if (topicIndex >= 0 && topicIndex < static_cast<int>(_topics.size())) {
        _currentTopicIndex = topicIndex;
        clearPressedButton();
    }
}

bool ColonizopediaScreen::hasPressedButton() const {
    return _pressedButton != PressedButton::None && _pressedInside;
}

int ColonizopediaScreen::getVisibleTopicCount() const {
    const int startIdx = _topicPage * kTopicsPerPage;
    if (startIdx < 0 || startIdx >= static_cast<int>(_topics.size())) return 0;
    return std::min(kTopicsPerPage, static_cast<int>(_topics.size()) - startIdx);
}

SDL_Rect ColonizopediaScreen::getTopicCardRect(int slot) const {
    const int col = (slot < 6) ? 0 : 1;
    const int row = (slot < 6) ? slot : (slot - 6);
    const int itemX = (col == 0) ? 22 : 162;
    const int itemY = 32 + row * 22;
    return SDL_Rect{ itemX, itemY, 136, 19 };
}

void ColonizopediaScreen::clearPressedButton() {
    _pressedButton = PressedButton::None;
    _pressedTopicSlot = -1;
    _pressedInside = false;
}

bool ColonizopediaScreen::getPressedButtonRect(SDL_Rect& outRect) const {
    switch (_pressedButton) {
        case PressedButton::TopicCard:
            if (_currentTopicIndex < 0 && _pressedTopicSlot >= 0 && _pressedTopicSlot < getVisibleTopicCount()) {
                outRect = getTopicCardRect(_pressedTopicSlot);
                return true;
            }
            return false;
        case PressedButton::More:
            if (_currentTopicIndex < 0 && _topics.size() > kTopicsPerPage) {
                outRect = kMoreBtnRect;
                return true;
            }
            return false;
        case PressedButton::ListExit:
            if (_currentTopicIndex < 0) {
                outRect = kListExitBtnRect;
                return true;
            }
            return false;
        case PressedButton::ArticleBack:
            if (_currentTopicIndex >= 0) {
                outRect = kArticleBackBtnRect;
                return true;
            }
            return false;
        case PressedButton::ArticleExit:
            if (_currentTopicIndex >= 0) {
                outRect = kArticleExitBtnRect;
                return true;
            }
            return false;
        case PressedButton::PrevArticle:
            if (_currentTopicIndex > 0) {
                outRect = kPrevArticleHitRect;
                return true;
            }
            return false;
        case PressedButton::NextArticle:
            if (_currentTopicIndex >= 0 && _currentTopicIndex + 1 < static_cast<int>(_topics.size())) {
                outRect = kNextArticleHitRect;
                return true;
            }
            return false;
        case PressedButton::None:
        default:
            return false;
    }
}

bool ColonizopediaScreen::isButtonPressed(PressedButton btn, int topicSlot) const {
    return _pressedInside &&
           _pressedButton == btn &&
           (btn != PressedButton::TopicCard || _pressedTopicSlot == topicSlot);
}

int ColonizopediaScreen::getCenteredTinyTextY(const SDL_Rect& rect, bool pressed) const {
    const int lineH = getLineHeight(FontType::Tiny);
    const int opticalTextH = std::max(1, (lineH > 1 ? lineH - 1 : 5));
    return rect.y + (rect.h - opticalTextH) / 2 + (pressed ? 1 : 0);
}

void ColonizopediaScreen::onEnter() {
    Screen::onEnter();
    clearPressedButton();
    setBackgroundPicture("WOODPANL.PIK");
    if (_assetManager) {
        _assetManager->loadSpriteSheet("ICONS.SS");
        _assetManager->loadSpriteSheet("BUILDING.SS");
        _assetManager->loadSpriteSheet("TERRAIN.SS");
        _assetManager->loadSpriteSheet("PHYS0.SS");
    }

    populateTopicsForCategory(_currentCategory);

    if (_currentCategory == ColonizopediaCategory::Terrain &&
        _currentTopicIndex >= 24 && _currentTopicIndex <= 28) {
        _currentTopicIndex -= 8;
    }
    if (_currentTopicIndex < -1 || _currentTopicIndex >= static_cast<int>(_topics.size())) {
        _currentTopicIndex = -1;
    }
}

ScreenResult ColonizopediaScreen::handleEvent(const SDL_Event& event) {
    auto toVirtual = [this](int px, int py, int& vx, int& vy) {
        const float sx = getScaleX();
        const float sy = getScaleY();
        vx = (sx > 0.0f) ? static_cast<int>(px / sx) : px;
        vy = (sy > 0.0f) ? static_cast<int>(py / sy) : py;
    };

    if (event.type == SDL_KEYDOWN) {
        clearPressedButton();
        SDL_Keycode key = event.key.keysym.sym;
        if (key == SDLK_ESCAPE) {
            if (_currentTopicIndex >= 0) {
                _currentTopicIndex = -1;
                return ScreenResult::Continue;
            }
            return ScreenResult::PopScreen;
        }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
            if (_currentTopicIndex >= 0) {
                _currentTopicIndex = -1;
                return ScreenResult::Continue;
            }
        }
        if (_currentTopicIndex >= 0) {
            if (key == SDLK_RIGHT || key == SDLK_DOWN) {
                if (_currentTopicIndex + 1 < static_cast<int>(_topics.size())) {
                    _currentTopicIndex++;
                }
                return ScreenResult::Continue;
            }
            if (key == SDLK_LEFT || key == SDLK_UP) {
                if (_currentTopicIndex > 0) {
                    _currentTopicIndex--;
                }
                return ScreenResult::Continue;
            }
        } else {
            if (key == SDLK_RIGHT || key == SDLK_PAGEDOWN) {
                if ((_topicPage + 1) * kTopicsPerPage < static_cast<int>(_topics.size())) {
                    _topicPage++;
                }
                return ScreenResult::Continue;
            }
            if (key == SDLK_LEFT || key == SDLK_PAGEUP) {
                if (_topicPage > 0) {
                    _topicPage--;
                }
                return ScreenResult::Continue;
            }
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        clearPressedButton();
        int vx = 0, vy = 0;
        toVirtual(event.button.x, event.button.y, vx, vy);

        if (_currentTopicIndex >= 0) {
            if (pointInRect(vx, vy, kArticleExitBtnRect)) {
                _pressedButton = PressedButton::ArticleExit;
                _pressedInside = true;
            } else if (pointInRect(vx, vy, kArticleBackBtnRect)) {
                _pressedButton = PressedButton::ArticleBack;
                _pressedInside = true;
            } else if (pointInRect(vx, vy, kPrevArticleHitRect) && _currentTopicIndex > 0) {
                _pressedButton = PressedButton::PrevArticle;
                _pressedInside = true;
            } else if (pointInRect(vx, vy, kNextArticleHitRect) &&
                       _currentTopicIndex + 1 < static_cast<int>(_topics.size())) {
                _pressedButton = PressedButton::NextArticle;
                _pressedInside = true;
            }
        } else {
            if (pointInRect(vx, vy, kListExitBtnRect)) {
                _pressedButton = PressedButton::ListExit;
                _pressedInside = true;
            } else if (_topics.size() > kTopicsPerPage && pointInRect(vx, vy, kMoreBtnRect)) {
                _pressedButton = PressedButton::More;
                _pressedInside = true;
            } else {
                const int visibleCount = getVisibleTopicCount();
                for (int slot = 0; slot < visibleCount; ++slot) {
                    if (pointInRect(vx, vy, getTopicCardRect(slot))) {
                        _pressedButton = PressedButton::TopicCard;
                        _pressedTopicSlot = slot;
                        _pressedInside = true;
                        break;
                    }
                }
            }
        }
        return ScreenResult::Continue;
    } else if (event.type == SDL_MOUSEMOTION) {
        if (_pressedButton != PressedButton::None) {
            int vx = 0, vy = 0;
            toVirtual(event.motion.x, event.motion.y, vx, vy);
            SDL_Rect rect{};
            _pressedInside = getPressedButtonRect(rect) && pointInRect(vx, vy, rect);
        }
        return ScreenResult::Continue;
    } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        if (_pressedButton == PressedButton::None) {
            return ScreenResult::Continue;
        }
        int vx = 0, vy = 0;
        toVirtual(event.button.x, event.button.y, vx, vy);
        const PressedButton btn = _pressedButton;
        const int slot = _pressedTopicSlot;
        SDL_Rect rect{};
        const bool inside = getPressedButtonRect(rect) && pointInRect(vx, vy, rect);
        clearPressedButton();
        if (!inside) {
            return ScreenResult::Continue;
        }

        switch (btn) {
            case PressedButton::ArticleExit:
            case PressedButton::ListExit:
                return ScreenResult::PopScreen;
            case PressedButton::ArticleBack:
                _currentTopicIndex = -1;
                return ScreenResult::Continue;
            case PressedButton::PrevArticle:
                if (_currentTopicIndex > 0) {
                    _currentTopicIndex--;
                }
                return ScreenResult::Continue;
            case PressedButton::NextArticle:
                if (_currentTopicIndex + 1 < static_cast<int>(_topics.size())) {
                    _currentTopicIndex++;
                }
                return ScreenResult::Continue;
            case PressedButton::More:
                if ((_topicPage + 1) * kTopicsPerPage < static_cast<int>(_topics.size())) {
                    _topicPage++;
                } else {
                    _topicPage = 0;
                }
                return ScreenResult::Continue;
            case PressedButton::TopicCard:
                selectTopic(_topicPage * kTopicsPerPage + slot);
                return ScreenResult::Continue;
            case PressedButton::None:
            default:
                return ScreenResult::Continue;
        }
    }
    return ScreenResult::Continue;
}

SDL_Rect ColonizopediaScreen::getSpriteOpaqueBounds(
    const std::string& sheetName,
    size_t spriteIdx,
    const Colonize::SpriteSheet* spriteData,
    int rawW,
    int rawH
) {
    const std::string key = sheetName + "#" + std::to_string(spriteIdx);
    auto it = _opaqueBoundsCache.find(key);
    if (it != _opaqueBoundsCache.end()) {
        return it->second;
    }

    const SDL_Rect fallback{ 0, 0, rawW, rawH };
    if (!spriteData || spriteIdx >= spriteData->getSpriteCount()) {
        return fallback;
    }
    if (sheetName == "TERRAIN.SS" || sheetName == "WOODTILE.SS") {
        _opaqueBoundsCache.emplace(key, fallback);
        return fallback;
    }

    const auto& sp = spriteData->getSprite(spriteIdx);
    const int w = static_cast<int>(sp.getWidth());
    const int h = static_cast<int>(sp.getHeight());
    const auto& pixels = sp.getPixels();
    if (w <= 0 || h <= 0 || pixels.size() < static_cast<size_t>(w) * static_cast<size_t>(h)) {
        _opaqueBoundsCache.emplace(key, fallback);
        return fallback;
    }

    const Colonize::Palette* pal = spriteData->hasPalette()
        ? &spriteData->getPalette()
        : (_assetManager ? _assetManager->getDefaultPalette().get() : nullptr);
    const Colonize::Palette* defPal = _assetManager ? _assetManager->getDefaultPalette().get() : pal;

    SDL_Color maskColor{ 0, 0, 0, 0 };
    bool hasMaskColor = false;
    if (defPal) {
        const auto mc = defPal->getColor(PaletteIndex::TransparentMask);
        maskColor = SDL_Color{ mc.r, mc.g, mc.b, 255 };
        hasMaskColor = true;
    }

    int minX = w;
    int minY = h;
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const uint8_t idx = pixels[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
            bool isTrans = (idx == PaletteIndex::TransparentMask);
            if (!isTrans && pal && hasMaskColor) {
                const auto c = pal->getColor(idx);
                if (c.r == maskColor.r && c.g == maskColor.g && c.b == maskColor.b) {
                    isTrans = true;
                }
            }
            if (!isTrans) {
                minX = std::min(minX, x);
                minY = std::min(minY, y);
                maxX = std::max(maxX, x);
                maxY = std::max(maxY, y);
            }
        }
    }

    const SDL_Rect bounds = (minX <= maxX && minY <= maxY)
        ? SDL_Rect{ minX, minY, maxX - minX + 1, maxY - minY + 1 }
        : fallback;
    _opaqueBoundsCache.emplace(key, bounds);
    return bounds;
}

void ColonizopediaScreen::drawSpriteFit(
    SDL_Renderer* renderer,
    const std::string& sheetName,
    size_t spriteIdx,
    const SDL_Rect& box,
    bool allowUpscale,
    bool trimTransparent,
    bool alignBottom
) {
    if (!renderer || !_assetManager || sheetName.empty() || box.w <= 0 || box.h <= 0) return;

    auto ss = _assetManager->loadSpriteSheet(sheetName);
    if (!ss || spriteIdx >= ss->getSpriteCount()) return;

    SDL_Texture* tex = ss->getSprite(spriteIdx);
    const int w = ss->sprites[spriteIdx].width;
    const int h = ss->sprites[spriteIdx].height;
    if (!tex || w <= 0 || h <= 0) return;

    const SDL_Rect src = trimTransparent
        ? getSpriteOpaqueBounds(sheetName, spriteIdx, ss->getSpriteData(), w, h)
        : SDL_Rect{ 0, 0, w, h };
    if (src.w <= 0 || src.h <= 0) return;

    float scale = std::min(static_cast<float>(box.w) / static_cast<float>(src.w),
                           static_cast<float>(box.h) / static_cast<float>(src.h));
    if (!allowUpscale && scale > 1.0f) {
        scale = 1.0f;
    }

    const float dw = static_cast<float>(src.w) * scale;
    const float dh = static_cast<float>(src.h) * scale;
    const float dx = static_cast<float>(box.x) + (static_cast<float>(box.w) - dw) * 0.5f;
    const float dy = alignBottom
        ? (static_cast<float>(box.y + box.h) - dh)
        : (static_cast<float>(box.y) + (static_cast<float>(box.h) - dh) * 0.5f);

    const float sx = getScaleX();
    const float sy = getScaleY();
    SDL_Rect dst{
        static_cast<int>(std::lround(dx * sx)),
        static_cast<int>(std::lround(dy * sy)),
        std::max(1, static_cast<int>(std::lround(dw * sx))),
        std::max(1, static_cast<int>(std::lround(dh * sy)))
    };
    SDL_RenderCopy(renderer, tex, &src, &dst);
}

void ColonizopediaScreen::drawWoodenBevelBox(const SDL_Rect& rect, bool pressed) {
    const SDL_Color highlight = getColor(PaletteIndex::BrownHighlight);
    const SDL_Color shadow = getColor(PaletteIndex::BrownSelection);
    const SDL_Color dropShadow = getColor(PaletteIndex::Black);

    if (pressed) {
        // Sunken inverted bevel flipped to opposing sides (no outer drop shadow)
        drawFilledRect(SDL_Rect{ rect.x, rect.y, rect.w, 1 }, dropShadow, true);
        drawFilledRect(SDL_Rect{ rect.x, rect.y, 1, rect.h }, dropShadow, true);

        if (rect.w > 2 && rect.h > 2) {
            drawFilledRect(SDL_Rect{ rect.x + 1, rect.y + 1, rect.w - 2, 1 }, shadow, true);
            drawFilledRect(SDL_Rect{ rect.x + 1, rect.y + 1, 1, rect.h - 2 }, shadow, true);
        }

        drawFilledRect(SDL_Rect{ rect.x + 1, rect.y + rect.h - 1, rect.w - 1, 1 }, highlight, true);
        drawFilledRect(SDL_Rect{ rect.x + rect.w - 1, rect.y + 1, 1, rect.h - 1 }, highlight, true);
        return;
    }

    // 1px outer drop shadow (bottom + right)
    drawFilledRect(SDL_Rect{ rect.x + 1, rect.y + rect.h, rect.w, 1 }, dropShadow, true);
    drawFilledRect(SDL_Rect{ rect.x + rect.w, rect.y + 1, 1, rect.h }, dropShadow, true);

    // Raised bevel top + left edges
    drawFilledRect(SDL_Rect{ rect.x, rect.y, rect.w, 1 }, highlight, true);
    drawFilledRect(SDL_Rect{ rect.x, rect.y, 1, rect.h }, highlight, true);

    // Shaded bevel bottom + right edges
    drawFilledRect(SDL_Rect{ rect.x + 1, rect.y + rect.h - 1, rect.w - 1, 1 }, shadow, true);
    drawFilledRect(SDL_Rect{ rect.x + rect.w - 1, rect.y + 1, 1, rect.h - 1 }, shadow, true);
}

void ColonizopediaScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    if (_currentTopicIndex >= 0) {
        renderArticle(renderer);
    } else {
        renderTopicList(renderer);
    }
}

void ColonizopediaScreen::renderTopicList(SDL_Renderer* renderer) {
    const SDL_Color pediaGold = getColor(PaletteIndex::PediaGold);
    const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);

    const std::string encyclopediaTitle = getLabel(kLabelEncyclopediaTitle);
    drawTextVirtual(encyclopediaTitle, 160, 5, pediaGold, FontType::Tiny, TextAlign::Center);

    const std::string catTitle = getCategoryTitle(_currentCategory);
    drawTextVirtual(catTitle, 160, 13, pediaGold, FontType::Tiny, TextAlign::Center);

    const int startIdx = _topicPage * kTopicsPerPage;
    const int visibleCount = getVisibleTopicCount();

    // 2-column list (6 rows x 2 cols = 12 items) over WOODPANL.PIK
    for (int slot = 0; slot < visibleCount; ++slot) {
        const SDL_Rect itemRect = getTopicCardRect(slot);
        const bool pressed = isButtonPressed(PressedButton::TopicCard, slot);
        const int pressOffset = pressed ? 1 : 0;

        drawWoodenBevelBox(itemRect, pressed);

        const auto& t = _topics[startIdx + slot];
        const SDL_Rect iconSlot{ itemRect.x + 2 + pressOffset, itemRect.y + 2 + pressOffset, 16, 15 };
        drawSpriteFit(renderer, t.spriteSheet, t.spriteIndex, iconSlot, false, !t.hasOverlay);
        if (t.hasOverlay) {
            drawSpriteFit(renderer, t.overlaySheet, t.overlaySpriteIndex, iconSlot, false, false);
        }

        std::string nameStr = t.title;
        if (nameStr.length() > 18) nameStr = nameStr.substr(0, 16) + "..";
        drawTextVirtual(nameStr, itemRect.x + 22 + pressOffset, getCenteredTinyTextY(itemRect, pressed),
                        textGreen, FontType::Tiny, TextAlign::Left);
    }

    // Pagination info & (More) button
    if (_topics.size() > kTopicsPerPage) {
        char pageBuf[32];
        const int totalPages = static_cast<int>((_topics.size() + kTopicsPerPage - 1) / kTopicsPerPage);
        std::snprintf(pageBuf, sizeof(pageBuf), "%d / %d", _topicPage + 1, totalPages);
        drawTextVirtual(pageBuf, 18, getCenteredTinyTextY(kListExitBtnRect, false),
                        textGreen, FontType::Tiny, TextAlign::Left);

        const bool morePressed = isButtonPressed(PressedButton::More);
        const int moreOffset = morePressed ? 1 : 0;
        drawWoodenBevelBox(kMoreBtnRect, morePressed);
        const std::string moreStr = getLabel(kLabelMore);
        drawTextVirtual(moreStr, kMoreBtnRect.x + kMoreBtnRect.w / 2 + moreOffset,
                        getCenteredTinyTextY(kMoreBtnRect, morePressed),
                        pediaGold, FontType::Tiny, TextAlign::Center);
    }

    // Exit Button
    const bool exitPressed = isButtonPressed(PressedButton::ListExit);
    const int exitOffset = exitPressed ? 1 : 0;
    drawWoodenBevelBox(kListExitBtnRect, exitPressed);
    const std::string exitStr = getLabel(kLabelExit);
    drawTextVirtual(exitStr, kListExitBtnRect.x + kListExitBtnRect.w / 2 + exitOffset,
                    getCenteredTinyTextY(kListExitBtnRect, exitPressed),
                    pediaGold, FontType::Tiny, TextAlign::Center);
}

std::vector<ColonizopediaScreen::CargoProductionRow> ColonizopediaScreen::getCargoProductionRows(int cargoId) {
    if (cargoId == 0) {
        return { { 0, 0 }, { -1, 8 } }; // Food (Expert Farmers), Fish (Expert Fishermen)
    }
    if (cargoId == 8 || cargoId == 13) {
        return { { cargoId, -1 } }; // Horses, Trade Goods
    }
    if (cargoId == 7) {
        return { { 7, 7 } }; // Silver (Expert Silver Miners)
    }
    if (cargoId == 6 || cargoId == 14 || cargoId == 15) {
        return { { 6, 6 }, { 14, 14 }, { 15, 15 } }; // Ore -> Tools -> Muskets
    }
    if (cargoId == 5) {
        return { { 5, 5 }, { 16, 13 } }; // Lumber -> Hammers
    }
    if (cargoId >= 1 && cargoId <= 4) {
        return { { cargoId, cargoId }, { cargoId + 8, cargoId + 8 } };
    }
    if (cargoId >= 9 && cargoId <= 12) {
        return { { cargoId - 8, cargoId - 8 }, { cargoId, cargoId } };
    }
    return {};
}

int ColonizopediaScreen::renderCargoProductionRows(SDL_Renderer* renderer, int cargoId, int startY) {
    const auto rows = getCargoProductionRows(cargoId);
    const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);
    const std::string withWord = getLabel(kLabelWith);

    int rowY = startY;
    for (const auto& row : rows) {
        int x = 10;
        if (row.profId >= 0) {
            const size_t citSprite = static_cast<size_t>(
                EntityRenderer::getCitizenSpriteIndex(static_cast<uint8_t>(row.profId)));
            drawSprite(renderer, "ICONS.SS", citSprite, x, rowY - 2, getScaleX(), getScaleY());
            x += 14;
        }

        size_t resSprite = 22;
        std::string cargoName;
        if (row.cargoId == -1) {
            resSprite = 57;
            cargoName = getLabel(kLabelFish);
        } else {
            resSprite = (row.cargoId == 16) ? 54 : (22 + static_cast<size_t>(row.cargoId));
            if (const auto* c = _gameData->getCargoByIndex(row.cargoId)) {
                cargoName = c->name;
            }
        }

        // Single resource icon
        drawSprite(renderer, "ICONS.SS", resSprite, x, rowY, getScaleX(), getScaleY());
        x += 16;

        // 6 compacted resource icons
        for (int k = 0; k < 6; ++k) {
            drawSprite(renderer, "ICONS.SS", resSprite, x, rowY, getScaleX(), getScaleY());
            x += 4;
        }
        x += 12;

        std::string label = cargoName;
        if (row.profId >= 0) {
            std::string expertTitle;
            if (const auto* prof = _gameData->getProfessionByIndex(row.profId)) {
                expertTitle = !prof->expertTitle.empty() ? prof->expertTitle : prof->name;
            }
            if (!expertTitle.empty()) {
                label += " (" + withWord + " " + expertTitle + ")";
            }
        }

        drawTextVirtual(label, x, rowY + 4, textGreen, FontType::Tiny, TextAlign::Left);
        rowY += 20;
    }
    return rowY;
}

std::vector<size_t> ColonizopediaScreen::getUnitVariationSprites(int unitTypeId) {
    std::vector<size_t> sprites;
    if (unitTypeId < 0) return sprites;

    const auto unitType = static_cast<Colonize::UnitType>(unitTypeId);
    if (unitType == Colonize::UnitType::Colonist) {
        // DOS order: Free Colonist, Indentured Servant, Petty Criminal, Indian Convert,
        // 18 experts (@JOB 0..17), Hardy Pioneer, Veteran Soldier, Seasoned Scout, Jesuit Missionary
        static constexpr uint8_t kColonistJobs[26] = {
            19, 25, 26, 27,
            0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17,
            20, 21, 22, 24
        };
        sprites.reserve(26);
        for (uint8_t job : kColonistJobs) {
            sprites.push_back(static_cast<size_t>(EntityRenderer::getCitizenSpriteIndex(job)));
        }
        return sprites;
    }

    Colonize::UnitData base{};
    base.type = static_cast<uint8_t>(unitTypeId);
    base.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    sprites.push_back(static_cast<size_t>(EntityRenderer::getUnitSpriteIndex(base)));

    if (unitType == Colonize::UnitType::Soldier ||
        unitType == Colonize::UnitType::Pioneer ||
        unitType == Colonize::UnitType::Missionary ||
        unitType == Colonize::UnitType::Dragoon ||
        unitType == Colonize::UnitType::Scout) {
        Colonize::UnitData spec = base;
        switch (unitType) {
            case Colonize::UnitType::Soldier:
                spec.profession = static_cast<uint8_t>(Colonize::Profession::VeteranSoldier);
                break;
            case Colonize::UnitType::Pioneer:
                spec.profession = static_cast<uint8_t>(Colonize::Profession::HardyPioneer);
                break;
            case Colonize::UnitType::Missionary:
                spec.profession = static_cast<uint8_t>(Colonize::Profession::JesuitMissionary);
                break;
            case Colonize::UnitType::Dragoon:
                spec.profession = static_cast<uint8_t>(Colonize::Profession::VeteranDragoon);
                break;
            case Colonize::UnitType::Scout:
                spec.profession = static_cast<uint8_t>(Colonize::Profession::SeasonsedScout);
                break;
            default:
                break;
        }
        sprites.push_back(static_cast<size_t>(EntityRenderer::getUnitSpriteIndex(spec)));
    } else if (unitType == Colonize::UnitType::Artillery) {
        Colonize::UnitData damaged = base;
        damaged.setDamaged(true);
        sprites.push_back(static_cast<size_t>(EntityRenderer::getUnitSpriteIndex(damaged)));
    }

    return sprites;
}

std::string ColonizopediaScreen::formatUnitVariationLabel(int unitTypeId, const std::string& unitTitle) const {
    std::string label = unitTitle;
    if (label.empty()) {
        if (const auto* u = _gameData->getUnitByIndex(unitTypeId)) {
            label = u->name;
        }
    }

    const std::string andWord = getLabel(kLabelAnd);
    const auto unitType = static_cast<Colonize::UnitType>(unitTypeId);

    int jobIdx = -1;
    switch (unitType) {
        case Colonize::UnitType::Soldier:    jobIdx = 21; break;
        case Colonize::UnitType::Pioneer:    jobIdx = 20; break;
        case Colonize::UnitType::Missionary: jobIdx = 24; break;
        case Colonize::UnitType::Dragoon:    jobIdx = 23; break;
        case Colonize::UnitType::Scout:      jobIdx = 22; break;
        default: break;
    }

    if (jobIdx >= 0) {
        if (const auto* prof = _gameData->getProfessionByIndex(jobIdx)) {
            const std::string& specTitle = !prof->expertTitle.empty() ? prof->expertTitle : prof->name;
            if (!specTitle.empty()) {
                label += " (" + andWord + " " + specTitle + ")";
            }
        }
    } else if (unitType == Colonize::UnitType::Artillery) {
        const std::string damagedWord = getLabel(kLabelDamaged);
        label += " (" + andWord + " " + damagedWord + " " + label + ")";
    }

    return label;
}

std::string ColonizopediaScreen::formatUnitStatsLine(int unitTypeId) const {
    const auto* unit = _gameData->getUnitByIndex(unitTypeId);
    if (!unit) return "";

    const std::string combatWord = getLabel(kLabelCombat);
    const std::string attackWord = getLabel(kLabelAttack);
    const std::string cargoWord = getLabel(kLabelCargoHolds);
    const std::string movesWord = getLabel(kLabelMoves);
    const std::string veteranWord = getLabel(kLabelVeteran);
    const std::string damagedWord = getLabel(kLabelDamaged);

    std::string line = combatWord + ": " + std::to_string(unit->combat);
    const auto unitType = static_cast<Colonize::UnitType>(unitTypeId);

    if (unitType == Colonize::UnitType::Artillery && unit->attack > unit->combat) {
        const int attackBonus = unit->attack - unit->combat;
        line += "   (" + attackWord + ": +" + std::to_string(attackBonus) +
                " " + damagedWord + ": -2)";
    } else if (unitType == Colonize::UnitType::Soldier || unitType == Colonize::UnitType::Dragoon) {
        const int vetCombat = (unit->attack * 3) / 2;
        line += "   (" + veteranWord + ": " + std::to_string(vetCombat) + ")";
    }

    line += "   " + movesWord + ": " + std::to_string(unit->movement);

    if (unit->cargo > 0) {
        line += "   (" + cargoWord + ": " + std::to_string(unit->cargo) + ")";
    }

    return line;
}

int ColonizopediaScreen::renderUnitShowcase(
    SDL_Renderer* renderer,
    int unitTypeId,
    const std::string& unitTitle,
    int startY
) {
    constexpr int kStartX = 10;
    constexpr int kStepX = 18;
    constexpr int kRowStepY = 20;
    constexpr int kCellSize = 16;
    constexpr int kMaxIconsPerRow = 16;

    const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);
    const auto sprites = getUnitVariationSprites(unitTypeId);

    int col = 0;
    int curY = startY;
    for (size_t spriteIdx : sprites) {
        if (col >= kMaxIconsPerRow) {
            col = 0;
            curY += kRowStepY;
        }
        const int cellX = kStartX + col * kStepX;
        drawSpriteFit(renderer, "ICONS.SS", spriteIdx,
                      SDL_Rect{ cellX, curY, kCellSize, kCellSize }, false, true, true);
        ++col;
    }

    const std::string varLabel = formatUnitVariationLabel(unitTypeId, unitTitle);
    const int labelX = kStartX + col * kStepX + 4;
    drawTextVirtual(varLabel, labelX, curY + 6, textGreen, FontType::Tiny, TextAlign::Left);

    const int statsY = curY + 22;
    const std::string statsLine = formatUnitStatsLine(unitTypeId);
    if (!statsLine.empty()) {
        drawTextVirtual(statsLine, kStartX, statsY, textGreen, FontType::Tiny, TextAlign::Left);
    }

    return statsY + 12;
}

void ColonizopediaScreen::renderArticle(SDL_Renderer* renderer) {
    if (_currentTopicIndex < 0 || _currentTopicIndex >= static_cast<int>(_topics.size())) return;

    const auto& topic = _topics[_currentTopicIndex];
    const SDL_Color pediaGold = getColor(PaletteIndex::PediaGold);
    const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);

    const std::string encyclopediaTitle = getLabel(kLabelEncyclopediaTitle);
    drawTextVirtual(encyclopediaTitle, 160, 5, pediaGold, FontType::Tiny, TextAlign::Center);
    const std::string subTitle = "(" + topic.title + ": " + getCategorySingularLabel(topic.sourceCategory) + ")";
    drawTextVirtual(subTitle, 160, 13, pediaGold, FontType::Tiny, TextAlign::Center);

    int bodyStartY = 82;
    if (topic.sourceCategory == ColonizopediaCategory::Cargo && topic.topicId >= 0) {
        const int nextY = renderCargoProductionRows(renderer, topic.topicId, 34);
        bodyStartY = nextY + 10;
    } else if (topic.sourceCategory == ColonizopediaCategory::Units && topic.topicId >= 0) {
        bodyStartY = renderUnitShowcase(renderer, topic.topicId, topic.title, 30);
    } else {
        SDL_Rect iconBox{ 10, 26, 48, 48 };
        drawWoodenBevelBox(iconBox, false);

        const SDL_Rect iconInner{ 12, 28, 44, 44 };
        const bool allowUpscale = (topic.spriteSheet == "TERRAIN.SS");
        drawSpriteFit(renderer, topic.spriteSheet, topic.spriteIndex, iconInner, allowUpscale, !topic.hasOverlay);
        if (topic.hasOverlay) {
            drawSpriteFit(renderer, topic.overlaySheet, topic.overlaySpriteIndex, iconInner, allowUpscale, false);
        }
    }

    // Article Content lookup from PEDIA.TXT rendered directly on WOODPANL.PIK
    {
        const auto& pedia = _gameData->getPedia();
        if (const auto* entry = pedia.getEntry(topic.entryTag)) {
            const auto paragraphs = buildArticleParagraphs(*entry);
            constexpr int kStartX = 10;
            constexpr int kMaxWidth = 300;
            constexpr int kLineHeight = 8;
            constexpr int kParagraphGap = 6;
            constexpr int kMaxY = 178;

            const int spaceW = measureText(" ", FontType::Tiny);
            int textY = bodyStartY;

            for (size_t pIdx = 0; pIdx < paragraphs.size() && textY < kMaxY; ++pIdx) {
                const auto& block = paragraphs[pIdx];
                if (block.extraGapBefore) {
                    textY += kParagraphGap;
                    if (textY >= kMaxY) break;
                }

                const auto& para = block.tokens;
                std::vector<std::vector<StyledToken>> wrappedLines;
                std::vector<StyledToken> currentLine;
                int currentW = 0;

                // Group indivisible token runs (e.g. "{100%}" + ".") so punctuation doesn't wrap alone
                size_t tIdx = 0;
                while (tIdx < para.size()) {
                    size_t clusterEnd = tIdx + 1;
                    while (clusterEnd < para.size() && !para[clusterEnd].spaceBefore) {
                        ++clusterEnd;
                    }

                    int clusterW = 0;
                    for (size_t k = tIdx; k < clusterEnd; ++k) {
                        clusterW += measureText(para[k].text, FontType::Tiny);
                    }
                    const int leadingSpace = (!currentLine.empty() && para[tIdx].spaceBefore) ? spaceW : 0;

                    if (!currentLine.empty() && currentW + leadingSpace + clusterW > kMaxWidth) {
                        wrappedLines.push_back(std::move(currentLine));
                        currentLine.clear();
                        currentW = 0;
                    }

                    if (!currentLine.empty() && para[tIdx].spaceBefore) {
                        currentW += spaceW;
                    }
                    for (size_t k = tIdx; k < clusterEnd; ++k) {
                        StyledToken tok = para[k];
                        if (currentLine.empty()) tok.spaceBefore = false;
                        currentLine.push_back(std::move(tok));
                    }
                    currentW += clusterW;
                    tIdx = clusterEnd;
                }
                if (!currentLine.empty()) {
                    wrappedLines.push_back(std::move(currentLine));
                }

                for (const auto& lineTokens : wrappedLines) {
                    if (textY >= kMaxY) break;
                    int curX = kStartX;
                    size_t i = 0;
                    while (i < lineTokens.size()) {
                        if (i > 0 && lineTokens[i].spaceBefore) {
                            curX += spaceW;
                        }
                        const bool emph = lineTokens[i].emphasized;
                        std::string runText = lineTokens[i].text;
                        ++i;
                        while (i < lineTokens.size() && lineTokens[i].emphasized == emph) {
                            if (lineTokens[i].spaceBefore) {
                                runText += ' ';
                            }
                            runText += lineTokens[i].text;
                            ++i;
                        }
                        drawTextVirtual(runText, curX, textY, emph ? pediaGold : textGreen, FontType::Tiny, TextAlign::Left);
                        curX += measureText(runText, FontType::Tiny);
                    }
                    textY += kLineHeight;
                }
            }
        }
    }

    // Navigation Buttons at bottom
    const bool okPressed = isButtonPressed(PressedButton::ArticleBack);
    const int okOffset = okPressed ? 1 : 0;
    drawWoodenBevelBox(kArticleBackBtnRect, okPressed);
    const std::string okStr = getLabel(kLabelOk);
    drawTextVirtual(okStr, kArticleBackBtnRect.x + kArticleBackBtnRect.w / 2 + okOffset,
                    getCenteredTinyTextY(kArticleBackBtnRect, okPressed),
                    textGreen, FontType::Tiny, TextAlign::Center);

    char navBuf[48];
    std::snprintf(navBuf, sizeof(navBuf), "< %d / %d >", _currentTopicIndex + 1, static_cast<int>(_topics.size()));
    drawTextVirtual(navBuf, 160, getCenteredTinyTextY(kArticleBackBtnRect, false),
                    pediaGold, FontType::Tiny, TextAlign::Center);

    const bool exitPressed = isButtonPressed(PressedButton::ArticleExit);
    const int exitOffset = exitPressed ? 1 : 0;
    drawWoodenBevelBox(kArticleExitBtnRect, exitPressed);
    const std::string exitStr = getLabel(kLabelExit);
    drawTextVirtual(exitStr, kArticleExitBtnRect.x + kArticleExitBtnRect.w / 2 + exitOffset,
                    getCenteredTinyTextY(kArticleExitBtnRect, exitPressed),
                    pediaGold, FontType::Tiny, TextAlign::Center);
}

} // namespace Viceroy
