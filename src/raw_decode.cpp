#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "raw_decode.h"
#include "../vendor/libraw/libraw/libraw.h"
#include <cstring>
#include <memory>
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <limits>

namespace comp {
namespace {
void stopped(const std::atomic<bool>* flag){
    if(flag&&flag->load(std::memory_order_relaxed))throw std::runtime_error("RAW decoding canceled.");
}
void checked(int error){if(error)throw std::runtime_error(std::string("RAW decoding: ")+libraw_strerror(error));}
void dimensions(unsigned width,unsigned height){
    if(!width||!height||width>16384||height>16384||uint64_t(width)*height>32000000)
        throw std::runtime_error("RAW image exceeds the current image budget.");
}
int progress(void* context,LibRaw_progress,int,int){
    auto flag=static_cast<const std::atomic<bool>*>(context);
    return flag&&flag->load(std::memory_order_relaxed)?1:0;
}
}
// Apply exposure to the normalization denominator before scale_colors clips
// camera channels to 16 bits. Do not apply it again to the sRGB output.
class RawProcessor:public LibRaw {
public:
    double exposure=0;
    RawProcessor(){callbacks.pre_scalecolors_cb=[](void* context){
        auto& raw=*static_cast<RawProcessor*>(static_cast<LibRaw*>(context));
        if(raw.exposure==0)return;
        auto& c=raw.imgdata.color;
        if(c.maximum<=c.black)throw std::runtime_error("Invalid RAW normalization range.");
        double range=double(c.maximum-c.black)*std::exp2(-raw.exposure);
        if(range>double(std::numeric_limits<unsigned>::max()-c.black))throw std::runtime_error("RAW normalization range overflow.");
        c.maximum=c.black+unsigned(std::max(1.,std::round(range)));
    };}
};
struct RawDecodeSession::Impl {
    // LibRaw borrows a buffer stream through the lifetime of the decoder.
    std::shared_ptr<const std::vector<uint8_t>> encoded;
    RawProcessor decoder;
    bool usable=true;
    unsigned longest=0;
    RawWhiteBalanceModel whiteBalance;
};
RawDecodeSession::~RawDecodeSession()=default;
RawPreviewBasis RawDecodeSession::previewBasis(const std::atomic<bool>* cancel,unsigned limit){
    RawPreviewBasis result;
    if(!impl->whiteBalance.supported()){
        // Non-RGB/prebalanced cameras retain as-shot WB. A conservative -3 EV
        // linear-sRGB basis provides exposure/tone drafts; final processing
        // still goes through the decoder with the requested exposure.
        result.camera=render(nullptr,cancel,limit,-3);result.asShotGains={{1,1,1,1}};
        for(size_t i=0;i<3;++i)result.toRGB[i][i]=1;
        return result;
    }
    // Capture the gains actually selected by LibRaw, including white-patch WB.
    render(nullptr,cancel,limit,-3);
    auto& decoder=impl->decoder;
    for(size_t i=0;i<4;++i)result.asShotGains[i]=decoder.imgdata.color.pre_mul[i];
    for(size_t i=0;i<3;++i)for(size_t j=0;j<3;++j)result.toRGB[i][j]=decoder.imgdata.color.rgb_cam[i][j];
    auto& p=decoder.imgdata.params;
    struct Restore{int& value;int before;~Restore(){value=before;}} restore{p.output_color,p.output_color};
    p.output_color=0;
    const std::array<float,4> unity{{1,1,1,1}};
    result.camera=render(&unity,cancel,limit,-3);
    return result;
}
const RawWhiteBalanceModel& RawDecodeSession::whiteBalance()const{return impl->whiteBalance;}
RawLinearImage RawDecodeSession::renderTemperatureTint(RawTemperatureTint value,const std::atomic<bool>* cancel,unsigned previewLimit,double exposure){
    stopped(cancel);
    const auto gains=impl->whiteBalance.gains(value);
    return render(&gains,cancel,previewLimit,exposure);
}
RawDecodeSession::RawDecodeSession(const std::filesystem::path& path,const std::atomic<bool>* cancel):impl(std::make_unique<Impl>()){
    open(path,cancel);
}
RawDecodeSession::RawDecodeSession(std::shared_ptr<const std::vector<uint8_t>> encoded,const std::atomic<bool>* cancel):impl(std::make_unique<Impl>()){
    stopped(cancel);
    if(!encoded||encoded->empty())throw std::runtime_error("Invalid dropped image data.");
    impl->encoded=std::move(encoded);
    open({},cancel);
}
void RawDecodeSession::open(const std::filesystem::path& path,const std::atomic<bool>* cancel){
    stopped(cancel);
    auto& decoder=impl->decoder;
    decoder.set_progress_handler(progress,const_cast<std::atomic<bool>*>(cancel));
    auto& p=decoder.imgdata.params;
    decoder.imgdata.rawparams.max_raw_memory_mb=512;
    p.use_camera_wb=1;
    p.no_auto_bright=1;
    p.output_color=1;
    p.output_bps=16;
    p.gamm[0]=p.gamm[1]=1;
    if(impl->encoded)checked(decoder.open_buffer(impl->encoded->data(),impl->encoded->size()));
    else checked(decoder.open_file(path.c_str()));
    stopped(cancel);
    dimensions(decoder.imgdata.sizes.width,decoder.imgdata.sizes.height);
    impl->longest=std::max(decoder.imgdata.sizes.width,decoder.imgdata.sizes.height);
    checked(decoder.unpack());
    stopped(cancel);
    const auto& id=decoder.imgdata.idata;
    const auto& color=decoder.imgdata.color;
    if(id.colors!=3||std::strncmp(id.cdesc,"RGB",3)!=0||id.is_foveon||color.as_shot_wb_applied){
        impl->whiteBalance=RawWhiteBalanceModel::unavailable("Kelvin controls require an unbalanced three-color RGB RAW.");
    }else{
        // rgb_cam maps daylight-balanced camera channels to linear sRGB.
        // Undo that normalization with the initial pre_mul, then sRGB -> XYZ.
        // Use the effective rgb_cam rather than cam_xyz, which can describe a
        // different profile when LibRaw selected an embedded camera matrix.
        constexpr double xyzRGB[3][3]={{.412453,.357580,.180423},{.212671,.715160,.072169},{.019334,.119193,.950227}};
        bool hasProfile=false;
        for(const auto& row:color.cam_xyz)for(float v:row)hasProfile=hasProfile||v!=0;
        for(const auto& row:color.cmatrix)for(float v:row)hasProfile=hasProfile||v!=0;
        RawMatrix3 matrix{};bool valid=hasProfile;
        for(size_t c=0;c<3;++c){
            valid=valid&&std::isfinite(color.pre_mul[c])&&color.pre_mul[c]>0&&color.rgb_cam[c][3]==0;
            for(size_t row=0;row<3;++row)for(size_t k=0;k<3;++k)
                matrix[row][c]+=xyzRGB[row][k]*color.rgb_cam[k][c]*color.pre_mul[c];
        }
        std::array<double,4> shot{};for(size_t c=0;c<4;++c)shot[c]=color.cam_mul[c];
        // LibRaw may use a stored neutral patch instead of cam_mul. Do not
        // label a cam_mul-derived estimate as the default in that case.
        bool patch=false;for(const auto& row:color.white)for(auto v:row)patch=patch||v!=0;
        if(patch)shot={};
        impl->whiteBalance=valid?RawWhiteBalanceModel::fromCameraToXYZ(matrix,shot):
            RawWhiteBalanceModel::unavailable("Invalid RGB camera calibration.");
    }
    decoder.set_progress_handler(nullptr,nullptr);
}
RawLinearImage RawDecodeSession::render(const std::array<float,4>* cameraGains,const std::atomic<bool>* cancel,unsigned previewLimit,double exposure){
    stopped(cancel);
    if(!std::isfinite(exposure)||exposure < -3||exposure > 3)throw std::invalid_argument("Invalid RAW exposure.");
    if(previewLimit&&(previewLimit<32||previewLimit>2048))throw std::invalid_argument("Invalid RAW preview limit.");
    if(!impl->usable)throw std::runtime_error("RAW session must be reopened after processing failed.");
    if(cameraGains)for(float gain:*cameraGains)if(!std::isfinite(gain)||gain<=0||gain>64)
        throw std::invalid_argument("Invalid camera white balance multiplier.");
    auto& decoder=impl->decoder;
    decoder.exposure=exposure;
    auto& p=decoder.imgdata.params;
    p.half_size=previewLimit&&impl->longest>=2*previewLimit?1:0;
    p.use_camera_wb=cameraGains?0:1;
    p.use_auto_wb=0;
    for(size_t i=0;i<4;++i)p.user_mul[i]=cameraGains?(*cameraGains)[i]:0;
    decoder.set_progress_handler(progress,const_cast<std::atomic<bool>*>(cancel));
    struct ResetCallback{LibRaw& decoder;~ResetCallback(){decoder.set_progress_handler(nullptr,nullptr);}} reset{decoder};
    // A canceled/erroring processing run may alter LibRaw internals. Refuse to
    // reuse it unless the whole render completed; the worker can reopen source.
    impl->usable=false;
    RawLinearImage result;
    result.whiteBalance=impl->whiteBalance;
    result.make=decoder.imgdata.idata.make;
    result.model=decoder.imgdata.idata.model;
    checked(decoder.dcraw_process());
    stopped(cancel);
    int error=0;
    using Buffer=std::unique_ptr<libraw_processed_image_t,decltype(&LibRaw::dcraw_clear_mem)>;
    Buffer output(decoder.dcraw_make_mem_image(&error),&LibRaw::dcraw_clear_mem);
    checked(error);
    if(!output||output->type!=LIBRAW_IMAGE_BITMAP||output->colors!=3||output->bits!=16)
        throw std::runtime_error("RAW decoder returned an unsupported pixel buffer.");
    dimensions(output->width,output->height);
    size_t count=size_t(output->width)*output->height*3;
    if(output->data_size!=count*sizeof(uint16_t))throw std::runtime_error("Invalid RAW pixel buffer length.");
    stopped(cancel);
    result.width=output->width;result.height=output->height;
    result.rgb.resize(count);
    std::memcpy(result.rgb.data(),output->data,count*sizeof(uint16_t));
    // Area average in linear light. A preview never becomes the source of a
    // subsequent render; confirmation always repeats processing the raw data.
    if(previewLimit&&std::max(result.width,result.height)>previewLimit){
        double scale=double(previewLimit)/std::max(result.width,result.height);
        unsigned width=std::max(1u,unsigned(std::lround(result.width*scale)));
        unsigned height=std::max(1u,unsigned(std::lround(result.height*scale)));
        std::vector<uint16_t> reduced(size_t(width)*height*3);
        for(unsigned y=0;y<height;++y){
            stopped(cancel);
            double top=double(y)*result.height/height,bottom=double(y+1)*result.height/height;
            for(unsigned x=0;x<width;++x){
                double left=double(x)*result.width/width,right=double(x+1)*result.width/width;
                double sum[3]={},area=(right-left)*(bottom-top);
                for(unsigned sy=unsigned(top);sy<std::min(result.height,unsigned(std::ceil(bottom)));++sy){
                    double wy=std::min(bottom,double(sy+1))-std::max(top,double(sy));
                    for(unsigned sx=unsigned(left);sx<std::min(result.width,unsigned(std::ceil(right)));++sx){
                        double weight=wy*(std::min(right,double(sx+1))-std::max(left,double(sx)));
                        for(size_t c=0;c<3;++c)sum[c]+=result.rgb[(size_t(sy)*result.width+sx)*3+c]*weight;
                    }
                }
                for(size_t c=0;c<3;++c)reduced[(size_t(y)*width+x)*3+c]=uint16_t(std::clamp(std::lround(sum[c]/area),0L,65535L));
            }
        }
        result.width=width;result.height=height;result.rgb=std::move(reduced);
    }
    stopped(cancel);
    impl->usable=true;
    return result;
}
RawLinearImage decodeRawAsShotLinear(const std::filesystem::path& path,const std::atomic<bool>* cancel){
    RawDecodeSession session(path,cancel);
    return session.render(nullptr,cancel);
}
}
