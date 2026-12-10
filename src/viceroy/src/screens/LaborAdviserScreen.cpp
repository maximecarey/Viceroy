#include "screens/LaborAdviserScreen.h"
#include "managers/AssetManager.h"
#include "rendering/EntityRenderer.h"
#include "rendering/RenderUtils.h"
#include <algorithm>

namespace Viceroy {

static const LaborAdviserScreen::ProfessionEntry kEntries[26] = {
    // Column 0: Outdoor & Basic extractors (8 rows)
    {  0, 0, 0 }, // Expert Farmers
    {  1, 0, 1 }, // Master Sugar Planters
    {  2, 0, 2 }, // Master Tobacco Planters
    {  3, 0, 3 }, // Master Cotton Planters
    {  4, 0, 4 }, // Expert Fur Trappers
    {  5, 0, 5 }, // Expert Lumberjacks
    {  6, 0, 6 }, // Expert Ore Miners
    {  7, 0, 7 }, // Expert Silver Miners

    // Column 1: Indoor craftsmen & Manufacturing (9 rows)
    {  8, 1, 0 }, // Expert Fishermen
    {  9, 1, 1 }, // Master Distiller
    { 10, 1, 2 }, // Master Tobacconists
    { 11, 1, 3 }, // Master Weavers
    { 12, 1, 4 }, // Master Fur Traders
    { 13, 1, 5 }, // Master Carpenters
    { 14, 1, 6 }, // Master Blacksmiths
    { 15, 1, 7 }, // Master Gunsmiths
    { 16, 1, 8 }, // Firebrand Preachers

    // Column 2: Civic, Military, Social & Unskilled (9 rows)
    { 17, 2, 0 }, // Elder Statesmen
    { 20, 2, 1 }, // Hardy Pioneers
    { 21, 2, 2 }, // Veteran Soldiers
    { 22, 2, 3 }, // Seasoned Scouts
    { 24, 2, 4 }, // Jesuit Missionaries
    { 25, 2, 5 }, // Indentured Servants
    { 26, 2, 6 }, // Petty Criminals
    { 27, 2, 7 }, // Indian Converts
    { 19, 2, 8 }  // Free Colonists (profession 19 and 28)
};

LaborAdviserScreen::LaborAdviserScreen(
    const GameState& gameState,
    const Colonize::GameData* gameData,
    ZoomToColonyCallback onZoomToColony,
    ZoomToUnitCallback onZoomToUnit
)
    : _gameState(gameState)
    , _gameData(gameData)
    , _onZoomToColony(std::move(onZoomToColony))
    , _onZoomToUnit(std::move(onZoomToUnit)) {}

const Colonize::GameData* LaborAdviserScreen::getEffectiveGameData() const {
    if (_gameData) return _gameData;
    return getGameData().get();
}

std::string LaborAdviserScreen::getLabel(const std::string& section, size_t index, const std::string& fallback) const {
    if (getLabelManager()) {
        std::string s = getLabelManager()->getLabel(section, index);
        if (!s.empty()) return s;
    }
    const auto* gd = getEffectiveGameData();
    if (gd) {
        const auto* entry = gd->getLabels().getEntry(section);
        if (entry) {
            size_t cleanIdx = 0;
            for (const auto& line : entry->lines) {
                std::string s = line.getPlainText();
                if (!s.empty() && s[0] == ';') continue;
                if (cleanIdx == index) return s;
                cleanIdx++;
            }
        }
    }
    return fallback;
}

void LaborAdviserScreen::gatherLaborData() {
    for (int i = 0; i < 32; ++i) {
        _locationsByProfession[i].clear();
        _colonyBreakdown[i].clear();
        _countsByProfession[i] = 0;
        _europeCounts[i] = 0;
        _mapboardCounts[i] = 0;
        _colonyTotalCounts[i] = 0;
    }

    const int humanNation = _gameState.getHumanPlayerIndex();
    if (humanNation < 0) return;

    // 1. Colonists inside human colonies
    const auto& colonies = _gameState.getColonies();
    for (size_t cIdx = 0; cIdx < colonies.size(); ++cIdx) {
        const auto& col = colonies[cIdx];
        if (col.nation != static_cast<uint8_t>(humanNation)) continue;

        int colProfCounts[32]{};
        for (int i = 0; i < static_cast<int>(col.population); ++i) {
            uint8_t prof = col.profession[i];
            if (prof == 28) prof = 19; // Map variant Free Colonist 28 to standard 19
            if (prof < 32) {
                colProfCounts[prof]++;
            }
        }

        for (int p = 0; p < 32; ++p) {
            if (colProfCounts[p] > 0) {
                _countsByProfession[p] += colProfCounts[p];
                _colonyTotalCounts[p] += colProfCounts[p];
                _colonyBreakdown[p].push_back({ static_cast<int>(cIdx), colProfCounts[p] });

                ColonistLocation loc;
                loc.type = ColonistLocation::Type::InColony;
                loc.colonyIndex = static_cast<int>(cIdx);
                loc.displayName = getLabel("MISC", 55, "In Colonies") + ": " + std::string(col.name);
                _locationsByProfession[p].push_back(loc);
            }
        }
    }

    // 2. Units on world map or in Europe transit/docks
    const auto& units = _gameState.getUnits();
    for (size_t uIdx = 0; uIdx < units.size(); ++uIdx) {
        const auto& u = units[uIdx];
        if (u.owner != static_cast<uint8_t>(humanNation)) continue;

        bool isColonistUnit = (
            u.type == static_cast<uint8_t>(Colonize::UnitType::Colonist) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::Pioneer) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::Soldier) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::Scout) ||
            u.type == static_cast<uint8_t>(Colonize::UnitType::Missionary)
        );
        if (!isColonistUnit) continue;

        uint8_t prof = u.profession;
        if (prof == 28) prof = 19;
        if (prof < 32) {
            _countsByProfession[prof]++;
            ColonistLocation loc;
            loc.unitIndex = static_cast<int>(uIdx);

            if (u.isInEuropeOrTransit()) {
                _europeCounts[prof]++;
                loc.type = ColonistLocation::Type::InEurope;
                loc.displayName = getLabel("MISC", 53, "Off Mapboard (Europe)");
            } else {
                _mapboardCounts[prof]++;
                loc.type = ColonistLocation::Type::OnMap;
                loc.displayName = getLabel("MISC", 54, "On Mapboard") + " (" + std::to_string(u.x) + "," + std::to_string(u.y) + ")";
            }
            _locationsByProfession[prof].push_back(loc);
        }
    }
}

void LaborAdviserScreen::setSelectedProfession(int prof) {
    _selectedProfession = prof;
    updateDetailClickAreas(prof);
}

void LaborAdviserScreen::updateDetailClickAreas(int prof) {
    _detailColonyClickAreas.clear();
    if (prof < 0 || prof >= 32) return;

    const auto& colonies = _gameState.getColonies();
    const auto& breakdown = _colonyBreakdown[prof];
    for (size_t i = 0; i < breakdown.size(); ++i) {
        int col = static_cast<int>(i % 3);
        int row = static_cast<int>(i / 3);
        int xCol = 2 + col * 105;
        int yRow = 65 + row * 9;

        int cIdx = breakdown[i].colonyIndex;
        std::string colName = (cIdx >= 0 && cIdx < static_cast<int>(colonies.size()))
                              ? colonies[cIdx].name : "Colony";
        std::string text = colName + ": " + std::to_string(breakdown[i].count);

        int textW = measureText(text, FontType::Tiny);
        if (textW <= 0) {
            textW = static_cast<int>(text.length()) * 5;
        }
        _detailColonyClickAreas.push_back({ {xCol, yRow, textW, 8}, cIdx });
    }
}

void LaborAdviserScreen::onEnter() {
    Screen::onEnter();
    setSelectedProfession(-1);
    setBackgroundPicture("REPORT4.PIK");
    gatherLaborData();
}

bool LaborAdviserScreen::handleMouseClick(int vx, int vy) {
    // 1. Check OK Button at bottom right (286, 184, 30, 14)
    if (vx >= 286 && vx <= 316 && vy >= 184 && vy <= 198) {
        if (_selectedProfession >= 0) {
            setSelectedProfession(-1); // Return to main report
        } else {
            _selectedProfession = -2; // Exit screen
        }
        return true;
    }

    if (_selectedProfession >= 0) {
        // Detail Mode:
        // A. Check Colony click areas
        for (const auto& area : _detailColonyClickAreas) {
            if (vx >= area.rect.x && vx <= area.rect.x + area.rect.w &&
                vy >= area.rect.y && vy <= area.rect.y + area.rect.h) {
                if (_onZoomToColony) {
                    _onZoomToColony(area.colonyIndex);
                }
                _selectedProfession = -2; // Exit screen to colony
                return true;
            }
        }

        // B. Check "On Mapboard" zoom area (y=31..38, x=160..265)
        uint8_t prof = static_cast<uint8_t>(_selectedProfession);
        if (prof < 32 && _mapboardCounts[prof] > 0) {
            if (vx >= 160 && vx <= 265 && vy >= 31 && vy <= 38) {
                for (const auto& loc : _locationsByProfession[prof]) {
                    if (loc.type == ColonistLocation::Type::OnMap && _onZoomToUnit && loc.unitIndex >= 0) {
                        _onZoomToUnit(loc.unitIndex);
                        _selectedProfession = -2; // Exit screen to unit
                        return true;
                    }
                }
            }
        }
        return false;
    }

    // Main Mode: Check click on profession items (icon + text + count entire rectangle)
    static const int kSpriteStartX[3] = { 4, 109, 214 };

    for (const auto& entry : kEntries) {
        int colX = kSpriteStartX[entry.col] - 2;
        int yRow = 26 + entry.row * 18 - 2;

        if (vx >= colX && vx < colX + 104 && vy >= yRow && vy < yRow + 18) {
            setSelectedProfession(entry.professionId);
            return true;
        }
    }

    return false;
}

ScreenResult LaborAdviserScreen::handleEvent(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        if (_selectedProfession >= 0) {
            if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE || key == SDLK_F4) {
                _selectedProfession = -1; // Return to main report
                return ScreenResult::Continue;
            }
        } else {
            if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE || key == SDLK_F4) {
                return ScreenResult::PopScreen;
            }
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        float sx = getScaleX();
        float sy = getScaleY();
        int vx = (sx > 0.0f) ? static_cast<int>(event.button.x / sx) : event.button.x;
        int vy = (sy > 0.0f) ? static_cast<int>(event.button.y / sy) : event.button.y;

        if (handleMouseClick(vx, vy)) {
            if (_selectedProfession == -2) {
                return ScreenResult::PopScreen;
            }
            return ScreenResult::Continue;
        }
    }

    return ScreenResult::Continue;
}

void LaborAdviserScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    if (_selectedProfession < 0) {
        renderMain(renderer);
    } else {
        renderDetail(renderer);
    }
}

void LaborAdviserScreen::renderMain(SDL_Renderer* renderer) {
    float sx = getScaleX();
    float sy = getScaleY();
    const auto* gd = getEffectiveGameData();

    // 1. Title: "LABOR ADVISER REPORT" (LABELS.TXT @MISC index 49) centered at (160, 5)
    std::string title = getLabel("MISC", 49, "LABOR ADVISER REPORT");
    drawTextVirtual(renderer, title, 160, 5, getColor(PaletteIndex::LightBeige), FontType::Tiny, TextAlign::Center);

    // 2. Subtitle: "(Click on item to zoom)" (LABELS.TXT @MISC index 56) centered at (160, 12)
    std::string subtitle = getLabel("MISC", 56, "(Click on item to zoom)");
    drawTextVirtual(renderer, subtitle, 160, 12, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Center);

    // 3. Render 3 Columns of Professions
    static const int kTextStartX[3] = { 14, 119, 224 };
    static const int kSpriteStartX[3] = { 4, 109, 214 };

    for (const auto& entry : kEntries) {
        uint8_t prof = entry.professionId;
        int xText = kTextStartX[entry.col];
        int xSprite = kSpriteStartX[entry.col];
        int yRow = 26 + entry.row * 18;

        // Citizen sprite with authentic drop shadow (offset 2) and top-aligned with font (-2px)
        int spriteIdx = EntityRenderer::getCitizenSpriteIndex(prof);
        drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, xSprite, yRow - 2, 2, sx, sy);

        // Profession title from GAME.TXT / NAMES.TXT @JOB expertTitle
        std::string name;
        if (gd && prof < gd->getProfessions().size()) {
            name = gd->getProfessions()[prof].expertTitle;
        }
        if (name.empty()) {
            name = "Profession " + std::to_string(prof);
        }

        drawTextVirtual(renderer, name, xText, yRow, getColor(PaletteIndex::BrightYellow), FontType::Tiny);

        // Count number centered below the title text
        int textW = measureText(name, FontType::Tiny);
        int numX = xText + textW / 2;
        int numY = yRow + 7;
        int count = (prof < 32) ? _countsByProfession[prof] : 0;
        drawTextVirtual(renderer, std::to_string(count), numX, numY, getColor(PaletteIndex::LightBeige), FontType::Tiny, TextAlign::Center);
    }

    // 4. OK Button at bottom right (LABELS.TXT @MISC index 46)
    SDL_Rect okRect = {286, 184, 30, 14};
    drawStrokedRect(okRect, getColor(PaletteIndex::DarkRed), 1, true);
    drawTextVirtual(renderer, getLabel("MISC", 46, "OK"), 301, 188, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Center);
}

void LaborAdviserScreen::renderDetail(SDL_Renderer* renderer) {
    float sx = getScaleX();
    float sy = getScaleY();
    const auto* gd = getEffectiveGameData();
    uint8_t prof = static_cast<uint8_t>(_selectedProfession);

    std::string profTitle;
    if (gd && prof < gd->getProfessions().size()) {
        profTitle = gd->getProfessions()[prof].expertTitle;
    }
    if (profTitle.empty()) {
        profTitle = "Profession " + std::to_string(prof);
    }

    // 1. Title: "LABOR ADVISER REPORT" (LABELS.TXT @MISC index 49) centered at (160, 5)
    std::string title = getLabel("MISC", 49, "LABOR ADVISER REPORT");
    drawTextVirtual(renderer, title, 160, 5, getColor(PaletteIndex::LightBeige), FontType::Tiny, TextAlign::Center);

    // 2. Subtitle: "({PROFESSION})" centered at (160, 12)
    std::string subtitle = "(" + profTitle + ")";
    drawTextVirtual(renderer, subtitle, 160, 12, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Center);

    // 3. Left Section: Citizen icon and "{PROFESSION}: {TOTAL}"
    int spriteIdx = EntityRenderer::getCitizenSpriteIndex(prof);
    drawSpriteShadow(renderer, "ICONS.SS", spriteIdx, 4, 24, 2, sx, sy);

    int totalCount = (prof < 32) ? _countsByProfession[prof] : 0;
    std::string leftText = profTitle + ": " + std::to_string(totalCount);
    drawTextVirtual(renderer, leftText, 14, 30, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Left);

    // 4. Right Section: Off Mapboard, On Mapboard, In Colonies
    std::string offMapLabel = getLabel("MISC", 53, "Off Mapboard (Europe)") + ":";
    std::string onMapLabel = getLabel("MISC", 54, "On Mapboard") + ":";
    std::string inColoniesLabel = getLabel("MISC", 55, "In Colonies") + ":";

    int offMapCount = (prof < 32) ? _europeCounts[prof] : 0;
    int onMapCount = (prof < 32) ? _mapboardCounts[prof] : 0;
    int inColCount = (prof < 32) ? _colonyTotalCounts[prof] : 0;

    drawTextVirtual(renderer, offMapLabel, 160, 25, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Left);
    drawTextVirtual(renderer, std::to_string(offMapCount), 258, 25, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Right);

    drawTextVirtual(renderer, onMapLabel, 160, 32, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Left);
    drawTextVirtual(renderer, std::to_string(onMapCount), 258, 32, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Right);

    drawTextVirtual(renderer, inColoniesLabel, 160, 39, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Left);
    drawTextVirtual(renderer, std::to_string(inColCount), 258, 39, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Right);

    // 5. Bottom Section: Per-colony breakdown (3 columns, starting at y=65)
    _detailColonyClickAreas.clear();
    const auto& colonies = _gameState.getColonies();
    if (prof < 32) {
        const auto& breakdown = _colonyBreakdown[prof];
        for (size_t i = 0; i < breakdown.size(); ++i) {
            int col = static_cast<int>(i % 3);
            int row = static_cast<int>(i / 3);
            int xCol = 2 + col * 105;
            int yRow = 65 + row * 9;

            int cIdx = breakdown[i].colonyIndex;
            std::string colName = (cIdx >= 0 && cIdx < static_cast<int>(colonies.size()))
                                  ? colonies[cIdx].name : "Colony";
            std::string text = colName + ": " + std::to_string(breakdown[i].count);

            drawTextVirtual(renderer, text, xCol, yRow, getColor(PaletteIndex::LightBeige), FontType::Tiny, TextAlign::Left);

            int textW = measureText(text, FontType::Tiny);
            _detailColonyClickAreas.push_back({ {xCol, yRow, textW, 8}, cIdx });
        }
    }

    // 6. OK Button at bottom right (LABELS.TXT @MISC index 46)
    SDL_Rect okRect = {286, 184, 30, 14};
    drawStrokedRect(okRect, getColor(PaletteIndex::DarkRed), 1, true);
    drawTextVirtual(renderer, getLabel("MISC", 46, "OK"), 301, 188, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Center);
}

} // namespace Viceroy
