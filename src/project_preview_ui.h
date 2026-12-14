// Windows entry point for the saved Quick Look JPEG.
struct SavedProjectPreview {
    const Image& image;
    std::wstring title;
};

static INT_PTR CALLBACK savedProjectPreviewProc(HWND window,UINT message,WPARAM wp,LPARAM lp){
    auto preview=reinterpret_cast<const SavedProjectPreview*>(GetWindowLongPtr(window,DWLP_USER));
    switch(message){
        case WM_INITDIALOG:{
            preview=reinterpret_cast<const SavedProjectPreview*>(lp);
            SetWindowLongPtr(window,DWLP_USER,lp);
            SetWindowText(window,preview->title.c_str());
            darkFrame(window);
            return TRUE;
        }
        case WM_ERASEBKGND:return TRUE;
        case WM_PAINT:{
            PAINTSTRUCT paint{};
            HDC dc=BeginPaint(window,&paint);
            RECT area{};
            GetClientRect(window,&area);
            FillRect(dc,&area,app.panelBrush);
            InflateRect(&area,-app.u(16),-app.u(16));
            if(preview&&area.right>area.left&&area.bottom>area.top){
                const auto& image=preview->image;
                const double scale=std::min(double(area.right-area.left)/image.width,
                                            double(area.bottom-area.top)/image.height);
                const int width=std::max(1,int(std::lround(image.width*scale)));
                const int height=std::max(1,int(std::lround(image.height*scale)));
                BITMAPINFO info{};
                info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
                info.bmiHeader.biWidth=image.width;
                info.bmiHeader.biHeight=-image.height;
                info.bmiHeader.biPlanes=1;
                info.bmiHeader.biBitCount=32;
                info.bmiHeader.biCompression=BI_RGB;
                SetStretchBltMode(dc,HALFTONE);
                SetBrushOrgEx(dc,0,0,nullptr);
                StretchDIBits(dc,(area.left+area.right-width)/2,(area.top+area.bottom-height)/2,
                              width,height,0,0,image.width,image.height,image.pixels.data(),
                              &info,DIB_RGB_COLORS,SRCCOPY);
            }
            EndPaint(window,&paint);
            return TRUE;
        }
        case WM_COMMAND:
            if(LOWORD(wp)!=IDCANCEL&&LOWORD(wp)!=IDOK)return FALSE;
            EndDialog(window,0);
            return TRUE;
        case WM_CLOSE:
            EndDialog(window,0);
            return TRUE;
    }
    return FALSE;
}

static void showSavedProjectPreview(const std::function<void(IFileOpenDialog*)>& inspect={}){
    auto require=[](HRESULT result){
        if(FAILED(result))throw std::runtime_error("Cannot open dialog.");
    };
    ComPtr<IFileOpenDialog> picker;
    require(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&picker)));
    DWORD flags=0;
    require(picker->GetOptions(&flags));
    require(picker->SetOptions(flags|FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST|FOS_PATHMUSTEXIST|
                               FOS_NOCHANGEDIR|FOS_DONTADDTORECENT));
    const COMDLG_FILTERSPEC filter{tr(L"Compositor project manifest"),L"manifest.json"};
    require(picker->SetFileTypes(1,&filter));
    require(picker->SetTitle(tr(L"Select manifest.json to preview a saved project")));
    if(!app.path.empty()){
        ComPtr<IShellItem> initial;
        if(SUCCEEDED(SHCreateItemFromParsingName(app.path.c_str(),nullptr,IID_PPV_ARGS(&initial))))
            picker->SetFolder(initial.Get());
    }
    if(inspect)inspect(picker.Get());
    const auto selected=picker->Show(app.window);
    if(selected==HRESULT_FROM_WIN32(ERROR_CANCELLED))return;
    require(selected);
    ComPtr<IShellItem> item;
    require(picker->GetResult(&item));
    PWSTR name=nullptr;
    require(item->GetDisplayName(SIGDN_FILESYSPATH,&name));
    const std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> owned(name,CoTaskMemFree);
    const fs::path manifest(name);
    auto result=runQuietTask<std::optional<Image>>([manifest](const std::atomic<bool>* cancel){
        if(cancel->load())return std::optional<Image>{};
        const auto apartment=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        if(FAILED(apartment))throw std::runtime_error("Cannot initialize image decoder.");
        struct Apartment {~Apartment(){CoUninitialize();}} guard;
        return loadSavedProjectPreview(manifest);
    });
    if(!result)return;
    if(!*result){
        app.notice=L"No saved preview. Save the project again if it fits the preview limits.";
        title();
        return;
    }

    const SavedProjectPreview preview{**result,std::wstring(tr(L"Saved project preview"))+
                                      L" - "+manifest.parent_path().filename().wstring()};
    // A standard dialog template with three empty WORD fields for menu, class and title.
    struct alignas(DWORD) PreviewTemplate {DLGTEMPLATE header;WORD menu,className,caption;} dialog{};
    dialog.header.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|DS_MODALFRAME|DS_CENTER;
    dialog.header.cx=310;
    dialog.header.cy=210;
    if(DialogBoxIndirectParamW(app.instance,&dialog.header,app.window,savedProjectPreviewProc,
                               reinterpret_cast<LPARAM>(&preview))==-1)
        throw std::runtime_error("Cannot open dialog.");
}
