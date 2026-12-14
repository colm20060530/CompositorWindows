#pragma once
#include "subject_model.h"
#include "color_selection.h"
#include "image_ops.h"
#include "camera_raw_rows.h"
namespace comp {
// SubjectRemoval.swift: select the visible composite, or add a source-grid
// mask without destroying pixels. Apple Vision itself is NOT ported code.
inline PixelSelectionPtr subjectSelection(const GrayImage& mask,const Image& source,const std::atomic<bool>* cancel=nullptr){
    checkSize(mask.width,mask.height);
    if(mask.width!=source.width||mask.height!=source.height||mask.pixels.size()!=source.pixels.size())throw std::runtime_error("Invalid selection mask.");
    std::vector<uint8_t> binary(mask.pixels.size());
    for(int y=0;y<mask.height;++y){imageOperationCancelled(cancel);for(int x=0;x<mask.width;++x){auto i=size_t(y)*mask.width+x;binary[i]=mask.pixels[i]>=128&&source.pixels[i].a>=128?255:0;}}
    auto selection=binarySelection(binary,mask.width,mask.height);imageOperationCancelled(cancel);return selection;
}
inline bool canRemoveSubjectBackground(const Document& d){
    if(d.active<0||d.active>=int(d.layers.size()))return false;
    const auto& l=d.layers[d.active];return !l.isGroup&&l.image&&!l.text&&!l.shape&&!l.adjustment;
}
inline Document withSubjectMask(const Document& document,const GrayImage& subject,const std::atomic<bool>* cancel=nullptr){
    validate(document);imageOperationCancelled(cancel);
    if(!canRemoveSubjectBackground(document))throw std::runtime_error("Select one image layer to remove its background.");
    const auto& original=document.layers[document.active];auto& source=*original.image;
    if(subject.width!=source.width||subject.height!=source.height||subject.pixels.size()!=source.pixels.size())throw std::runtime_error("Invalid selection mask.");
    auto next=document;auto& layer=next.layers[next.active];auto mask=std::make_shared<GrayImage>(subject);
    // Existing independently positioned masks must first be mapped into the
    // image grid. Preserve what they hide, including a temporarily disabled mask.
    if(original.mask||document.pixelSelection){
        auto placement=maskTransform(original);resizepixels::Map mapping(placement);
        const auto old=original.mask;uint8_t outside=old?maskBackground(*old):255;
        cameraRawRows(source.width,source.height,0,[&](int first,int last){for(int y=first;y<last;++y){imageOperationCancelled(cancel);for(int x=0;x<source.width;++x){
            auto p=sourceDocumentPoint(original,x+.5,y+.5,source.width,source.height);double u=0,v=0;
            double previous=old?(mapping.unit(p.first,p.second,u,v)?resizepixels::sampleChannel(u*old->width,v*old->height,old->width,old->height,original.sampling,[&](int xx,int yy){return double(old->at(xx,yy));}):outside):255;
            previous=std::clamp(previous,0.,255.);double combined=std::round(mask->at(x,y)*previous/255.);
            double amount=document.pixelSelection?pixelSelectionCoverage(document.pixelSelection.get(),p.first,p.second,document.width,document.height):1.;
            mask->at(x,y)=uint8_t(std::clamp(std::lround(previous+(combined-previous)*amount),0L,255L));
        }}});
    }
    layer.mask=std::move(mask);layer.maskEnabled=true;layer.maskLinked=true;layer.maskPlacement.reset();validate(next);imageOperationCancelled(cancel);return next;
}
}
