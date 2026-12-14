// Selection.swift amount confirmation. Session defaults, no document edits
// until the cancellable calculation succeeds; one history entry per action.
static int selectionAmounts[3]={1,1,2};
static bool applySelectionAmount(int id,int amount){
    if(app.handleEdit||!app.doc.pixelSelection||app.doc.pixelSelection->empty()||marquee.lassoDraft||marquee.drag||selectingColors())return false;
    auto before=app.doc;auto result=runWandTask(0,0,{},{},[before,id,amount](const std::atomic<bool>* cancel){
        return id==FeatherSelection?featherPixelSelection(before.pixelSelection,amount,before.width,before.height,cancel):resizePixelSelection(before.pixelSelection,id==ExpandSelection?amount:-amount,before.width,before.height,cancel);});
    if(!result)return false;commitPixelSelection(*result);selectionAmounts[id==ExpandSelection?0:id==ContractSelection?1:2]=amount;SetFocus(app.canvas);return true;
}
static void promptSelectionAmount(int id,const std::function<void(ImageSheet&)>& callback={}){
    if(app.handleEdit||!app.doc.pixelSelection||app.doc.pixelSelection->empty()||marquee.lassoDraft||marquee.drag||selectingColors())return;
    ImageSheet f(3);f.amount=selectionAmounts[id==ExpandSelection?0:id==ContractSelection?1:2];f.amountLimit=id==FeatherSelection?250:500;
    f.amountCaption=id==ExpandSelection?L"Expand Selection":id==ContractSelection?L"Contract Selection":L"Feather Selection";
    if(showImageSheet(f,callback))applySelectionAmount(id,f.amount);
}
