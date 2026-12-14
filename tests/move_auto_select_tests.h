#pragma once
#include "../src/move_auto_select.h"
static void moveAutoSelectTests(){
    Document d;d.id=newID();d.width=400;d.height=300;d.active=0;auto background=layer(400,300,solid(30,70,120)),red=layer(100,100,solid(220,40,30)),blue=layer(100,100,solid(40,90,220));red.x=150;red.y=100;blue.x=250;blue.y=0;d.layers={background,red,blue};
    auto press=[&](double x,double y,bool automatic,bool control=false,bool shift=false,std::set<std::string> selected={},std::optional<Placement> draft={}){return movePressTarget(d,selected,{x,y},automatic,control,shift,false,draft);};
    auto picked=press(200,150,true);check(picked&&picked->index==1&&picked->picked,"upstream Auto Select picks foreground above selected full-canvas background");
    picked=press(200,150,false);check(picked&&picked->index==0&&!picked->picked,"Auto Select off keeps selected background beneath foreground");
    picked=press(200,150,false,true);check(picked&&picked->index==1&&picked->picked,"Ctrl temporarily enables picking with Auto Select off");
    picked=press(200,150,true,true);check(picked&&picked->index==0&&!picked->picked,"Ctrl temporarily disables picking with Auto Select on");
    picked=press(200,150,true,true,true);check(picked&&picked->index==1&&picked->picked,"Ctrl Shift offers selection extension even when Auto Select is already on");
    d.active=1;picked=press(300,50,false);check(picked&&picked->index==1&&!picked->picked,"disabled Auto Select drags current layer from another image area");
    picked=press(300,50,true);check(picked&&picked->index==2&&picked->picked,"enabled Auto Select picks another nonoverlapping layer");
    picked=press(20,20,false);check(picked&&picked->index==1&&!picked->picked,"empty area outside active layer still moves current selection with Auto Select off");
    d.layers[0].visible=false;picked=press(20,20,true);check(picked&&picked->index==1&&!picked->picked,"empty visible canvas retains active layer rather than clearing it");
    d.layers[1].visible=false;picked=press(200,150,true);check(!picked,"hidden active and no layer under pointer produce no Move target");
    picked=press(300,50,true);check(picked&&picked->index==2&&picked->picked,"hidden active does not prevent picking a different visible layer");
    d.active=-1;picked=press(300,50,true);check(picked&&picked->index==2,"Auto Select can select visible image after active selection was cleared");
    d.active=0;d.layers[0].visible=true;d.layers[1].visible=true;d.layers[1].opacity=0;d.layers[1].image=std::make_shared<Image>(100,100);addMask(d.layers[1],false);
    picked=press(200,150,true);check(picked&&picked->index==1,"upstream bounds picking includes transparent pixels zero opacity and black mask");
    Layer folder;folder.id=newID();folder.isGroup=true;folder.width=400;folder.height=300;auto child=red;child.parentID=folder.id;auto external=red;external.id=newID();
    d.layers={background,folder,external,child};d.active=0;picked=press(200,150,true);check(picked&&picked->index==2,"canvas picking uses hierarchy drawing order instead of flat storage index");
    d.layers[2].visible=false;picked=press(200,150,true);check(picked&&picked->index==3,"visible child inside folder is eligible even if panel folder is collapsed");
    d.layers[1].visible=false;picked=press(200,150,true);check(picked&&picked->index==0,"hidden parent excludes child from canvas auto picking");
    d.layers[1].visible=true;d.layers[2].visible=true;d.active=1;picked=press(200,150,true,false,false,{folder.id});check(picked&&picked->index==1&&!picked->picked,"selected folder keeps shared target when pointer is inside its member box");
    d.layers[2].x=300;d.layers[2].y=10;picked=press(350,60,true,false,false,{folder.id});check(picked&&picked->index==2&&picked->picked,"Auto Select picks external image outside selected folder box");
    picked=press(350,60,false,false,false,{folder.id});check(picked&&picked->index==1&&!picked->picked,"Auto Select off keeps selected folder even outside its shared box");
    picked=press(200,150,false,true,false,{folder.id});check(picked&&picked->index==3&&picked->picked,"Ctrl temporarily drills into a child of the current folder");
    d.active=3;std::set<std::string> multi{child.id,external.id};picked=press(200,150,true,false,false,multi);check(picked&&picked->index==3&&!picked->picked,"multi-selection keeps shared box when clicking one selected member");
    Placement draft=child;draft.x=30;picked=press(350,60,true,true,true,multi,draft);check(picked&&picked->index==3&&!picked->picked,"persistent transform suppresses canvas repicking and selection extension");
    auto solo=d;solo.active=3;solo.layers[2].visible=false;solo.layers[3].mask=std::make_shared<GrayImage>(100,100,uint8_t(255));solo.layers[3].maskLinked=false;solo.layers[3].maskPlacement=Placement{300,10,100,100};
    picked=movePressTarget(solo,{child.id},{350,60},true,false,false,true);check(picked&&picked->index==3&&!picked->picked,"independent selected mask pose is used for retaining its active target");
    Placement rotated;rotated.x=50;rotated.y=50;rotated.width=100;rotated.height=20;rotated.rotation=90;
    check(moveContains(rotated,{105,100})&&!moveContains(rotated,{140,60})&&moveContains(rotated,{100,10}),"rotated rectangle picking includes true local bounds and excludes unrotated bounding area");
    LayerSelection selection;d.active=0;auto revision=d.revision;selectMoveTarget(d,selection,3,false);check(selection.ids==std::set<std::string>{child.id}&&selection.primary==child.id&&d.active==3,"plain canvas pick replaces selection and primary");
    selectMoveTarget(d,selection,2,true);check(selection.ids==multi&&selection.primary==external.id,"Ctrl Shift adds a canvas image and makes it primary");
    selectMoveTarget(d,selection,2,true);check(selection.ids==std::set<std::string>{child.id}&&d.active==3,"Ctrl Shift removes current primary and retains remaining selection");
    selectMoveTarget(d,selection,3,true);check(selection.ids==std::set<std::string>{child.id}&&d.active==3,"Ctrl Shift cannot deselect the last selected canvas layer");
    check(d.revision==revision&&d.layers[3].image==red.image&&samePlacement(d.layers[3],child),"canvas selection changes no revision placement or raster source");
}
