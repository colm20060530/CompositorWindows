// Mask/selection operations share the status-only image worker.
static std::optional<PixelSelectionPtr> runQuietSelectionTask(const std::function<PixelSelectionPtr(const std::atomic<bool>*)>& compute){
    if(app.pixelMoveBusy)return {};return runQuietTask<PixelSelectionPtr>(compute);
}
