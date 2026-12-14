#include "../src/raw_white_balance.h"
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
int checks=0;
void check(bool ok,const char* what){++checks;if(!ok)throw std::runtime_error(what);}
template<class F> void rejected(F fn,const char* what){bool failed=false;try{fn();}catch(const std::exception&){failed=true;}check(failed,what);}
bool near(double a,double b,double epsilon){return std::abs(a-b)<=epsilon;}
}
int main(){try{
    using namespace comp;
    // Independent CIE D65 chromaticity; this is not a blackbody at tint=0.
    auto d65=rawTemperatureTint({.3127,.3290});
    check(d65&&near(d65->temperature,6504,10)&&near(d65->tint,9.8,1),"D65 estimate");
    const auto xy=rawWhiteChromaticity({4000,0});
    const double den=1.5-xy.x+6*xy.y;
    check(near(2*xy.x/den,.22511,1e-10)&&near(3*xy.y/den,.33439,1e-10),"4000 K reference uv");
    double worstKelvin=0,worstTint=0;
    for(double kelvin:{2000.,2500.,3200.,4000.,5000.,6500.,8000.,10000.,12000.})for(double tint:{-150.,-50.,0.,50.,150.}){
        RawChromaticity white{};
        try{white=rawWhiteChromaticity({kelvin,tint});}
        catch(const std::invalid_argument&){check(kelvin<=3200&&tint>0,"only nonphysical extreme corners rejected");continue;}
        const auto reverse=rawTemperatureTint(white);
        check(reverse.has_value(),"invertible white point");
        worstKelvin=std::max(worstKelvin,std::abs(reverse->temperature-kelvin));
        worstTint=std::max(worstTint,std::abs(reverse->tint-tint));
        check(near(reverse->temperature,kelvin,.5)&&near(reverse->tint,tint,.01),"temperature/tint round trip");
    }
    const double nan=std::numeric_limits<double>::quiet_NaN(),inf=std::numeric_limits<double>::infinity();
    for(auto bad:{RawTemperatureTint{1999,0},{12001,0},{5000,-151},{5000,151},{nan,0},{5000,nan},{inf,0},{5000,-inf}})
        rejected([&]{rawWhiteChromaticity(bad);},"invalid white balance");
    for(auto bad:{RawChromaticity{0,0},{-1,.3},{.9,.9},{nan,.3},{.3,inf}})check(!rawTemperatureTint(bad),"invalid xy");
    const RawMatrix3 identity{{{{1,0,0}},{{0,1,0}},{{0,0,1}}}};
    auto model=RawWhiteBalanceModel::fromCameraToXYZ(identity,{{1/.95047,1,1/1.08883,1.1}});
    check(model.supported()&&model.asShot().has_value(),"calibration and estimate");
    const auto gains=model.gains({6504,9.8});
    check(near(gains[0],1/.95047,.003)&&near(gains[2],1/1.08883,.003)&&near(gains[3],1.1,1e-6),"XYZ camera neutral gains and second green");
    auto warm=model.gains({12000,0}),cool=model.gains({2000,0});
    check(warm[0]>cool[0]&&warm[2]<cool[2],"temperature correction direction");
    const RawMatrix3 camera{{{{.6,.2,.15}},{{.2,.7,.1}},{{.05,.15,.9}}}};
    auto calibrated=RawWhiteBalanceModel::fromCameraToXYZ(camera,{{2,1,1.5,0}});
    auto actual=calibrated.gains({5000,0});
    auto reconstructed=raw_wb_detail::multiply(camera,{{1/actual[0],1/actual[1],1/actual[2]}});
    auto expected=rawWhiteChromaticity({5000,0});double sum=reconstructed[0]+reconstructed[1]+reconstructed[2];
    check(near(reconstructed[0]/sum,expected.x,1e-7)&&near(reconstructed[1]/sum,expected.y,1e-7),"non-diagonal camera neutral");
    check(actual[3]==actual[1],"missing fourth gain uses green");
    auto missing=RawWhiteBalanceModel::fromCameraToXYZ(identity,{{0,0,0,0}});
    check(missing.supported()&&!missing.asShot(),"missing WB does not invent as-shot temperature");
    for(auto broken:{RawMatrix3{},RawMatrix3{{{{1,0,0}},{{0,1,0}},{{0,0,1e-12}}}},RawMatrix3{{{{nan,0,0}},{{0,1,0}},{{0,0,1}}}}}){
        auto unsupported=RawWhiteBalanceModel::fromCameraToXYZ(broken,{{1,1,1,1}});
        check(!unsupported.supported()&&!unsupported.reason().empty(),"invalid calibration unavailable");
        rejected([&]{unsupported.gains({5000,0});},"unsupported conversion rejects");
    }
    auto negative=RawWhiteBalanceModel::fromCameraToXYZ(RawMatrix3{{{{-1,0,0}},{{0,1,0}},{{0,0,1}}}},{{1,1,1,1}});
    rejected([&]{negative.gains({5000,0});},"negative camera response rejects");
    std::cout<<"RAW white balance: "<<checks<<" checks passed; inverse max error "<<worstKelvin<<" K, "<<worstTint<<" tint\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<" (check "<<checks<<")\n";return 1;}}
