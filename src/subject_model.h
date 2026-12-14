#pragma once
#include "core.h"
#include <filesystem>
namespace comp {
// Windows replacement for Apple Vision. The optional component stays next to
// the executable; inference never downloads files or uploads the user's image.
std::shared_ptr<GrayImage> detectSubject(const Image& image,const std::filesystem::path& component,const std::atomic<bool>* cancel=nullptr);
void prepareEmbeddedSubject(const std::filesystem::path& component);
void prepareEmbeddedObject(const std::filesystem::path& component);
std::shared_ptr<GrayImage> detectObject(const Image& image,double x,double y,const std::filesystem::path& component,const std::atomic<bool>* cancel=nullptr);
}
