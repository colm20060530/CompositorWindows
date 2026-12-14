#pragma once
#include "latest_preview.h"
#include "raw_decode.h"
#include <optional>

namespace comp {
struct RawPreviewRequest {
    std::optional<std::array<float,4>> cameraGains;
    // Empty preserves the decoder's exact as-shot path. Never reconstruct
    // reset gains from an approximate displayed temperature/tint estimate.
    std::optional<RawTemperatureTint> temperatureTint;
    double exposure=0;
    unsigned limit=800;
    bool draft=false;
};
inline RawLinearImage renderRawDraft(const RawPreviewBasis& basis,const RawPreviewRequest& input,const std::atomic<bool>* cancel){
    if(!std::isfinite(input.exposure)||input.exposure < -3||input.exposure > 3)throw std::invalid_argument("Invalid RAW exposure.");
    auto gains=input.temperatureTint?basis.camera.whiteBalance.gains(*input.temperatureTint):input.cameraGains.value_or(basis.asShotGains);
    double minimum=64;for(float gain:gains){if(!std::isfinite(gain)||gain<=0||gain>64)throw std::invalid_argument("Invalid camera white balance multiplier.");minimum=std::min(minimum,double(gain));}
    const double exposure=8*std::exp2(input.exposure)/minimum;
    RawLinearImage result=basis.camera;result.draft=true;
    for(size_t i=0;i<result.rgb.size();i+=3){
        if((i%3072)==0&&cancel&&cancel->load())throw std::runtime_error("RAW decoding canceled.");
        double camera[3];for(size_t c=0;c<3;++c)camera[c]=std::min(65535.,basis.camera.rgb[i+c]*exposure*gains[c]);
        for(size_t c=0;c<3;++c){double v=0;for(size_t j=0;j<3;++j)v+=basis.toRGB[c][j]*camera[j];result.rgb[i+c]=uint16_t(std::clamp(std::lround(v),0L,65535L));}
    }
    return result;
}
using RawPreviewWorker=LatestPreview<RawPreviewRequest,RawLinearImage>;
inline RawPreviewWorker::Render makeRawPreviewRenderer(std::filesystem::path path){
    // This state is touched by the worker only. A failed LibRaw processing run
    // is discarded before a later retry; successful renders reuse unpacking.
    struct State {std::unique_ptr<RawDecodeSession> session;std::optional<RawPreviewBasis> basis;unsigned basisLimit=0;};
    auto state=std::make_shared<State>();
    return [state,path=std::move(path)](const RawPreviewRequest& input,const std::atomic<bool>* cancel){
        try{
            if(input.cameraGains&&input.temperatureTint)throw std::invalid_argument("Conflicting RAW white balance modes.");
            if(input.temperatureTint)validateRawTemperatureTint(*input.temperatureTint);
            if(!state->session)state->session=std::make_unique<RawDecodeSession>(path,cancel);
            if(input.draft&&input.limit){
                if(!state->basis||state->basisLimit!=input.limit){
                    state->basis=state->session->previewBasis(cancel,input.limit);state->basisLimit=input.limit;}
                return renderRawDraft(*state->basis,input,cancel);
            }
            if(input.temperatureTint)return state->session->renderTemperatureTint(*input.temperatureTint,cancel,input.limit,input.exposure);
            return state->session->render(input.cameraGains?&*input.cameraGains:nullptr,cancel,input.limit,input.exposure);
        }catch(...){state->basis.reset();state->session.reset();throw;}
    };
}
inline std::unique_ptr<RawPreviewWorker> makeRawPreviewWorker(std::filesystem::path path){
    return std::make_unique<RawPreviewWorker>(makeRawPreviewRenderer(std::move(path)));
}
}
