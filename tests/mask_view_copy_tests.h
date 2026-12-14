#include "../src/selection_copy_ops.h"
void maskViewCopyTests(const fs::path& root){
    Document d;d.id=newID();d.width=d.height=16;auto owner=layer(8,8,solid(50,100,150));owner.x=owner.y=4;owner.mask=std::make_shared<GrayImage>(8,8,uint8_t(255));owner.mask->at(3,3)=0;d.layers={owner};d.active=0;
    auto gray=maskPreview(d,0);check(gray.at(0,0).r==255&&gray.at(7,7).r==0&&gray.at(7,7).a==255,"solo mask has opaque black white pixels and edge-tone canvas background");
    auto original=d;d.layers[0].visible=false;d.layers[0].opacity=.1;d.layers[0].maskEnabled=false;d.layers[0].blend=Blend::Difference;
    auto independent=maskPreview(d,0);check(memcmp(gray.pixels.data(),independent.pixels.data(),gray.pixels.size()*4)==0,"solo preview ignores layer visibility opacity blend and mask enable state");
    check(d.layers[0].image==owner.image&&d.layers[0].mask==owner.mask,"solo viewing does not detach source image or mask");
    Image partial(16,16);maskPreviewRegion(d,0,partial,{7,7,8,8});check(partial.at(7,7).a==255&&partial.at(6,7).a==0,"solo preview can update only changed canvas region");
    rejects([&]{maskPreview(d,-1);},"invalid solo target is rejected");
    d=original;d.layers[0].maskPlacement=Placement{8,2,8,8};auto shifted=maskPreview(d,0);check(shifted.at(11,5).r==0&&shifted.at(7,7).r==255,"solo mask follows independent placement");
    d.layers[0].maskPlacement->flipX=true;auto flipped=maskPreview(d,0);check(flipped.at(12,5).r==0&&flipped.at(11,5).r==255,"solo mask follows flipped independent placement");
    d=original;d.pixelSelection=marqueeSelection({5,5,9,9},MarqueeShape::Rectangle,false,16,16);auto selected=d.pixelSelection;
    d.layers[0].opacity=.2;d.layers[0].visible=false;d.layers[0].maskEnabled=true;
    auto source=d.layers[0].image;check(layerViaSelectionCopy(d,false,L"Copied"),"selection copy produces a new image layer");
    const auto& copied=d.layers[1];check(d.layers.size()==2&&d.active==1&&!d.pixelSelection&&copied.x==5&&copied.y==5&&copied.width==4&&copied.height==4,"selection copy retains original canvas position and consumes selection");
    check(copied.image->at(2,2).r==50&&copied.image->at(2,2).a==255&&!copied.mask&&copied.opacity==1&&copied.visible&&copied.blend==Blend::Normal,"copy takes raw layer pixels without baking mask or appearance");
    check(d.layers[0].image==source&&!d.layers[0].visible&&d.layers[0].opacity==.2,"copy leaves original pixels appearance and visibility intact");
    saveProject(d,root/L"selection-copy.comp");auto reopened=loadProject(root/L"selection-copy.comp");check(reopened.layers.size()==2&&reopened.layers[1].x==5&&reopened.layers[1].image->at(2,2).r==50&&!reopened.layers[1].mask,"selection copy persists new source geometry and pixels");
    d=original;d.pixelSelection=selected;History history;history.push(d);layerViaSelectionCopy(d,true,L"Gray copy");
    check(d.layers[1].image->at(2,2).r==0&&d.layers[1].image->at(0,0).r==255&&d.layers[1].image->at(2,2).a==255,"mask selection copies as opaque gray image including black areas");
    check(history.undo(d)&&d.layers.size()==1&&d.pixelSelection==selected&&d.layers[0].mask==owner.mask,"one undo restores selection and original mask target data");
    check(history.redo(d)&&d.layers.size()==2&&!d.pixelSelection,"redo reapplies selection-copy result");
    d=original;auto full=marqueeSelection({4,4,12,12},MarqueeShape::Rectangle,false,16,16),left=marqueeSelection({4,4,8,12},MarqueeShape::Rectangle,false,16,16);d.pixelSelection=combinePixelSelection(full,left,PixelSelectionMode::Subtract);
    layerViaSelectionCopy(d,false,L"Trimmed");check(d.layers[1].x==8&&d.layers[1].width==4,"selection copy tightens conservative subtract bounds");
    d=original;d.pixelSelection=marqueeSelection({4,4,12,12},MarqueeShape::Ellipse,true,16,16);layerViaSelectionCopy(d,false,L"Ellipse");bool edge=false,transparent=false,premultiplied=true;for(auto p:d.layers[1].image->pixels){edge|=p.a>0&&p.a<255;transparent|=p.a==0;premultiplied&=p.r<=p.a&&p.g<=p.a&&p.b<=p.a;}check(edge&&transparent&&premultiplied,"selection copy keeps antialiased transparency and premultiplied colors");
    d=original;d.pixelSelection=marqueeSelection({0,0,3,3},MarqueeShape::Rectangle,false,16,16);layerViaSelectionCopy(d,false,L"Outside");check(d.layers[1].image->at(0,0).a==0,"copy outside source produces transparent selected region");
    d=original;d.layers[0].maskPlacement=Placement{8,2,8,8};d.pixelSelection=marqueeSelection({0,0,3,3},MarqueeShape::Rectangle,false,16,16);layerViaSelectionCopy(d,true,L"Outside mask");check(d.layers[1].image->at(0,0).r==255&&d.layers[1].image->at(0,0).a==255,"independent mask copy uses edge tone outside placement");
    d=original;check(!layerViaSelectionCopy(d,false,L"No selection")&&d.layers.size()==1,"selection-copy command does not replace whole-layer duplicate semantics");
    d.pixelSelection=combinePixelSelection(full,full,PixelSelectionMode::Subtract);check(!layerViaSelectionCopy(d,false,L"Empty")&&d.layers.size()==1,"empty selection copy is a no-op");
    d.pixelSelection=selected;std::atomic<bool> cancel(true);rejects([&]{layerViaSelectionCopy(d,false,L"Cancel",&cancel);},"canceled copy does not commit");check(d.layers.size()==1&&d.pixelSelection==selected&&d.layers[0].image==owner.image,"copy cancellation preserves selection and source");
    Layer group;group.id=newID();group.isGroup=true;group.width=group.height=16;d.layers={group,owner};d.layers[1].parentID=group.id;d.active=1;layerViaSelectionCopy(d,false,L"Child");check(d.layers[2].parentID==group.id,"selection copy inserts into original parent folder");
    d.active=0;d.pixelSelection=selected;check(!layerViaSelectionCopy(d,false,L"Group"),"selection copy does not flatten group content");
}
