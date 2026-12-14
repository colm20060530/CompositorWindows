#pragma once
// Native file chooser customization; the mode is committed only after decoding
// and inserting the image successfully. Cancelling this chooser has no effects.
constexpr DWORD ImportSizeControl=0x4901;
static fs::path importSizePath(){return app.settingsPath.wstring()+L".import-size";}
struct ImportChoice {std::vector<fs::path> paths;ImportSize mode=ImportSize::FitCanvas;};
static ImportChoice importDialog(const std::function<void(IFileOpenDialog*,IFileDialogCustomize*)>& inspect={}){
    auto require=[](HRESULT result){if(FAILED(result))throw std::runtime_error("Cannot open import dialog.");};
    ComPtr<IFileOpenDialog> picker;require(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&picker)));
    DWORD flags=0;require(picker->GetOptions(&flags));require(picker->SetOptions(flags|FOS_ALLOWMULTISELECT|FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR|FOS_DONTADDTORECENT));
    std::wstring imagePatterns=std::wstring(L"*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff;*.heic;*.heif;*.svg;*.psd;*.psb;")+RawFilePattern;
    COMDLG_FILTERSPEC filters[]={{tr(L"Images"),imagePatterns.c_str()},{tr(L"All files"),L"*.*"}};
    require(picker->SetFileTypes(2,filters));require(picker->SetTitle(tr(L"Import images as layers")));require(picker->SetOkButtonLabel(tr(L"Import images")));
    // Keep the import folder separate from Open and Export in Windows' chooser.
    static const GUID client={0x18c3763f,0x630b,0x4694,{0xa1,0xb9,0x83,0x18,0x0c,0x81,0x00,0x01}};require(picker->SetClientGuid(client));
    ComPtr<IFileDialogCustomize> custom;require(picker.As(&custom));
    require(custom->StartVisualGroup(0x4900,tr(L"Import size")));require(custom->AddComboBox(ImportSizeControl));
    require(custom->AddControlItem(ImportSizeControl,DWORD(ImportSize::FitCanvas),tr(L"Fit canvas proportionally")));
    require(custom->AddControlItem(ImportSizeControl,DWORD(ImportSize::Original),tr(L"Original size")));
    require(custom->SetSelectedControlItem(ImportSizeControl,DWORD(app.importSize)));
    require(custom->EndVisualGroup());
    require(custom->AddText(0x4902,tr(L"Fit only shrinks oversized images; canvas and original pixels stay unchanged.")));
    require(custom->AddText(0x4903,tr(L"PSD/PSB preserves layers at original coordinates; the size option applies to ordinary images.")));
    require(custom->AddText(0x4904,sourceCapacityText().c_str()));
    if(inspect)inspect(picker.Get(),custom.Get());
    auto result=picker->Show(app.window);if(result==HRESULT_FROM_WIN32(ERROR_CANCELLED))return {};
    require(result);ComPtr<IShellItemArray> items;require(picker->GetResults(&items));DWORD count=0;require(items->GetCount(&count));if(count>512)throw std::runtime_error("Too many files selected for import.");std::vector<fs::path> paths;paths.reserve(count);
    for(DWORD i=0;i<count;++i){ComPtr<IShellItem> item;require(items->GetItemAt(i,&item));PWSTR path=nullptr;require(item->GetDisplayName(SIGDN_FILESYSPATH,&path));std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> owned(path,CoTaskMemFree);paths.emplace_back(path);}DWORD selected=0;
    require(custom->GetSelectedControlItem(ImportSizeControl,&selected));auto mode=ImportSize(selected);
    if(!validImportSize(mode))throw std::runtime_error("Invalid import size mode.");
    return {std::move(paths),mode};
}
