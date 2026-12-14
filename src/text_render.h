#pragma once
#include "text_model.h"
#include <dwrite_1.h>
#include <wrl/client.h>
namespace comp {
struct TextFace {std::wstring name,family;DWRITE_FONT_WEIGHT weight=DWRITE_FONT_WEIGHT_NORMAL;DWRITE_FONT_STYLE style=DWRITE_FONT_STYLE_NORMAL;DWRITE_FONT_STRETCH stretch=DWRITE_FONT_STRETCH_NORMAL;bool symbol=false;std::wstring postscript;};
const std::vector<TextFace>& textFaces();
struct TextLayout {
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;int width=16,height=16;double descent=0;bool fallback=false;
    size_t hit(double x,double y)const;
    DWRITE_HIT_TEST_METRICS caret(size_t position,float& x,float& y)const;
    std::vector<DWRITE_HIT_TEST_METRICS> selection(size_t start,size_t length)const;
};
std::shared_ptr<TextLayout> makeTextLayout(const TextStyle&);
std::shared_ptr<Image> renderText(const TextStyle&,const std::shared_ptr<TextLayout>&,const std::atomic<bool>* cancel=nullptr);
inline std::shared_ptr<Image> renderText(const TextStyle& s){return renderText(s,makeTextLayout(s));}
}
