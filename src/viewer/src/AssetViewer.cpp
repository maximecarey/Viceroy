#include "AssetViewer.h"
#include <fstream>
#include <stdexcept>
#include <algorithm>

Colonize::AssetType AssetViewer::detectAssetType(const std::string& extension, const std::string& filename) {
    std::string ext = extension;
    std::transform(ext.begin(), ext.end(), ext.begin(), ::toupper);
    
    if (ext == ".PIK") return Colonize::AssetType::PICTURE;
    if (ext == ".SS")  return Colonize::AssetType::SPRITE;
    if (ext == ".FF")  return Colonize::AssetType::FONT;
    if (ext == ".MOV") return Colonize::AssetType::ANIMATION;
    if (ext == ".MP")  return Colonize::AssetType::MAP;
    if (ext == ".SAV") return Colonize::AssetType::SAVEGAME;
    if (ext == ".PAL") return Colonize::AssetType::PALETTE;
    
    // Check if this is an animation TXT file
    if (ext == ".TXT") {
        std::string fname = filename;
        std::transform(fname.begin(), fname.end(), fname.begin(), ::toupper);
        if (fname == "OPENING.TXT" || fname == "CLOSING.TXT" || fname == "WOODCUT.TXT") {
            return Colonize::AssetType::ANIMATION;
        }
    }
    
    throw std::runtime_error("Unsupported Colonization asset type: " + extension);
}

void AssetViewer::viewAsset(const std::filesystem::path& filepath) {
    Colonize::AssetType type = detectAssetType(filepath.extension().string(), filepath.filename().string());
    SDLViewer viewer;

    if (type == Colonize::AssetType::ANIMATION) {
        // Animation files are TXT files, handle them differently
        viewer.viewAnimation(filepath.string());
    } else if (type == Colonize::AssetType::MAP || type == Colonize::AssetType::SAVEGAME) {
        // Map and savegame files use the map viewer
        viewer.viewMap(filepath.string());
    } else if (type == Colonize::AssetType::PALETTE) {
        // Palette files are raw binary
        viewer.viewPalette(filepath.string());
    } else {
        // Other types are MadsPack files
        std::ifstream file(filepath, std::ios::binary);
        if (!file) {
            throw std::runtime_error("Cannot open file: " + filepath.string());
        }

        _madsPack = std::make_unique<Colonize::MadsPack>(file);

        switch(type) {
            case Colonize::AssetType::PICTURE:
                viewer.viewPicture(*_madsPack);
                break;
            case Colonize::AssetType::SPRITE:
                viewer.viewSprites(*_madsPack);
                break;
            case Colonize::AssetType::FONT:
                viewer.viewFont(*_madsPack);
                break;
            default:
                throw std::runtime_error("Unsupported viewer type");
        }
    }
}

void AssetViewer::exportAsset(const std::filesystem::path& filepath, const std::string& outputPath) {
    Colonize::AssetType type = detectAssetType(filepath.extension().string(), filepath.filename().string());
    
    if (type != Colonize::AssetType::MAP && type != Colonize::AssetType::SAVEGAME) {
        throw std::runtime_error("Export is only supported for .MP and .SAV files");
    }
    
    SDLViewer viewer;
    viewer.exportMap(filepath.string(), outputPath);
}