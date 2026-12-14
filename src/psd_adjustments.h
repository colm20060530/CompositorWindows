// Included inside comp::psd after Cursor. PSDAdjustments in upstream
// IO/PSD/PSDReader.swift (MIT, Wonder Assembly LLC), with bounded parsing and
// Adobe's version-1 curve bitmap / optional indexed Crv extension handled.
std::shared_ptr<const LayerAdjustment> adjustment(const std::string& key,Cursor c){
    if(c.size>65536)unsupported();
    auto result=std::make_shared<LayerAdjustment>(key=="levl"?AdjustmentKind::Levels:key=="curv"?AdjustmentKind::Curves:AdjustmentKind::Hue);
    auto padding=[&]{if(c.left()>3)unsupported();c.padding();};
    if(key=="levl"){
        c.need(292);if(c.u16()!=2)unsupported();
        for(int channel=0;channel<29;++channel){
            int black=c.u16(),white=c.u16(),outBlack=c.u16(),outWhite=c.u16(),gamma=c.u16();
            if(channel<4){if(black>254||white>255||black>=white||outBlack>255||outWhite>255||gamma<10||gamma>999)bad();
                result->levels.ranges[size_t(channel)]={double(black),gamma/100.,double(white),double(outBlack),double(outWhite)};
            }else if(!((black==0&&white==255&&outBlack==0&&outWhite==255&&gamma==100)||(black==0&&white==0&&outBlack==0&&outWhite==0&&gamma==0)))unsupported();
        }
        if(c.left()>=4){if(c.key()!="Lvls"||c.u16()!=3||c.u16()!=29)unsupported();}padding();
    }else if(key=="curv"){
        // Both the PSD leading point-curve marker and bare ACV point data.
        if(c.left()>=3&&c.data[c.pos]==0&&c.data[c.pos+1]==0&&(c.data[c.pos+2]==1||c.data[c.pos+2]==4))c.skip(1);
        int version=c.u16();if(version!=1&&version!=4)unsupported();unsigned count=c.u16();
        if((version==1&&(count&~15u))||(version==4&&count>4))unsupported();
        auto points=[&]{
            auto n=c.u16();if(n<2||n>19)bad();std::vector<CurvePoint> p;
            for(unsigned i=0;i<n;++i){auto output=c.u16(),input=c.u16();if(input>255||output>255)bad();p.push_back({double(input),double(output)});}
            std::sort(p.begin(),p.end(),[](const auto& a,const auto& b){return a.x<b.x;});
            for(size_t i=1;i<p.size();++i)if(p[i-1].x==p[i].x)bad();
            if(p.front().x!=0)p.insert(p.begin(),{0,p.front().y});if(p.back().x!=255)p.push_back({255,p.back().y});return p;
        };
        for(unsigned i=0;i<4;++i)if(version==1?(count&(1u<<i))!=0:i<count)result->curves.channels[i]=points();
        if(c.left()>=4){
            if(c.key()!="Crv "||c.u16()!=4)unsupported();auto n=c.u32();if(n>4)unsupported();std::set<unsigned> channels;
            for(unsigned i=0;i<n;++i){auto index=c.u16();if(index>3||!channels.insert(index).second)unsupported();result->curves.channels[index]=points();}
        }padding();
    }else {
        if(c.size<100)bad();if(c.u16()!=2)unsupported();auto colorize=c.u8();if(colorize>1)bad();c.skip(1);result->hue.colorize=colorize!=0;
        auto triplet=[&]{return HueAdjustment{double(c.i16()),double(c.i16()),double(c.i16())};};
        auto colored=triplet(),master=triplet();if(result->hue.colorize){if(colored.hue< -180||colored.hue>360)bad();colored.hue=wrapHue(colored.hue);result->hue.adjustments[0]=colored;}else result->hue.adjustments[0]=master;
        for(int i=1;i<7;++i){HueBand band;band.falloffStart=wrapHue(c.i16());band.rangeStart=wrapHue(c.i16());band.rangeEnd=wrapHue(c.i16());band.falloffEnd=wrapHue(c.i16());auto a=triplet();if(!result->hue.colorize){result->hue.bands[size_t(i)]=band;result->hue.adjustments[size_t(i)]=a;}}
        padding();
    }
    if(!result->valid())bad();return result;
}
