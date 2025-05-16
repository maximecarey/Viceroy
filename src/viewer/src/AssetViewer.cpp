#include "AssetViewer.h"
#include <fstream>
#include <stdexcept>
#include <algorithm>

Colonize::AssetType AssetViewer::detectAssetType(const std::string& extension) {
    std::string ext = extension;
    std::transform(ext.begin(), ext.end(), ext.begin(), ::toupper);
    
    if (ext == ".PIK") return Colonize::AssetType::PICTURE;
    if (ext == ".SS")  return Colonize::AssetType::SPRITE;
    if (ext == ".FF")  return Colonize::AssetType::FONT;
    if (ext == ".MOV") return Colonize::AssetType::ANIMATION;
    throw std::runtime_error("Unsupported Colonization asset type: " + extension);
}

void AssetViewer::viewAsset(const std::filesystem::path& filepath) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Cannot open file: " + filepath.string());
    }

    Colonize::AssetType type = detectAssetType(filepath.extension().string());
    _madsPack = std::make_unique<Colonize::MadsPack>(file);

    SDLViewer viewer;

    switch(type) {
        case Colonize::AssetType::PICTURE:
            viewer.viewPicture(*_madsPack);
        case Colonize::AssetType::SPRITE:
            viewer.viewSprites(*_madsPack);
            break;
        case Colonize::AssetType::FONT:
            viewer.viewFont(*_madsPack);
            break;
        case Colonize::AssetType::ANIMATION:
            viewer.viewAnimation(*_madsPack);
            break;
        default:
            throw std::runtime_error("Unsupported viewer type");
    }
}