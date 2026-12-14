#pragma once
#include "core.h"
#include <filesystem>
namespace comp {
// PSDReader / PSDChannelCoder / PSDDocumentBuilder (MIT, Wonder Assembly LLC).
// Initial port deliberately rejects unsupported semantic layer data.
bool isPSD(const std::filesystem::path& path);
enum class PSDConversionKind {SmartObjectPixels,DiscardedEffects,NormalBlend,PassThroughGroup,TextRaster,TextFirstStyle,TextWarp,TextFaux,TextJustify,TextMissingFont,VectorRaster,VectorStroke,AdjustmentSkipped,ClippingSkipped,CropToCanvas,InvertedMask,LayerExtraChannelsSkipped,DocumentExtraChannelsSkipped,CroppedTextPixels,CroppedVectorPixels,ConvertDepth,ConvertGray};
struct PSDConversion {std::string layerID;std::wstring layerName;PSDConversionKind kind;std::string originalBlend;};
struct PSDReadResult {Document document;std::vector<PSDConversion> conversions;};
// Staging APIs never install a document. Callers must obtain explicit approval
// for a nonempty conversion list before using its document in the editor.
PSDReadResult decodePSDWithConversions(const uint8_t* data,size_t size,uint64_t remainingPixels=MaxSourcePixels,const std::atomic<bool>* cancel=nullptr);
PSDReadResult loadPSDWithConversions(const std::filesystem::path& path,uint64_t remainingPixels=MaxSourcePixels,const std::atomic<bool>* cancel=nullptr);
Document decodePSD(const uint8_t* data,size_t size,uint64_t remainingPixels=MaxSourcePixels,const std::atomic<bool>* cancel=nullptr);
Document loadPSD(const std::filesystem::path& path,uint64_t remainingPixels=MaxSourcePixels,const std::atomic<bool>* cancel=nullptr);
Document insertPSD(const Document& destination,Document imported,const std::wstring& name,std::optional<std::pair<double,double>> point={});
}
