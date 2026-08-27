#pragma once
#include <memory>
#include <filesystem>
#include <colonize/AssetTypes.h>
#include <colonize/MadsPack.h>
#include "SDLViewer.h"

class AssetViewer {

public:
   static Colonize::AssetType detectAssetType(const std::string& extension, const std::string& filename);
   void viewAsset(const std::filesystem::path& filepath, const std::string& assetsDir = "");
   void exportAsset(const std::filesystem::path& filepath, const std::string& outputPath, const std::string& assetsDir = "");

private:
   std::unique_ptr<Colonize::MadsPack> _madsPack;
};