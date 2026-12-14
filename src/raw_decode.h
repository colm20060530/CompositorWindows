#pragma once
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include <array>
#include <memory>
#include "raw_white_balance.h"

namespace comp {
// Windows replacement backend; not CIRAWFilter pixel parity. Linear sRGB,
// camera white balance, oriented full frame, no automatic brightness boost.
struct RawLinearImage {
    unsigned width=0,height=0;
    std::string make,model;
    std::vector<uint16_t> rgb;
    // Travels with worker output so the UI can inspect capabilities without
    // opening/unpacking a second session on the window thread.
    RawWhiteBalanceModel whiteBalance;
    bool draft=false;
};
struct RawPreviewBasis {
    RawLinearImage camera;
    std::array<float,4> asShotGains{};
    RawMatrix3 toRGB{};
};
// One unpacked source per worker. Caller serializes access; no UI-thread use.
class RawDecodeSession {
public:
    explicit RawDecodeSession(const std::filesystem::path&,const std::atomic<bool>* cancel=nullptr);
    explicit RawDecodeSession(std::shared_ptr<const std::vector<uint8_t>>,const std::atomic<bool>* cancel=nullptr);
    ~RawDecodeSession();
    RawDecodeSession(const RawDecodeSession&)=delete;
    RawDecodeSession& operator=(const RawDecodeSession&)=delete;
    // nullptr uses camera white balance. Explicit gains are camera-space RGBG,
    // not sRGB multipliers or Kelvin values.
    // previewLimit=0 keeps full resolution; 32..2048 bounds a preview long edge.
    RawLinearImage render(const std::array<float,4>* cameraGains=nullptr,const std::atomic<bool>* cancel=nullptr,unsigned previewLimit=0,double exposure=0);
    const RawWhiteBalanceModel& whiteBalance()const;
    RawLinearImage renderTemperatureTint(RawTemperatureTint,const std::atomic<bool>* cancel=nullptr,unsigned previewLimit=0,double exposure=0);
    RawPreviewBasis previewBasis(const std::atomic<bool>* cancel=nullptr,unsigned limit=800);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    void open(const std::filesystem::path&,const std::atomic<bool>*);
};
RawLinearImage decodeRawAsShotLinear(const std::filesystem::path&,
    const std::atomic<bool>* cancel=nullptr);
}
