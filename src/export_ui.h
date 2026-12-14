// ImageExporter.swift: snapshot rendering and encoding on a worker. Windows
// keeps a staged sibling until the worker has completed and cancellation is
// settled, then atomically replaces the destination on the UI thread.
static bool exportStaged(const fs::path& destination,const std::function<void(const fs::path&,const std::atomic<bool>*)>& write,const std::function<void(QuietTask&)>& started={}){
    if(destination.empty())return false;
    fs::path temporary=destination;temporary+=L".saving-"+wide(newID());
    struct Cleanup {fs::path path;~Cleanup(){std::error_code ignored;fs::remove(path,ignored);}} cleanup{temporary};
    auto completed=runQuietTask<bool>([&](const std::atomic<bool>* stop){
        if(stop->load())throw std::runtime_error("Image export canceled.");
        write(temporary,stop);
        if(stop->load())throw std::runtime_error("Image export canceled.");
        return true;
    },started);
    if(!completed||!*completed)return false;
    replaceExportFile(temporary,destination);return true;
}
static bool exportPNGBackground(const fs::path& destination,const std::function<void(QuietTask&)>& started={}){
    Document snapshot=app.doc;
    return exportStaged(destination,[snapshot](const fs::path& temporary,const std::atomic<bool>* stop){
        HRESULT initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(initialized))throw std::runtime_error("Cannot initialize PNG worker.");
        struct COMGuard{~COMGuard(){CoUninitialize();}} guard;
        if(stop->load())throw std::runtime_error("Image export canceled.");
        auto pixels=composite(snapshot);
        if(stop->load())throw std::runtime_error("Image export canceled.");
        savePNG(pixels,temporary,snapshot.resolution,stop);
    },started);
}
static bool exportJPEGBackground(const fs::path& destination,const std::vector<uint8_t>& bytes,const std::function<void(QuietTask&)>& started={}){
    return exportStaged(destination,[&bytes](const fs::path& temporary,const std::atomic<bool>* stop){
        if(stop->load())throw std::runtime_error("Image export canceled.");
        writeImageBytesAtomic(bytes,temporary);
    },started);
}
