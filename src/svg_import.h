#pragma once
#include "core.h"
#include <filesystem>
namespace comp {
bool isSVG(const std::filesystem::path&);
Image decodeSVGBytes(const uint8_t*,size_t,std::optional<std::pair<int,int>> fitting={},uint64_t remainingPixels=MaxSourcePixels,const std::atomic<bool>* cancel=nullptr);
Image loadSVG(const std::filesystem::path&,std::optional<std::pair<int,int>> fitting={},uint64_t remainingPixels=MaxSourcePixels,const std::atomic<bool>* cancel=nullptr);
}
