#pragma once
#include <memory>
#include <filesystem>
#include <colonize/AssetTypes.h>
#include <colonize/MadsPack.h>
#include "SDLViewer.h"

class AssetViewer {

public:
   static Colonize::AssetType detectAssetType(const std::string& extension);
   void viewAsset(const std::filesystem::path& filepath);

private:
   std::unique_ptr<Colonize::MadsPack> _madsPack;
};