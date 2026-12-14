#include "../src/raw_decode.h"
#include "../src/raw_preview.h"
#include <iostream>
#include <chrono>
#include <algorithm>
#include <limits>
int wmain(int argc,wchar_t** argv){
 try {
  std::atomic<bool> canceled{true};bool rejected=false;
  try{comp::decodeRawAsShotLinear(L"missing.raw",&canceled);}catch(const std::exception&){rejected=true;}
  if(!rejected)return 2;
  if(argc<2)return 3;
  auto image=comp::decodeRawAsShotLinear(argv[1]);
  if(image.rgb.size()!=size_t(image.width)*image.height*3)return 4;
  bool varied=false;for(auto x:image.rgb)if(x!=image.rgb[0]){varied=true;break;}
  if(!varied)return 5;
  comp::RawDecodeSession session(argv[1]);
  auto first=session.render();
  std::array<float,4> gains{{2,1,1,1}};
  auto changed=session.render(&gains);
  auto restored=session.render();
  if(first.rgb!=image.rgb||restored.rgb!=first.rgb||changed.rgb==first.rgb)return 6;
  gains[0]=0;rejected=false;
  try{session.render(&gains);}catch(const std::invalid_argument&){rejected=true;}
  if(!rejected||session.render().rgb!=first.rgb)return 7;
  rejected=false;try{session.render(nullptr,&canceled);}catch(const std::runtime_error&){rejected=true;}
  if(!rejected||session.render().rgb!=first.rgb)return 8;
  auto begin=std::chrono::steady_clock::now();
  auto preview=session.render(nullptr,nullptr,128);
  if(std::max(preview.width,preview.height)!=128||preview.rgb.size()!=size_t(preview.width)*preview.height*3)return 9;
  if(session.render().rgb!=first.rgb)return 10;
  if(session.render(nullptr,nullptr,128).rgb!=preview.rgb)return 11;
  rejected=false;try{session.render(nullptr,nullptr,1);}catch(const std::invalid_argument&){rejected=true;}
  if(!rejected||session.render().rgb!=first.rgb)return 12;
  if(std::abs(double(preview.width)/preview.height-double(first.width)/first.height)>.03)return 13;
  gains={{2,1,1,1}};
  auto tintedPreview=session.render(&gains,nullptr,128);
  if(tintedPreview.rgb==preview.rgb||session.render(&gains).rgb!=changed.rgb)return 14;
  preview.rgb[0]^=65535;
  if(session.render().rgb!=first.rgb)return 15;
  auto small=session.render(nullptr,nullptr,32);
  if(std::max(small.width,small.height)!=32||session.render().rgb!=first.rgb)return 16;
  auto low=session.render(nullptr,nullptr,0,-3),high=session.render(nullptr,nullptr,0,1);
  uint64_t baseSum=0,lowSum=0,highSum=0;
  for(size_t i=0;i<first.rgb.size();++i){baseSum+=first.rgb[i];lowSum+=low.rgb[i];highSum+=high.rgb[i];}
  if(!(lowSum<baseSum&&baseSum<highSum)||session.render().rgb!=first.rgb)return 17;
  for(double bad:{-3.001,3.001,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}){
      rejected=false;try{session.render(nullptr,nullptr,128,bad);}catch(const std::invalid_argument&){rejected=true;}
      if(!rejected)return 20;
  }
  auto upper=session.render(nullptr,nullptr,128,3);
  if(upper.rgb.empty()||session.render().rgb!=first.rgb)return 21;
  const auto& wb=session.whiteBalance();
  if(first.whiteBalance.supported()!=wb.supported())return 31;
  std::cout<<"Kelvin calibration: "<<(wb.supported()?"available":wb.reason())<<"\n";
  if(wb.asShot())std::cout<<"Estimated as-shot: "<<wb.asShot()->temperature<<" K, tint "<<wb.asShot()->tint<<"\n";
  else std::cout<<"Estimated as-shot: unavailable (not invented)\n";
  if(wb.supported()){
      auto basis=session.previewBasis(nullptr,128);
      comp::RawPreviewRequest fast;fast.limit=128;fast.draft=true;
      auto draft=comp::renderRawDraft(basis,fast,nullptr);
      fast.exposure=-2;fast.temperatureTint=comp::RawTemperatureTint{7000,10};
      auto adjustedDraft=comp::renderRawDraft(basis,fast,nullptr);
      if(!draft.draft||draft.width>128||draft.rgb==adjustedDraft.rgb||session.render().rgb!=first.rgb)return 32;
      auto warm=session.renderTemperatureTint({8000,20},nullptr,128,-1);
      auto cool=session.renderTemperatureTint({3000,-20},nullptr,128,-1);
      auto expectedGains=wb.gains({8000,20});
      if(warm.rgb==cool.rgb||warm.rgb!=session.render(&expectedGains,nullptr,128,-1).rgb)return 22;
      if(session.render().rgb!=first.rgb)return 23;
      for(auto invalid:{comp::RawTemperatureTint{1999,0},{12001,0},{5000,151},{5000,-151},{5000,std::numeric_limits<double>::quiet_NaN()}}){
          rejected=false;try{session.renderTemperatureTint(invalid);}catch(const std::invalid_argument&){rejected=true;}
          if(!rejected)return 24;
      }
      rejected=false;try{session.renderTemperatureTint({5000,0},&canceled);}catch(const std::runtime_error&){rejected=true;}
      if(!rejected||session.render().rgb!=first.rgb)return 25;
      if(image.make=="Compositor"){
          // Flat middle of a dim synthetic neutral patch, safely below clipping.
          size_t center=(size_t(first.height/2)*first.width+first.width*3/8)*3;
          auto down=session.render(nullptr,nullptr,0,-1);
          for(size_t c=0;c<3;++c){
              if(std::abs(double(high.rgb[center+c])/first.rgb[center+c]-2)>.01||
                 std::abs(double(down.rgb[center+c])/first.rgb[center+c]-.5)>.01||
                 std::abs(double(low.rgb[center+c])/first.rgb[center+c]-.125)>.005)return 26;
          }
          // A high sensor patch is clipped at default WB, but -3 EV must use
          // sensor headroom, not scale an already clipped RGB16 value by 1/8.
          size_t highlight=(size_t(first.height/2)*first.width+first.width*7/8)*3;
          if(low.rgb[highlight]<=first.rgb[highlight]/8+100)return 27;
          std::cout<<"Synthetic neutral exposure ratios and pre-RGB-clipping headroom: PASS\n";
      }
  }
  auto worker=comp::makeRawPreviewWorker(argv[1]);
  comp::RawPreviewRequest request;request.limit=128;
  for(int i=0;i<25;++i){request.exposure=-3.+i/8.;worker->request(request);}
  auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
  bool received=false;
  while(std::chrono::steady_clock::now()<deadline){
      if(auto result=worker->poll()){
          if(result->error)std::rethrow_exception(result->error);
          if(result->generation!=25||!result->output||result->output->rgb!=session.render(nullptr,nullptr,128).rgb)return 18;
          received=true;break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  if(!received)return 19;
  if(wb.supported()){
      request.temperatureTint=comp::RawTemperatureTint{7000,15};request.exposure=-1;
      const auto expected=session.renderTemperatureTint(*request.temperatureTint,nullptr,128,-1);
      const auto generation=worker->request(request);
      auto waitFor=[&](uint64_t expectedGeneration,bool error,const std::vector<uint16_t>* pixels){
          auto until=std::chrono::steady_clock::now()+std::chrono::seconds(30);
          while(std::chrono::steady_clock::now()<until){
              if(auto result=worker->poll())return result->generation==expectedGeneration&&bool(result->error)==error&&
                  (error||(result->output&&result->output->whiteBalance.supported()&&pixels&&result->output->rgb==*pixels));
              std::this_thread::sleep_for(std::chrono::milliseconds(1));
          }
          return false;
      };
      if(!waitFor(generation,false,&expected.rgb))return 28;
      request.cameraGains=gains;
      if(!waitFor(worker->request(request),true,nullptr))return 29;
      request.cameraGains.reset();request.temperatureTint.reset();request.exposure=0;
      const auto resetPreview=session.render(nullptr,nullptr,128);
      if(!waitFor(worker->request(request),false,&resetPreview.rgb))return 30;
      std::cout<<"Kelvin/tint, exact reset, invalid/cancel and asynchronous retry: PASS\n";
  }
  worker->stop();
  std::cout<<"Preview/full alternation and invalid limit: PASS; total "<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-begin).count()<<" ms\n";
  std::cout<<image.make<<" "<<image.model<<" "<<image.width<<"x"<<image.height<<" linear16: PASS\n";
 }catch(const std::exception& e){std::cerr<<e.what();return 1;}
}

