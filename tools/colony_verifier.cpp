#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>
#include <memory>
#include <algorithm>
#include <cctype>

#include <SDL2/SDL.h>

#include "SaveGameLoader.h"
#include "GameState.h"
#include "game/MovementSystem.h"
#include "screens/ColonyScreen.h"
#include "Screen.h"
#include "models/Colony.h"
#include "managers/AssetManager.h"
#include "managers/FontManager.h"
#include "colonize/GameData.h"
#include "game/ClientConfig.h"
#include "rendering/DialogRenderer.h"

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../src/viewer/src/stb_image_write.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace fs = std::filesystem;

static std::string sanitizeFilename(const std::string& name) {
    std::string s;
    for (char c : name) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            s.push_back(std::tolower(static_cast<unsigned char>(c)));
        } else if (c == ' ' || c == '-' || c == '_') {
            if (!s.empty() && s.back() != '_') {
                s.push_back('_');
            }
        }
    }
    while (!s.empty() && s.back() == '_') s.pop_back();
    return s.empty() ? "colony" : s;
}

static bool saveSurfaceToPng(SDL_Surface* surface, const std::string& path) {
    if (!surface) return false;
    SDL_Surface* converted = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0);
    if (!converted) return false;
    std::error_code ec;
    fs::create_directories(fs::path(path).parent_path(), ec);
    int res = stbi_write_png(path.c_str(), converted->w, converted->h, 4, converted->pixels, converted->pitch);
    SDL_FreeSurface(converted);
    return res != 0;
}

struct ColonyInfo {
    int saveIndex;
    int colonyIndex;
    std::string name;
    int x;
    int y;
    int population;
    int nation;
    std::string cleanName;
};

static std::vector<ColonyInfo> getHumanColonies(int saveIndex, const std::string& assetsDir) {
    std::vector<ColonyInfo> result;
    char filename[64];
    std::snprintf(filename, sizeof(filename), "COLONY%02d.SAV", saveIndex);
    fs::path savePath = fs::path(assetsDir) / filename;
    if (!fs::exists(savePath)) {
        return result;
    }

    auto loadResult = Viceroy::loadSaveGameFromFile(savePath.string());
    if (loadResult.status != Viceroy::LoadSaveGameStatus::Success || !loadResult.gameState) {
        return result;
    }

    auto* state = loadResult.gameState.get();
    int humanNation = -1;
    for (int n = 0; n < 4; ++n) {
        if (state->getPlayerControl(n) == Colonize::PlayerControl::Human) {
            humanNation = n;
            break;
        }
    }
    if (humanNation < 0) return result;

    const auto& colonies = state->getColonies();
    for (size_t i = 0; i < colonies.size(); ++i) {
        const auto& c = colonies[i];
        if (c.nation == humanNation && c.population > 0) {
            std::string cname = c.name;
            result.push_back({
                saveIndex,
                static_cast<int>(i),
                cname,
                c.x,
                c.y,
                c.population,
                c.nation,
                sanitizeFilename(cname)
            });
        }
    }
    return result;
}

static bool renderColony(int saveIndex, int colonyIndex, const std::string& assetsDir, const std::string& outPng, int layoutOverride = -1, int /*warehouseOverride*/ = -1, int numbersOverride = -1, int clearTileIdx = -1, int moveColonistToCarpenter = -1, int barrierDialogCitizen = -1, int removeColonistToMapIdx = -1) {
    char filename[64];
    std::snprintf(filename, sizeof(filename), "COLONY%02d.SAV", saveIndex);
    fs::path savePath = fs::path(assetsDir) / filename;
    if (!fs::exists(savePath)) {
        std::cerr << "Save file not found: " << savePath << "\n";
        return false;
    }

    auto gameData = std::make_shared<Colonize::GameData>();
    if (!gameData->load(assetsDir)) {
        std::cerr << "Failed to load GameData from " << assetsDir << "\n";
        return false;
    }

    auto loadResult = Viceroy::loadSaveGameFromFile(savePath.string());
    if (loadResult.status != Viceroy::LoadSaveGameStatus::Success || !loadResult.gameState) {
        std::cerr << "Failed to load save file: " << savePath << "\n";
        return false;
    }
    loadResult.gameState->setGameData(gameData.get());

    if (removeColonistToMapIdx >= 0 && colonyIndex >= 0 && colonyIndex < static_cast<int>(loadResult.gameState->getColonies().size())) {
        auto& col = loadResult.gameState->getColonies()[colonyIndex];
        Viceroy::Colony::removeColonistToMap(col, *loadResult.gameState, removeColonistToMapIdx);
    }

    if (clearTileIdx >= 0 && clearTileIdx < 8 && colonyIndex >= 0 && colonyIndex < static_cast<int>(loadResult.gameState->getColonies().size())) {
        loadResult.gameState->getColonies()[colonyIndex].tiles[clearTileIdx] = -1;
    }
    if (moveColonistToCarpenter >= 0 && colonyIndex >= 0 && colonyIndex < static_cast<int>(loadResult.gameState->getColonies().size())) {
        auto& col = loadResult.gameState->getColonies()[colonyIndex];
        int citIdx = moveColonistToCarpenter;
        if (citIdx < col.population) {
            for (int t = 0; t < 8; ++t) {
                if (col.tiles[t] == citIdx) col.tiles[t] = -1;
            }
            col.occupation[citIdx] = 13; // Carpenter
        }
    }

    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
    if (!surface) {
        std::cerr << "Failed to create SDL surface\n";
        return false;
    }
    SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
    if (!renderer) {
        std::cerr << "Failed to create SDL renderer\n";
        SDL_FreeSurface(surface);
        return false;
    }

    auto fontManager = std::make_shared<Viceroy::FontManager>();
    fontManager->setAssetsPath(assetsDir);
    fontManager->loadDefaultPalette();
    fontManager->loadStandardFonts();

    Viceroy::AssetManager assetManager;
    assetManager.initialize(renderer, assetsDir);
    assetManager.setDefaultPalette(fontManager->getPalette());

    Viceroy::DialogRenderer dialogRenderer(renderer, 320, 200);
    dialogRenderer.setFontManager(fontManager);
    dialogRenderer.setPalette(fontManager->getPalette());
    dialogRenderer.setGameData(gameData.get());

    Viceroy::ScreenManager screenManager;
    screenManager.setRenderer(renderer);
    screenManager.setAssetManager(&assetManager);
    screenManager.setFontManager(fontManager);
    screenManager.setGameData(gameData);
    screenManager.setPalette(fontManager->getPalette());
    screenManager.setDialogRenderer(&dialogRenderer);

    auto colonyScreen = std::make_unique<Viceroy::ColonyScreen>(loadResult.gameState.get(), colonyIndex);
    if (layoutOverride >= 0) {
        colonyScreen->setLayoutOverride(layoutOverride);
    }
    if (numbersOverride >= 0) {
        colonyScreen->setAlwaysShowNumbers(numbersOverride == 1);
    }
    screenManager.pushScreen(std::move(colonyScreen));
    screenManager.applyPendingTransitions();

    if (barrierDialogCitizen >= 0) {
        auto* cs = dynamic_cast<Viceroy::ColonyScreen*>(screenManager.getCurrentScreen());
        if (cs) {
            cs->openBarrierProfessionDialog(barrierDialogCitizen);
        }
    }

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    screenManager.render(renderer);
    SDL_RenderPresent(renderer);

    bool ok = saveSurfaceToPng(surface, outPng);

    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
    return ok;
}

int main(int argc, char* argv[]) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    std::string assetsDir;
    std::vector<std::string> positionalArgs;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg.rfind("--assets=", 0) == 0) {
            assetsDir = arg.substr(9);
        } else if (arg == "--assets" && i + 1 < argc) {
            assetsDir = argv[++i];
        } else {
            positionalArgs.push_back(arg);
        }
    }
    if (assetsDir.empty()) {
        assetsDir = Viceroy::ClientConfig::loadDefaultAssetsPath();
    }

    std::string mode = positionalArgs.empty() ? "--list" : positionalArgs[0];

    if (mode == "--help" || mode == "-h") {
        std::cout << "Usage: colony_verifier [MODE] [--assets=<dir>] [OPTIONS...]\n"
                  << "Modes:\n"
                  << "  --list                 List all human colonies in COLONY00..07.SAV\n"
                  << "  --json                 Output colony list in JSON format\n"
                  << "  --render-all [out_dir] Render all human colonies to PNG in out_dir\n"
                  << "  --render <save> <idx> <out_png> Render specific colony\n";
        SDL_Quit();
        return 0;
    }

    if (assetsDir.empty() || !fs::is_directory(assetsDir)) {
        std::cerr << "Assets directory not configured or not found. Set [paths] assets_path in viceroy.cfg, VICEROY_ASSETS_PATH, or pass --assets=<dir>.\n";
        SDL_Quit();
        return 1;
    }

    if (mode == "--list" || mode == "--json") {
        bool isJson = (mode == "--json");
        if (isJson) std::cout << "[\n";
        bool first = true;
        int totalColonies = 0;

        for (int s = 0; s <= 7; ++s) {
            auto cols = getHumanColonies(s, assetsDir);
            for (const auto& c : cols) {
                totalColonies++;
                if (isJson) {
                    if (!first) std::cout << ",\n";
                    first = false;
                    std::cout << "  {\n"
                              << "    \"saveIndex\": " << c.saveIndex << ",\n"
                              << "    \"colonyIndex\": " << c.colonyIndex << ",\n"
                              << "    \"name\": \"" << c.name << "\",\n"
                              << "    \"cleanName\": \"" << c.cleanName << "\",\n"
                              << "    \"x\": " << c.x << ",\n"
                              << "    \"y\": " << c.y << ",\n"
                              << "    \"nation\": " << c.nation << ",\n"
                              << "    \"population\": " << c.population << "\n"
                              << "  }";
                } else {
                    std::cout << "Save " << s << " | Colony #" << c.colonyIndex 
                              << ": \"" << c.name << "\" at (" << c.x << "," << c.y 
                              << ") Pop=" << c.population << " Nation=" << c.nation << "\n";
                }
            }
        }
        if (isJson) {
            std::cout << "\n]\n";
        } else {
            std::cout << "Total human colonies found: " << totalColonies << "\n";
        }
        SDL_Quit();
        return 0;
    }

    if (mode == "--render-all") {
        std::string outDir = "scratch/comparisons";
        if (positionalArgs.size() > 1) {
            outDir = positionalArgs[1];
        }
        int numbersOverride = (positionalArgs.size() > 2) ? std::stoi(positionalArgs[2]) : -1;
        fs::create_directories(outDir);

        int rendered = 0;
        for (int s = 0; s <= 7; ++s) {
            auto cols = getHumanColonies(s, assetsDir);
            for (const auto& c : cols) {
                char outPath[256];
                std::snprintf(outPath, sizeof(outPath), "%s/viceroy_colony_%02d_%s.png", 
                              outDir.c_str(), s, c.cleanName.c_str());
                std::cout << "Rendering Save " << s << " " << c.name << " -> " << outPath << "... ";
                if (renderColony(s, c.colonyIndex, assetsDir, outPath, -1, -1, numbersOverride)) {
                    std::cout << "OK\n";
                    rendered++;
                } else {
                    std::cout << "FAILED\n";
                }
            }
        }
        std::cout << "Done! Rendered " << rendered << " colonies.\n";
        SDL_Quit();
        return 0;
    }

    if (mode == "--dump") {
        if (positionalArgs.size() < 3) {
            std::cerr << "Usage: colony_verifier --dump <save_idx> <colony_idx>\n";
            SDL_Quit();
            return 1;
        }
        int saveIdx = std::stoi(positionalArgs[1]);
        int colIdx = std::stoi(positionalArgs[2]);
        char filename[64];
        std::snprintf(filename, sizeof(filename), "COLONY%02d.SAV", saveIdx);
        fs::path savePath = fs::path(assetsDir) / filename;
        auto gameData = std::make_shared<Colonize::GameData>();
        gameData->load(assetsDir);
        auto loadResult = Viceroy::loadSaveGameFromFile(savePath.string());
        if (loadResult.status != Viceroy::LoadSaveGameStatus::Success || !loadResult.gameState) {
            std::cerr << "Failed to load save file\n";
            SDL_Quit();
            return 1;
        }
        loadResult.gameState->setGameData(gameData.get());

        const auto& c = loadResult.gameState->getColonies()[colIdx];
        std::cout << "Colony: " << c.name << " at (" << (int)c.x << "," << (int)c.y << ") Pop=" << (int)c.population
                  << " layoutIndex=" << (int)c.layoutIndex
                  << " statusFlags=" << (int)c.statusFlags
                  << " aiColonyFlags=" << (int)c.aiColonyFlags
                  << " aiGarrisonNeeded=" << (int)c.aiGarrisonNeeded << "\n";
        std::cout << "Buildings:\n";
        std::cout << "  townHall: " << (int)c.buildings.townHall << "\n";
        std::cout << "  furTradersHouse: " << (int)c.buildings.furTradersHouse << "\n";
        std::cout << "  carpentersShop: " << (int)c.buildings.carpentersShop << "\n";
        std::cout << "  church: " << (int)c.buildings.church << "\n";
        std::cout << "  stockade: " << (int)c.buildings.stockade << "\n";
        std::cout << "  blacksmithsHouse: " << (int)c.buildings.blacksmithsHouse << "\n";
        std::cout << "  warehouse: " << (int)c.buildings.warehouse << "\n";
        std::cout << "  armory: " << (int)c.buildings.armory << "\n";
        std::cout << "Stock: ";
        for (int i = 0; i < 16; ++i) {
            std::cout << (int)c.stock[i] << " ";
        }
        std::cout << "\n";
        std::cout << "Workers:\n";
        for (int i = 0; i < c.population; ++i) {
            std::cout << "  Worker " << i << ": prof=" << (int)c.profession[i] << " occ=" << (int)c.occupation[i] << "\n";
        }
        std::cout << "Surrounding 3x3 tiles:\n";
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int tx = c.x + dx;
                int ty = c.y + dy;
                auto l0 = loadResult.gameState->getTile(0, tx, ty);
                auto l1 = loadResult.gameState->getTile(1, tx, ty);
                auto l2 = loadResult.gameState->getTile(2, tx, ty);
                std::cout << "  (" << tx << "," << ty << ") [dx=" << dx << ",dy=" << dy << "]: "
                          << "L0=0x" << std::hex << (int)l0.full << " "
                          << "L1=0x" << (int)l1.full << " "
                          << "L2=0x" << (int)l2.full << std::dec << "\n";
            }
        }
        std::cout << "Tiles:\n";
        Viceroy::Colony colonyModel(const_cast<Colonize::ColonyData&>(c), *loadResult.gameState, gameData.get());
        for (int t = 0; t < 8; ++t) {
            int w = (int)c.tiles[t];
            std::cout << "  Tile " << t << ": worker=" << w;
            if (w >= 0) {
                auto y = colonyModel.calculateWorkedTileYield(t);
                std::cout << " yield=" << y.count << " cargo=" << (int)y.cargo;
            }
            std::cout << "\n";
        }
        auto center = colonyModel.calculateCenterTileYield();
        std::cout << "Center yields: ";
        for (const auto& cy : center) {
            std::cout << cy.count << " (cargo=" << (int)cy.cargo << ") ";
        }
        std::cout << "\n";
        std::cout << "Turn production:\n";
        auto prod = colonyModel.calculateTurnProduction();
        for (size_t p = 0; p < prod.size(); ++p) {
            if (prod[p] > 0) {
                std::cout << "  Cargo " << p << ": " << prod[p] << "\n";
            }
        }
        std::cout << "Bells: " << colonyModel.calculateBellProduction() << "\n";
        std::cout << "Crosses: " << colonyModel.getBuildingProduction(16) << "\n";
        std::cout << "Hammers: " << colonyModel.getBuildingProduction(14) << "\n";
        std::cout << "Coats: " << colonyModel.getBuildingProduction(12) << "\n";
        std::cout << "Units at colony:\n";
        const auto& units = loadResult.gameState->getUnits();
        for (size_t u = 0; u < units.size(); ++u) {
            if (units[u].type != 0xFF && units[u].x == c.x && units[u].y == c.y) {
                std::cout << "  Unit " << u << ": type=" << (int)units[u].type << " owner=" << (int)units[u].owner << " order=" << (int)units[u].order << "\n";
            }
        }
        SDL_Quit();
        return 0;
    }

    if (mode == "--render-remove-to-map") {
        if (positionalArgs.size() < 5) {
            std::cerr << "Usage: colony_verifier --render-remove-to-map <save_idx> <colony_idx> <citizen_idx> <out_png>\n";
            SDL_Quit();
            return 1;
        }
        int saveIdx = std::stoi(positionalArgs[1]);
        int colIdx = std::stoi(positionalArgs[2]);
        int citizenIdx = std::stoi(positionalArgs[3]);
        std::string outPng = positionalArgs[4];
        if (renderColony(saveIdx, colIdx, assetsDir, outPng, -1, -1, -1, -1, -1, -1, citizenIdx)) {
            std::cout << "Successfully rendered to " << outPng << "\n";
            SDL_Quit();
            return 0;
        } else {
            std::cerr << "Failed to render colony\n";
            SDL_Quit();
            return 1;
        }
    }

    if (mode == "--barrier-dialog") {
        if (positionalArgs.size() < 5) {
            std::cerr << "Usage: colony_verifier --barrier-dialog <save_idx> <colony_idx> <colonist_idx> <out_png> [move_to_carpenter]\n";
            SDL_Quit();
            return 1;
        }
        int saveIdx = std::stoi(positionalArgs[1]);
        int colIdx = std::stoi(positionalArgs[2]);
        int colonistIdx = std::stoi(positionalArgs[3]);
        std::string outPng = positionalArgs[4];
        int moveToCarpenter = (positionalArgs.size() >= 6) ? std::stoi(positionalArgs[5]) : -1;
        if (renderColony(saveIdx, colIdx, assetsDir, outPng, -1, -1, -1, -1, moveToCarpenter, colonistIdx)) {
            std::cout << "Successfully rendered to " << outPng << "\n";
            SDL_Quit();
            return 0;
        } else {
            std::cerr << "Failed to render colony\n";
            SDL_Quit();
            return 1;
        }
    }

    if (mode == "--render-carpenter") {
        if (positionalArgs.size() < 5) {
            std::cerr << "Usage: colony_verifier --render-carpenter <save_idx> <colony_idx> <colonist_idx> <out_png> [numbers_override]\n";
            SDL_Quit();
            return 1;
        }
        int saveIdx = std::stoi(positionalArgs[1]);
        int colIdx = std::stoi(positionalArgs[2]);
        int colonistIdx = std::stoi(positionalArgs[3]);
        std::string outPng = positionalArgs[4];
        int numbersOverride = (positionalArgs.size() >= 6) ? std::stoi(positionalArgs[5]) : -1;
        if (renderColony(saveIdx, colIdx, assetsDir, outPng, -1, -1, numbersOverride, -1, colonistIdx)) {
            std::cout << "Successfully rendered to " << outPng << "\n";
            SDL_Quit();
            return 0;
        } else {
            std::cerr << "Failed to render colony\n";
            SDL_Quit();
            return 1;
        }
    }

    if (mode == "--render-cleartile") {
        if (positionalArgs.size() < 5) {
            std::cerr << "Usage: colony_verifier --render-cleartile <save_idx> <colony_idx> <clear_tile_idx> <out_png> [numbers_override]\n";
            SDL_Quit();
            return 1;
        }
        int saveIdx = std::stoi(positionalArgs[1]);
        int colIdx = std::stoi(positionalArgs[2]);
        int clearTile = std::stoi(positionalArgs[3]);
        std::string outPng = positionalArgs[4];
        int numbersOverride = (positionalArgs.size() >= 6) ? std::stoi(positionalArgs[5]) : -1;
        if (renderColony(saveIdx, colIdx, assetsDir, outPng, -1, -1, numbersOverride, clearTile)) {
            std::cout << "Successfully rendered to " << outPng << "\n";
            SDL_Quit();
            return 0;
        } else {
            std::cerr << "Failed to render colony\n";
            SDL_Quit();
            return 1;
        }
    }

    if (mode == "--render") {
        if (positionalArgs.size() < 4) {
            std::cerr << "Usage: colony_verifier --render <save_idx> <colony_idx> <out_png> [layout_idx] [warehouse_idx] [numbers_override]\n";
            SDL_Quit();
            return 1;
        }
        int saveIdx = std::stoi(positionalArgs[1]);
        int colIdx = std::stoi(positionalArgs[2]);
        std::string outPng = positionalArgs[3];
        int layoutOverride = (positionalArgs.size() >= 5) ? std::stoi(positionalArgs[4]) : -1;
        int warehouseOverride = (positionalArgs.size() >= 6) ? std::stoi(positionalArgs[5]) : -1;
        int numbersOverride = (positionalArgs.size() >= 7) ? std::stoi(positionalArgs[6]) : -1;
        if (renderColony(saveIdx, colIdx, assetsDir, outPng, layoutOverride, warehouseOverride, numbersOverride)) {
            std::cout << "Successfully rendered to " << outPng << "\n";
            SDL_Quit();
            return 0;
        } else {
            std::cerr << "Failed to render colony\n";
            SDL_Quit();
            return 1;
        }
    }

    std::cerr << "Unknown mode: " << mode << "\n";
    SDL_Quit();
    return 1;
}
