// Native equivalent of CanvasRulers and Guides.swift (MIT Compositor).
enum class RulerRegion {None,Horizontal,Vertical,Corner};
static RulerRegion rulerRegion(POINT point){if(!effectiveRulers())return RulerRegion::None;int n=app.u(18);if(point.x<n&&point.y<n)return RulerRegion::Corner;if(point.y<n)return RulerRegion::Horizontal;if(point.x<n)return RulerRegion::Vertical;return RulerRegion::None;}
static bool canEditGuide(){return !app.doc.id.empty()&&!app.locksGuides&&!app.handleEdit&&!app.brushBefore&&!app.moveBefore&&!app.pixelMove&&!app.pixelMoveBusy&&!marquee.drag&&!marquee.lassoDraft&&!crop.rect&&!rangeEdit&&!app.panning;}
static void refreshGuideMenus(){auto menu=editorMenu();if(!menu)return;for(auto item:{std::pair<int,bool>{ShowRulers,app.showsRulers},{ShowGuides,app.showsGuides},{LockGuides,app.locksGuides}})CheckMenuItem(menu,item.first,MF_BYCOMMAND|(item.second?MF_CHECKED:MF_UNCHECKED));EnableMenuItem(menu,ClearGuides,MF_BYCOMMAND|(app.doc.guides.empty()?MF_GRAYED:MF_ENABLED));}
static void cancelGuideDrag(){if(!app.guideEdit)return;app.guideEdit.reset();if(GetCapture()==app.canvas)ReleaseCapture();InvalidateRect(app.canvas,nullptr,FALSE);}
static bool guideCursor(POINT point){
    if(app.guideEdit){SetCursor(LoadCursor(nullptr,app.guideEdit->guide.axis==GuideAxis::Vertical?IDC_SIZEWE:IDC_SIZENS));return true;}
    auto region=rulerRegion(point);if(region!=RulerRegion::None){SetCursor(LoadCursor(nullptr,!canEditGuide()||region==RulerRegion::Corner?IDC_ARROW:region==RulerRegion::Vertical?IDC_SIZEWE:IDC_SIZENS));return true;}
    if(app.tool!=MoveTool||!app.showsGuides||!canEditGuide())return false;double x,y;documentPoint(point.x,point.y,x,y);auto hit=hitCanvasGuide(app.doc.guides,{x,y},5*app.dpi/std::max(app.zoom,.0001));if(!hit)return false;SetCursor(LoadCursor(nullptr,app.doc.guides[*hit].axis==GuideAxis::Vertical?IDC_SIZEWE:IDC_SIZENS));return true;
}
static bool beginGuideAt(POINT point){
    auto region=rulerRegion(point);if(region==RulerRegion::Corner)return true;if(!canEditGuide())return region!=RulerRegion::None;if(region!=RulerRegion::None&&!finishGradient())return true;
    double x,y;documentPoint(point.x,point.y,x,y);CanvasGuide g;bool creating=region!=RulerRegion::None;
    if(creating){g={newID(),region==RulerRegion::Horizontal?GuideAxis::Horizontal:GuideAxis::Vertical,region==RulerRegion::Horizontal?y:x};app.showsGuides=true;g.position=snappedGuidePosition(app.doc,g.position,g.axis,"",app.snapPreference,true,10*app.dpi/std::max(app.zoom,.0001),app.showsGrid,app.layoutGrid);chrome::saveWidth();}
    else {if(app.tool!=MoveTool||!app.showsGuides)return false;auto hit=hitCanvasGuide(app.doc.guides,{x,y},5*app.dpi/std::max(app.zoom,.0001));if(!hit)return false;g=app.doc.guides[*hit];}
    app.guideEdit.emplace(app.doc,g,creating);app.guideStart=point;app.guidePointerMoved=false;SetFocus(app.canvas);SetCapture(app.canvas);guideCursor(point);refreshGuideMenus();InvalidateRect(app.canvas,nullptr,FALSE);return true;
}
static void updateGuideDrag(POINT point){if(!app.guideEdit)return;if(!app.guidePointerMoved&&point.x==app.guideStart.x&&point.y==app.guideStart.y)return;app.guidePointerMoved=true;double x,y;documentPoint(point.x,point.y,x,y);auto& edit=*app.guideEdit;double raw=edit.guide.axis==GuideAxis::Vertical?x:y;edit.guide.position=snappedGuidePosition(edit.before,raw,edit.guide.axis,edit.guide.id,app.snapPreference,app.showsGuides,10*app.dpi/std::max(app.zoom,.0001),app.showsGrid,app.layoutGrid);guideCursor(point);InvalidateRect(app.canvas,nullptr,FALSE);}
static void finishGuideDrag(POINT point){if(!app.guideEdit)return;updateGuideDrag(point);auto edit=std::move(*app.guideEdit);app.guideEdit.reset();if(GetCapture()==app.canvas)ReleaseCapture();if(app.doc.id==edit.before.id&&app.doc.revision==edit.before.revision)if(auto next=edit.finished(rulerRegion(point)!=RulerRegion::None))commit(std::move(*next),app.selection);refreshGuideMenus();InvalidateRect(app.canvas,nullptr,FALSE);refreshBrushPointer();}
static void drawUserGuides(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush,RECT rect){
    if(!app.showsGuides)return;auto guides=app.guideEdit?app.guideEdit->preview():app.doc.guides;double ox,oy;canvasOrigin(ox,oy);float inset=effectiveRulers()?float(app.u(18)):0;brush->SetColor(D2D1::ColorF(0,1,1,.9f));
    for(const auto& g:guides)if(g.axis==GuideAxis::Vertical){float x=float(ox+g.position*app.zoom);target->DrawLine(D2D1::Point2F(x,inset),D2D1::Point2F(x,float(rect.bottom)),brush,app.dpi);}else {float y=float(oy+g.position*app.zoom);target->DrawLine(D2D1::Point2F(inset,y),D2D1::Point2F(float(rect.right),y),brush,app.dpi);}
}
static void drawRulers(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush,RECT rect){
    if(!effectiveRulers())return;float n=float(app.u(18));brush->SetColor(D2D1::ColorF(.2f,.2f,.2f));target->FillRectangle(D2D1::RectF(0,0,float(rect.right),n),brush);target->FillRectangle(D2D1::RectF(0,0,n,float(rect.bottom)),brush);
    if(!app.textFactory)DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(app.textFactory.GetAddressOf()));
    if(app.rulerText&&app.rulerText->GetFontSize()!=8*app.dpi)app.rulerText.Reset();
    if(app.textFactory&&!app.rulerText){app.textFactory->CreateTextFormat(L"Consolas",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,8*app.dpi,L"en-US",&app.rulerText);if(app.rulerText)app.rulerText->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);}
    double ox,oy;canvasOrigin(ox,oy);double step=rulerMajorStep(app.zoom/app.dpi),minor=step/10;
    for(bool horizontal:{true,false}){double origin=horizontal?ox:oy,extent=horizontal?rect.right:rect.bottom,first=std::floor((n-origin)/app.zoom/minor)*minor,last=std::ceil((extent-origin)/app.zoom/minor)*minor;
        for(double v=first;v<=last+.001;v+=minor){float at=float(origin+v*app.zoom);if(at<n)continue;bool major=std::abs(std::remainder(v,step))<.001,mid=!major&&std::abs(std::remainder(v,step/2))<.001;float length=(major?8:mid?5:3)*app.dpi;brush->SetColor(D2D1::ColorF(.62f,.62f,.62f));
            if(horizontal)target->DrawLine(D2D1::Point2F(at,n-length),D2D1::Point2F(at,n),brush,app.dpi);else target->DrawLine(D2D1::Point2F(n-length,at),D2D1::Point2F(n,at),brush,app.dpi);
            if(major&&app.rulerText){auto label=std::to_wstring(int(std::round(v)));brush->SetColor(D2D1::ColorF(.78f,.78f,.78f));if(horizontal)target->DrawText(label.c_str(),UINT32(label.size()),app.rulerText.Get(),D2D1::RectF(at+2*app.dpi,0,at+65*app.dpi,12*app.dpi),brush);else {auto anchor=D2D1::Point2F(n-2*app.dpi,at+2*app.dpi);target->SetTransform(D2D1::Matrix3x2F::Rotation(90,anchor));target->DrawText(label.c_str(),UINT32(label.size()),app.rulerText.Get(),D2D1::RectF(anchor.x,anchor.y,anchor.x+65*app.dpi,anchor.y+12*app.dpi),brush);target->SetTransform(D2D1::Matrix3x2F::Identity());}}
        }
    }
    brush->SetColor(D2D1::ColorF(.08f,.08f,.08f));target->DrawLine(D2D1::Point2F(n,n),D2D1::Point2F(float(rect.right),n),brush,app.dpi);target->DrawLine(D2D1::Point2F(n,n),D2D1::Point2F(n,float(rect.bottom)),brush,app.dpi);
    brush->SetColor(D2D1::ColorF(.2f,.2f,.2f));target->FillRectangle(D2D1::RectF(0,0,n,n),brush);brush->SetColor(D2D1::ColorF(.45f,.45f,.45f));target->DrawLine(D2D1::Point2F(5*app.dpi,n-4*app.dpi),D2D1::Point2F(n-4*app.dpi,5*app.dpi),brush,app.dpi);
}
