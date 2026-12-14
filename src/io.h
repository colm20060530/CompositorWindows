#pragma once
#include "core.h"
#include "import_size.h"
#include <filesystem>
#include <array>
#include <atomic>
namespace comp {
std::string utf8(const std::wstring& text);
std::wstring wide(const std::string& text);
Image loadImage(const std::filesystem::path& path,const std::atomic<bool>* cancel=nullptr,uint64_t remainingPixels=MaxSourcePixels);
GrayImage loadMaskPNG(const std::filesystem::path& path,uint64_t remainingPixels=MaxSourcePixels);
void saveMaskPNG(const GrayImage& image,const std::filesystem::path& path);
void savePNG(const Image& image,const std::filesystem::path& path,double dpi=72,const std::atomic<bool>* cancel=nullptr);
std::vector<uint8_t> encodePNG(const Image& image,const std::atomic<bool>* cancel=nullptr);
// IO/ImageExporter.swift JPEGOptions/JPEGResult: Windows WIC codec replacement.
struct JPEGOptions {
    double quality=.85;std::array<double,3> matte{{1,1,1}};
    bool valid()const{if(!std::isfinite(quality)||quality<0||quality>1)return false;for(double c:matte)if(!std::isfinite(c)||c<0||c>1)return false;return true;}
    bool operator==(const JPEGOptions& other)const{return quality==other.quality&&matte==other.matte;}
};
struct JPEGResult {std::vector<uint8_t> data;Image preview;};
Image flattenJPEG(const Image&,const JPEGOptions&,const std::atomic<bool>* cancel=nullptr);
JPEGResult encodeJPEG(const Image&,const JPEGOptions&,double dpi=72,const std::atomic<bool>* cancel=nullptr);
void writeImageBytesAtomic(const std::vector<uint8_t>&,const std::filesystem::path&);
void replaceExportFile(const std::filesystem::path& staged,const std::filesystem::path& destination);
ImportSize loadImportSize(const std::filesystem::path&);
bool saveImportSize(const std::filesystem::path&,ImportSize);
double loadJPEGQuality(const std::filesystem::path&);
bool saveJPEGQuality(const std::filesystem::path&,double);
Image decodeImageBytes(const std::vector<uint8_t>& bytes,const std::atomic<bool>* cancel=nullptr,uint64_t remainingPixels=MaxSourcePixels);
// Metadata only: never allocate or decode a full image to suggest canvas size.
std::optional<std::pair<int,int>> imageByteDimensions(const uint8_t* data,size_t size);
Document loadProject(std::filesystem::path path);
std::optional<Image> loadSavedProjectPreview(const std::filesystem::path& manifest);
struct ProjectDigest;
void saveProject(const Document& doc,const std::filesystem::path& path,ProjectDigest* writtenDigest=nullptr);
}
