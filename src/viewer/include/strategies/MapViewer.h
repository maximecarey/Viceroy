#pragma once

#include "ViewerContext.h"
#include <colonize/Map.h>
#include <colonize/PhysSprites.h>
#include <colonize/SaveGame.h>
#include <colonize/SpriteSheet.h>
#include <memory>
#include <vector>
#include <string>

class MapViewer {
public:
    MapViewer();
    ~MapViewer();

    void view(const std::string& mapFilePath, ViewerContext& ctx);
    void exportMap(const std::string& mapFilePath, const std::string& outputPath, ViewerContext& ctx);

private:
    void handleMapEvent(const SDL_Event& event, bool& running, ViewerContext& ctx);
    void renderMap(ViewerContext& ctx);
    void exportMapToBMP(const std::string& filename, ViewerContext& ctx);

    void loadTerrainSprites(ViewerContext& ctx);
    void loadPhysSprites(ViewerContext& ctx);
    void createBlendMasks(ViewerContext& ctx);

    int getTileIndex(uint8_t terrainByte, int y, int mapHeight) const;
    int getBaseTerrainType(uint8_t terrainByte) const;
    uint8_t getTerrainAt(int x, int y) const;
    void renderTerrainBlending(int x, int y, int scaledTileSize, ViewerContext& ctx);
    std::vector<int> getPhysSpriteIndices(int x, int y) const;
    void renderShorelines(int x, int y, int scaledTileSize, ViewerContext& ctx);
    bool hasFeatureAt(int x, int y, uint8_t featureMask) const;
    int getResourceSpriteIndex(int x, int y) const;

    void cleanupTextures();

    std::unique_ptr<Colonize::Map> _map;
    std::unique_ptr<Colonize::SaveGame> _saveGame;
    std::unique_ptr<Colonize::SpriteSheet> _terrainSprites;
    std::unique_ptr<Colonize::SpriteSheet> _physSprites;
    std::vector<SDL_Texture*> _terrainTextures;
    std::vector<SDL_Texture*> _physTextures;
    std::vector<SDL_Texture*> _blendMasks;

    int _scrollX = 0;
    int _scrollY = 0;
    int _zoomLevel = 2;
    bool _showFeatures = true;
    bool _showResources = true;
    bool _showOverlay = true;
};
