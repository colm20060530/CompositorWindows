#pragma once
#include "pixel_selection.h"
#include <cstring>
namespace comp {
enum class SelectionPixelEdit {Fill,Clear,Invert,Exposure};
// SelectionEdits.swift: partial masks expand uniform coverage, edits interpolate
// against the original, and an explicit empty selection never edits everything.
inline bool editSelectedPixels(Document& document,bool mask,SelectionPixelEdit action,Pixel color,double exposure=0){
    if(document.active<0||document.active>=int(document.layers.size()))return false;
    if(document.pixelSelection&&document.pixelSelection->empty())return false;
    auto& layer=document.layers[document.active];if((layer.isGroup||layer.adjustment)&&!mask)return false;
    Document next=document;auto& edited=next.layers[next.active];bool changed=false;
    if(!document.pixelSelection){
        if(mask){if(!layer.mask||!layer.maskEnabled)return false;if(action==SelectionPixelEdit::Invert)invertMask(edited);else if(action==SelectionPixelEdit::Fill)fillMask(edited,color.r);else return false;changed=edited.mask->pixels!=layer.mask->pixels;}
        else {if(action==SelectionPixelEdit::Fill)fill(edited,color);else if(action==SelectionPixelEdit::Invert||action==SelectionPixelEdit::Exposure)adjust(edited,exposure,action==SelectionPixelEdit::Invert);else {makeEditable(edited);fill(edited,{});}changed=!layer.image||edited.image->width!=layer.image->width||edited.image->height!=layer.image->height||std::memcmp(edited.image->pixels.data(),layer.image->pixels.data(),edited.image->pixels.size()*sizeof(Pixel))!=0;}
        if(changed){validate(next);document=std::move(next);}return changed;
    }
    if(mask){if(!layer.mask||!layer.maskEnabled)return false;if(!document.pixelSelection&&action==SelectionPixelEdit::Fill){uint8_t gray=color.r;
            if(std::all_of(layer.mask->pixels.begin(),layer.mask->pixels.end(),[&](uint8_t v){return v==gray;}))return false;fillMask(edited,gray);changed=true;}
        else {makeMaskEditable(edited);auto p=maskTransform(edited);
            for(int y=0;y<edited.mask->height;++y)for(int x=0;x<edited.mask->width;++x){auto at=sourceDocumentPoint(p,x+.5,y+.5,edited.mask->width,edited.mask->height);double a=pixelSelectionCoverage(document.pixelSelection.get(),at.first,at.second,document.width,document.height);if(a<=0)continue;
                auto& old=edited.mask->at(x,y);uint8_t value=action==SelectionPixelEdit::Invert?uint8_t(255-old):color.r,nextValue=uint8_t(std::lround(old+(value-old)*a));if(nextValue!=old){old=nextValue;changed=true;}}
        }
    }else {
        if(!layer.image&&(action==SelectionPixelEdit::Clear||action==SelectionPixelEdit::Invert||action==SelectionPixelEdit::Exposure))return false;
        std::shared_ptr<Image> adjusted;if(action==SelectionPixelEdit::Invert||action==SelectionPixelEdit::Exposure){Layer target=layer;adjust(target,exposure,action==SelectionPixelEdit::Invert);adjusted=target.image;}
        makeEditable(edited);for(int y=0;y<edited.image->height;++y)for(int x=0;x<edited.image->width;++x){auto at=sourceDocumentPoint(edited,x+.5,y+.5,edited.image->width,edited.image->height);double a=pixelSelectionCoverage(document.pixelSelection.get(),at.first,at.second,document.width,document.height);if(a<=0)continue;
            auto& old=edited.image->at(x,y);Pixel target=color;if(action==SelectionPixelEdit::Clear)target={};
            if(adjusted)target=adjusted->at(x,y);
            for(int c=0;c<4;++c){uint8_t n=uint8_t(std::lround((&old.b)[c]+((&target.b)[c]-(&old.b)[c])*a));if(n!=(&old.b)[c]){(&old.b)[c]=n;changed=true;}}
        }
    }
    if(changed){validate(next);document=std::move(next);}return changed;
}
}
