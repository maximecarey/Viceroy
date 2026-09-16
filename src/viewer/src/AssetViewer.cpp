#include "AssetViewer.h"
#include <colonize/Gsound.h>
#include <fstream>
#include <stdexcept>
#include <algorithm>

Colonize::AssetType AssetViewer::detectAssetType(const std::string& extension, const std::string& filename) {
    std::string ext = extension;
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    
    if (ext == ".PIK") return Colonize::AssetType::PICTURE;
    if (ext == ".SS")  return Colonize::AssetType::SPRITE;
    if (ext == ".FF")  return Colonize::AssetType::FONT;
    if (ext == ".MOV") return Colonize::AssetType::ANIMATION;
    if (ext == ".MP")  return Colonize::AssetType::MAP;
    if (ext == ".SAV") return Colonize::AssetType::SAVEGAME;
    if (ext == ".PAL") return Colonize::AssetType::PALETTE;
    
    // Check if this is a digital sound archive
    if (ext == ".BIN") {
        std::string fname = filename;
        std::transform(fname.begin(), fname.end(), fname.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
        if (fname == "COLDIG.BIN" || fname.find("DIG") != std::string::npos) {
            return Colonize::AssetType::AUDIO;
        }
    }
    
    // Check if this is an animation TXT file
    if (ext == ".TXT") {
        std::string fname = filename;
        std::transform(fname.begin(), fname.end(), fname.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
        if (fname == "OPENING.TXT" || fname == "CLOSING.TXT" || fname == "WOODCUT.TXT") {
            return Colonize::AssetType::ANIMATION;
        }
    }

    // Check if this is a soundtrack archive
    if (ext == ".COL") {
        return Colonize::AssetType::SOUNDTRACK;
    }
    
    throw std::runtime_error("Unsupported Colonization asset type: " + extension);
}

void AssetViewer::viewAsset(const std::filesystem::path& filepath, const std::string& assetsDir) {
    Colonize::AssetType type = detectAssetType(filepath.extension().string(), filepath.filename().string());
    std::string resolvedAssets = assetsDir.empty() ? filepath.parent_path().string() : assetsDir;
    SDLViewer viewer(resolvedAssets);

    if (type == Colonize::AssetType::ANIMATION) {
        // Animation files are TXT files, handle them differently
        viewer.viewAnimation(filepath.string());
    } else if (type == Colonize::AssetType::MAP || type == Colonize::AssetType::SAVEGAME) {
        // Map and savegame files use the map viewer
        viewer.viewMap(filepath.string());
    } else if (type == Colonize::AssetType::PALETTE) {
        // Palette files are raw binary
        viewer.viewPalette(filepath.string());
    } else if (type == Colonize::AssetType::AUDIO) {
        // Digital audio container (COLDIG.BIN)
        viewer.viewAudio(filepath.string());
    } else if (type == Colonize::AssetType::SOUNDTRACK) {
        // Soundtrack sequence container (GSOUND.COL)
        viewer.viewSoundtrack(filepath.string());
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

void AssetViewer::exportAsset(const std::filesystem::path& filepath, const std::string& outputPath, const std::string& assetsDir) {
    Colonize::AssetType type = detectAssetType(filepath.extension().string(), filepath.filename().string());
    
    if (type == Colonize::AssetType::AUDIO) {
        Colonize::Coldig coldig(filepath.string());
        coldig.exportAllWav(outputPath);
        return;
    }

    if (type == Colonize::AssetType::SOUNDTRACK) {
        Colonize::Gsound gsound(filepath.string());
        if (!gsound.exportAllMidi(outputPath)) {
            throw std::runtime_error("Failed to export MIDI files to: " + outputPath);
        }
        return;
    }

    if (type != Colonize::AssetType::MAP && type != Colonize::AssetType::SAVEGAME) {
        throw std::runtime_error("Export is only supported for .MP, .SAV, .BIN, and .COL files");
    }
    
    std::string resolvedAssets = assetsDir.empty() ? filepath.parent_path().string() : assetsDir;
    SDLViewer viewer(resolvedAssets);
    viewer.exportMap(filepath.string(), outputPath);
}