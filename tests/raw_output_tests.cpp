#include "../src/raw_output.h"
#include <iostream>
#include <limits>
int main(){
    int checks=0;
    auto check=[&](bool pass){if(!pass)throw std::runtime_error("RAW output regression failed at "+std::to_string(checks+1));++checks;};
    try{
        comp::RawLinearImage image;image.width=4;image.height=1;
        image.rgb={0,0,0,65535,65535,65535,32768,32768,32768,65535,0,0};
        auto out=comp::rawOutputBGRA(image);
        check(out.size()==16);
        check(out[0]==0&&out[1]==0&&out[2]==0);
        check(out[4]==255&&out[5]==255&&out[6]==255);
        check(out[8]>=187&&out[8]<=189);
        check(out[12]==0&&out[13]==0&&out[14]==255);
        check(out[3]==255&&out[7]==255&&out[11]==255&&out[15]==255);
        check(out==comp::rawOutputBGRA(image));
        auto boosted=comp::rawOutputBGRA(image,0,nullptr,1);
        check(boosted[0]==out[0]&&boosted[4]==out[4]&&boosted[8]>out[8]);
        check(boosted[8]==boosted[9]&&boosted[9]==boosted[10]);
        for(double invalid:{-0.1,1.1,std::numeric_limits<double>::quiet_NaN()}){bool refused=false;try{comp::rawOutputBGRA(image,0,nullptr,invalid);}catch(const std::invalid_argument&){refused=true;}check(refused);}
        auto brighter=comp::rawOutputBGRA(image,1),darker=comp::rawOutputBGRA(image,-1);
        check(brighter[8]>=254&&darker[8]>=136&&darker[8]<=138);
        auto original=image.rgb;comp::rawOutputBGRA(image,-3);check(original==image.rgb);
        for(double invalid:{4.,-4.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
            bool refused=false;try{comp::rawOutputBGRA(image,invalid);}catch(const std::invalid_argument&){refused=true;}check(refused);
        }
        image.rgb.pop_back();bool refused=false;try{comp::rawOutputBGRA(image);}catch(const std::invalid_argument&){refused=true;}check(refused);
        std::atomic<bool> stop{true};refused=false;try{comp::rawOutputBGRA(image,0,&stop);}catch(const std::runtime_error&){refused=true;}check(refused);
        std::cout<<"TOTAL "<<checks<<" RAW output checks passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
