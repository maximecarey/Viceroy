#pragma once
#include <memory>
#include <filesystem>
#include <colonize/AssetTypes.h>
#include <colonize/MadsPack.h>
#include "SDLViewer.h"

class AssetViewer {

public:
   static Colonize::AssetType detectAssetType(const std::string& extension, const std::string& filename);
   void viewAsset(const std::filesystem::path& filepath);
   void exportAsset(const std::filesystem::path& filepath, const std::string& outputPath);

private:
   std::unique_ptr<Colonize::MadsPack> _madsPack;
};