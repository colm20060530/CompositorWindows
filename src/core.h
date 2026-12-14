#pragma once
#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace comp {
struct StrokeCoverage;
struct PixelSelection;
struct LayerAdjustment;
struct LayerEffects;
struct TextLayer;
constexpr int MaxSide = 30000;
constexpr uint64_t MaxPixels = 200000000;
// DocumentLimits.swift: a quarter of physical memory at RGBA8, bounded at
// 800 MP. The document can always hold one maximum surface.
constexpr uint64_t sourcePixelBudgetForMemory(uint64_t physicalBytes){return std::clamp<uint64_t>(physicalBytes/16,MaxPixels,800000000);}
extern const uint64_t MaxSourcePixels;
// Order and persisted names ported from upstream LayerAppearance.swift (MIT).
enum class Blend { Normal, Darken, Multiply, Burn, LinearBurn, Lighten, Screen, Dodge, LinearDodge,
    Overlay, SoftLight, HardLight, VividLight, LinearLight, PinLight, HardMix,
    Difference, Exclusion, Subtract, Divide, Hue, Saturation, Color, Luminosity, Count };
constexpr int BlendCount = int(Blend::Count);
extern const char* BlendNames[BlendCount];
inline bool blendGroupStart(int index) { return index==1||index==5||index==9||index==16||index==20; }
struct Pixel { uint8_t b = 0, g = 0, r = 0, a = 0; };
static_assert(sizeof(Pixel) == 4, "BGRA8 pixels required");
struct Image {
    int width = 0, height = 0;
    std::vector<Pixel> pixels;uint64_t contentVersion=0;
    Image() = default;
    Image(int w, int h);
    Pixel& at(int x, int y) { return pixels[size_t(y)*width+x]; }
    const Pixel& at(int x, int y) const { return pixels[size_t(y)*width+x]; }
};
// LayerMask.swift: independent, opaque Gray8 coverage (white reveals).
struct GrayImage {
    int width, height;
    std::vector<uint8_t> pixels;uint64_t contentVersion=0;
    GrayImage(int w, int h, uint8_t value=255);
    uint8_t& at(int x,int y) { return pixels[size_t(y)*width+x]; }
    uint8_t at(int x,int y) const { return pixels[size_t(y)*width+x]; }
};
enum class LayerSampling {Nearest,Smooth,High};
struct Placement {
    double x=0,y=0,width=1,height=1,rotation=0;
    bool flipX=false,flipY=false;LayerSampling sampling=LayerSampling::High;
};
enum class ShapeKind {Rectangle,Ellipse,Line};
struct ShapePoint {double x=0,y=0;};
struct ShapeStyle {
    ShapeKind kind=ShapeKind::Rectangle;std::array<double,3> color{0,0,0};double cornerRadius=0;
    std::optional<double> lineWidth;std::optional<ShapePoint> start,end;
};
struct LayerShape {ShapeStyle style;std::shared_ptr<Image> image;};
struct Layer : Placement {
    std::string id;
    std::string parentID;
    std::string maskSourceID;
    bool isGroup = false;
    std::wstring name;
    std::shared_ptr<Image> image;
    std::optional<LayerShape> shape;
    std::shared_ptr<const TextLayer> text;
    std::shared_ptr<const LayerAdjustment> adjustment;
    std::shared_ptr<const LayerEffects> effects;
    std::shared_ptr<GrayImage> mask;
    bool maskEnabled = true;
    bool maskLinked = true;
    std::optional<Placement> maskPlacement;
    bool visible = true;
    double opacity = 1;
    Blend blend = Blend::Normal;
};
enum class GuideAxis {Horizontal,Vertical};
struct CanvasGuide {
    std::string id;GuideAxis axis=GuideAxis::Horizontal;double position=0;
    bool operator==(const CanvasGuide& other)const{return id==other.id&&axis==other.axis&&position==other.position;}
};
struct Document {
    int width = 1280, height = 800, active = -1;
    double resolution = 72;
    std::string id;
    std::vector<Layer> layers;
    std::vector<CanvasGuide> guides;
    uint64_t revision = 0;
    std::shared_ptr<const PixelSelection> pixelSelection;
};
struct PixelRect {
    int left=0,top=0,right=0,bottom=0;
    bool empty() const { return right<=left||bottom<=top; }
};
uint64_t documentSourcePixels(const Document&);
uint64_t remainingSourcePixels(const Document&,uint64_t limit=MaxSourcePixels);
std::string newID();
void checkSize(int w, int h);
void validate(const Document& d);
void validateGuides(const std::vector<CanvasGuide>& guides);
void validatePlacement(const Placement& p);
bool samePlacement(const Placement& a,const Placement& b);
Layer maskTransform(const Layer& layer);
void setLayerPlacement(Layer& layer,const Placement& placement);
void setMaskPlacement(Layer& layer,const Placement& placement);
uint8_t maskBackground(const GrayImage& image);
Pixel over(Pixel dst, Pixel src, double opacity, Blend mode);
// Worker-local, bounded cache for the active layer's unchanged source sampling.
// Source snapshots must be immutable; bump revision when editing pixels in place.
struct CompositeCache {
    uint64_t revision=0;int width=0,height=0;std::string layerID;Placement placement;
    std::shared_ptr<const Image> source;std::unique_ptr<Image> raster;PixelRect bounds;
};
// Mutable preview is private to one UI stroke; the source and project effects
// remain immutable snapshots for the normal compositor and undo history.
struct BrushEffectsCache {
    std::weak_ptr<Image> source;std::weak_ptr<GrayImage> mask;std::weak_ptr<const LayerEffects> effects;
    Layer proxy;Placement placement,maskPlacement;uint64_t revision=0,maskVersion=0;bool masked=false;
};
inline bool sameTransform(const Placement& a,const Placement& b){return samePlacement(a,b)&&a.sampling==b.sampling;}
Image renderLayerPixels(const Layer& layer,PixelRect region,bool mask=false,uint64_t revision=0,const std::atomic<bool>* cancel=nullptr);
Image composite(const Document& d,CompositeCache* cache=nullptr);
void updateBrushDownsample(const std::shared_ptr<Image>& source,PixelRect dirty,uint64_t revision);
void updateBrushMaskDownsample(const std::shared_ptr<GrayImage>& source,PixelRect dirty,uint64_t revision);
void beginBrushReductionCache(const Layer& original,const Layer& working,bool mask,uint64_t beforeRevision,uint64_t workingRevision);
void endBrushReductionCache();
void relocateBrushMaskReduction(const std::shared_ptr<GrayImage>& oldMask,const std::shared_ptr<GrayImage>& newMask,int dx,int dy,uint64_t revision,uint8_t outside);
void updateBrushReductionRegions(const Layer& layer,bool mask,const std::vector<PixelRect>& regions,uint64_t revision);
void reuseMaskImageReductions(const Document& before,const Document& after);
bool updateBrushEffects(BrushEffectsCache& cache,const Layer& source,PixelRect dirty,uint64_t revision);
bool growBrushEffects(BrushEffectsCache& cache,const Layer& before,const Layer& after,int dx,int dy);
// Full-resolution, read-only document-coordinate window, including off-canvas pixels.
Image compositeWindow(const Document& d,PixelRect window,int maskIndex=-1);
// LayerMask.swift / EditorCanvas.swift: opaque gray preview, independent of
// visibility, opacity and mask enabled state. Viewing never changes the document.
Image maskPreview(const Document& d,int index);
void maskPreviewRegion(const Document& d,int index,Image& out,PixelRect region);
void compositeRegion(const Document& d,Image& output,PixelRect region,CompositeCache* cache=nullptr);
// Nonlocal adjustments can propagate a brush/move edit beyond its source bounds.
PixelRect adjustmentDirtyRegion(const Document& d,PixelRect region);
PixelRect canvasRegion(const Layer& layer,PixelRect sourceRegion,int canvasWidth,int canvasHeight,bool mask=false);
bool localPoint(const Layer& l, double x, double y, double& sx, double& sy);
void makeEditable(Layer& l);
void addMask(Layer& l,bool revealing=true);
void makeMaskEditable(Layer& l);
PixelRect strokeMask(Layer& l,double x0,double y0,double x1,double y1,double radius,uint8_t gray,StrokeCoverage* coverage=nullptr,double hardness=1);
void fillMask(Layer& l,uint8_t gray);
void invertMask(Layer& l);
std::shared_ptr<Image> bakeClipping(const Document& document,int target,const std::atomic<bool>* cancel=nullptr);
PixelRect stroke(Layer& l, double x0, double y0, double x1, double y1,
            double radius, Pixel color, bool erase,StrokeCoverage* coverage=nullptr,double hardness=1);
void adjust(Layer& l, double exposure, bool invert);
void fill(Layer& l, Pixel color);
Pixel solid(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255);
class History {
    struct Entry { Document document; int command; };
    std::vector<Entry> past_, future_;
    size_t entryLimit_;uint64_t retainedByteLimit_;
    void trim(const Document& current);
public:
    explicit History(size_t entryLimit=100,uint64_t retainedByteLimit=256ull*1024*1024):entryLimit_(entryLimit),retainedByteLimit_(retainedByteLimit){}
    uint64_t retainedBytes(const Document& current)const;
    void push(const Document& d,const Document& current,int command=0);
    int undoCommand() const { return past_.empty()?0:past_.back().command; }
    int redoCommand() const { return future_.empty()?0:future_.back().command; }
    void push(const Document& d){push(d,d);}
    bool undo(Document& d);
    bool redo(Document& d);
    void clear() { past_.clear(); future_.clear(); }
    bool canUndo() const { return !past_.empty(); }
    bool canRedo() const { return !future_.empty(); }
};
}
