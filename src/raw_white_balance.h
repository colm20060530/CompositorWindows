#pragma once
// Temperature/xy conversion adapted from Adobe DNG SDK dng_temperature.cpp.
// Copyright 2006 Adobe Systems Incorporated. All Rights Reserved.
// NOTICE: Adobe permits you to use, modify, and distribute this file in
// accordance with the terms of the Adobe license agreement accompanying it.
// See vendor/dng-temperature/LICENSE and README.md for source and changes.
#include "../vendor/dng-temperature/temperature_table.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace comp {
struct RawTemperatureTint {double temperature=5000,tint=0;};
struct RawChromaticity {double x,y;};
using RawMatrix3=std::array<std::array<double,3>,3>;

inline void validateRawTemperatureTint(RawTemperatureTint value){
    if(!std::isfinite(value.temperature)||value.temperature<2000||value.temperature>12000||
       !std::isfinite(value.tint)||value.tint < -150||value.tint > 150)
        throw std::invalid_argument("RAW white balance must be 2000..12000 K and -150..150 tint.");
}
inline RawChromaticity rawWhiteChromaticity(RawTemperatureTint value){
    validateRawTemperatureTint(value);
    const double r=1e6/value.temperature;
    for(size_t i=0;i<30;++i){
        const auto& a=raw_temperature_detail::table[i];
        const auto& b=raw_temperature_detail::table[i+1];
        if(r>b.r)continue;
        const double f=(b.r-r)/(b.r-a.r);
        double du=f/std::hypot(1.,a.t)+(1-f)/std::hypot(1.,b.t);
        double dv=f*a.t/std::hypot(1.,a.t)+(1-f)*b.t/std::hypot(1.,b.t);
        const double offset=-value.tint/(3000*std::hypot(du,dv));
        const double u=f*a.u+(1-f)*b.u+du*offset;
        const double v=f*a.v+(1-f)*b.v+dv*offset;
        const double den=u-4*v+2;
        RawChromaticity xy{1.5*u/den,v/den};
        if(xy.x<=0||xy.y<=0||xy.x+xy.y>=1)break;
        return xy;
    }
    throw std::invalid_argument("RAW white point is outside the physical chromaticity range.");
}
// Estimate display values only. Reset always uses the original decoder WB path,
// never this inverse approximation. Out-of-range estimates are not clamped.
inline std::optional<RawTemperatureTint> rawTemperatureTint(RawChromaticity xy){
    if(!std::isfinite(xy.x)||!std::isfinite(xy.y)||xy.x<=0||xy.y<=0||xy.x+xy.y>=1)return {};
    const double den=1.5-xy.x+6*xy.y,u=2*xy.x/den,v=3*xy.y/den;
    double lastDistance=0,lastDu=0,lastDv=0;
    for(size_t i=1;i<=30;++i){
        const auto& a=raw_temperature_detail::table[i-1];
        const auto& b=raw_temperature_detail::table[i];
        double du=1/std::hypot(1.,b.t),dv=b.t/std::hypot(1.,b.t);
        const double distance=-(u-b.u)*dv+(v-b.v)*du;
        if(distance<=0){
            if(i==1)return {};
            const double f=-distance/(lastDistance-distance);
            const double temperature=1e6/(a.r*f+b.r*(1-f));
            du=du*(1-f)+lastDu*f;dv=dv*(1-f)+lastDv*f;
            const double tint=-3000*((u-a.u*f-b.u*(1-f))*du+(v-a.v*f-b.v*(1-f))*dv)/std::hypot(du,dv);
            if(!std::isfinite(temperature)||!std::isfinite(tint))return {};
            return RawTemperatureTint{temperature,tint};
        }
        lastDistance=distance;lastDu=du;lastDv=dv;
    }
    return {};
}

namespace raw_wb_detail {
inline std::array<double,3> multiply(const RawMatrix3& a,const std::array<double,3>& b){
    std::array<double,3> out{};
    for(size_t i=0;i<3;++i)for(size_t j=0;j<3;++j)out[i]+=a[i][j]*b[j];
    return out;
}
inline std::optional<RawMatrix3> inverse(const RawMatrix3& m){
    // Pivoted Gauss-Jordan with a condition estimate; do not turn corrupt
    // calibration into plausible-looking Kelvin values.
    double a[3][6]={},norm=0;
    for(size_t i=0;i<3;++i){
        double row=0;
        for(size_t j=0;j<3;++j){if(!std::isfinite(m[i][j]))return {};a[i][j]=m[i][j];row+=std::abs(m[i][j]);}
        norm=std::max(norm,row);a[i][i+3]=1;
    }
    if(norm==0)return {};
    for(size_t k=0;k<3;++k){
        size_t pivot=k;
        for(size_t i=k+1;i<3;++i)if(std::abs(a[i][k])>std::abs(a[pivot][k]))pivot=i;
        if(std::abs(a[pivot][k])<norm*1e-10)return {};
        for(size_t j=0;j<6;++j)std::swap(a[k][j],a[pivot][j]);
        const double divisor=a[k][k];for(double& v:a[k])v/=divisor;
        for(size_t i=0;i<3;++i)if(i!=k){const double f=a[i][k];for(size_t j=0;j<6;++j)a[i][j]-=f*a[k][j];}
    }
    RawMatrix3 out{};double inverseNorm=0;
    for(size_t i=0;i<3;++i){double row=0;for(size_t j=0;j<3;++j){out[i][j]=a[i][j+3];row+=std::abs(out[i][j]);}inverseNorm=std::max(inverseNorm,row);}
    if(!std::isfinite(inverseNorm)||norm*inverseNorm>1e6)return {};
    return out;
}
}

// Immutable calibration captured immediately after unpack, before LibRaw
// normalizes pre_mul during rendering. Three-color RGB cameras only.
class RawWhiteBalanceModel {
public:
    bool supported()const{return xyzToCamera_.has_value();}
    const std::string& reason()const{return reason_;}
    const std::optional<RawTemperatureTint>& asShot()const{return asShot_;}
    static RawWhiteBalanceModel unavailable(std::string reason){RawWhiteBalanceModel out;out.reason_=std::move(reason);return out;}
    static RawWhiteBalanceModel fromCameraToXYZ(const RawMatrix3& matrix,const std::array<double,4>& asShot){
        RawWhiteBalanceModel out;out.xyzToCamera_=raw_wb_detail::inverse(matrix);
        if(!out.supported()){out.reason_="Missing or singular camera color calibration.";return out;}
        out.reason_.clear();
        bool valid=true;for(size_t i=0;i<3;++i)valid=valid&&std::isfinite(asShot[i])&&asShot[i]>0;
        if(valid){
            if(std::isfinite(asShot[3])&&asShot[3]>0)out.greenRatio_=asShot[3]/asShot[1];
            auto xyz=raw_wb_detail::multiply(matrix,{{1/asShot[0],1/asShot[1],1/asShot[2]}});
            const double sum=xyz[0]+xyz[1]+xyz[2];
            if(sum>0)out.asShot_=rawTemperatureTint({xyz[0]/sum,xyz[1]/sum});
        }
        return out;
    }
    std::array<float,4> gains(RawTemperatureTint value)const{
        validateRawTemperatureTint(value);
        if(!supported())throw std::runtime_error(reason_);
        const auto xy=rawWhiteChromaticity(value);
        const auto response=raw_wb_detail::multiply(*xyzToCamera_,{{xy.x/xy.y,1,(1-xy.x-xy.y)/xy.y}});
        for(double v:response)if(!std::isfinite(v)||v<=1e-10)throw std::invalid_argument("White point is outside this camera calibration.");
        std::array<double,4> wide{{response[1]/response[0],1,response[1]/response[2],greenRatio_}};
        std::array<float,4> out{};
        for(size_t i=0;i<4;++i){if(!std::isfinite(wide[i])||wide[i]<=0||wide[i]>64)throw std::invalid_argument("White point requires unsupported camera gains.");out[i]=float(wide[i]);}
        return out;
    }
private:
    std::optional<RawMatrix3> xyzToCamera_;
    std::optional<RawTemperatureTint> asShot_;
    std::string reason_="Camera white balance calibration is unavailable.";
    double greenRatio_=1;
};
}
