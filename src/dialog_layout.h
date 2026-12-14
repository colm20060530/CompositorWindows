// Native dialog action rows. Keep logical edges aligned at fractional DPI.
// Layout runs only when controls are created; parameter preview never moves them.
static void dialogButtonRow(HWND window,float dpi,int left,int top,int width,int height,
                            std::initializer_list<int> ids,int gap=12){
    if(ids.size()==0)return;
    auto px=[&](int value){return int(std::lround(value*dpi));};
    const int count=int(ids.size()),start=px(left),spacing=px(gap);
    const int available=px(left+width)-start-spacing*(count-1);int index=0;
    // Native dialog Tab order follows sibling order. Keep each action group
    // together, starting where its earliest existing member was created.
    HWND previous=nullptr;
    for(HWND control=GetWindow(window,GW_CHILD);control;control=GetWindow(control,GW_HWNDNEXT)){
        bool member=false;for(int id:ids)if(GetDlgItem(window,id)==control){member=true;break;}
        if(member)break;previous=control;
    }
    for(int id:ids){
        int x=start+available*index/count+spacing*index;
        int right=start+available*(index+1)/count+spacing*index;
        if(auto control=GetDlgItem(window,id)){SetWindowPos(control,previous?previous:HWND_TOP,x,px(top),right-x,px(top+height)-px(top),SWP_NOACTIVATE);previous=control;}
        ++index;
    }
}
static void dialogButtonFooter(HWND window,float dpi,int right,int top,int height=32,int width=120){
    dialogButtonRow(window,dpi,right-width*2-12,top,width*2+12,height,{IDCANCEL,IDOK});
}
