#pragma once
#include "subject_model.h"
#include <mutex>

namespace comp {
// Cache only the unrefined detection result, keyed by the source image and its
// pixel version. A weak reference must never keep a closed document alive.
class SubjectMaskCache {
    std::mutex mutex_;
    std::weak_ptr<const Image> source_;
    uint64_t version_ = 0;
    std::shared_ptr<GrayImage> mask_;
public:
    template<class Compute>
    std::shared_ptr<GrayImage> get(const std::shared_ptr<const Image>& image,
                                   const std::atomic<bool>* cancel, Compute compute) {
        if (!image) throw std::runtime_error("Missing subject image.");
        if (cancel && cancel->load()) throw std::runtime_error("Image operation canceled.");
        const auto version = image->contentVersion;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (source_.lock() == image && version_ == version && mask_) return mask_;
        }
        auto result = compute();
        if (cancel && cancel->load()) throw std::runtime_error("Image operation canceled.");
        if (!result || result->width != image->width || result->height != image->height)
            throw std::runtime_error("Invalid subject mask.");
        if (image->contentVersion == version) {
            std::lock_guard<std::mutex> lock(mutex_);
            source_ = image; version_ = version; mask_ = result;
        }
        return result;
    }
};
}
