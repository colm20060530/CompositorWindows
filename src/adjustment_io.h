// Windows manifest representation of ported LayerAdjustment kinds.
// Included inside namespace comp after keys(). Unknown settings are rejected.
static json writeAdjustment(const LayerAdjustment& a){
    json levels=json::array(),curves=json::array(),hue=json::array(),bands=json::array();
    for(auto r:a.levels.ranges)levels.push_back({r.black,r.gamma,r.white,r.outputBlack,r.outputWhite});
    for(const auto& channel:a.curves.channels){json points=json::array();for(auto p:channel)points.push_back({p.x,p.y});curves.push_back(points);}
    for(auto h:a.hue.adjustments)hue.push_back({h.hue,h.saturation,h.lightness});
    for(auto b:a.hue.bands)bands.push_back(b.handles());
    json j={{"kind",adjustmentName(a.kind)},
        {"levels",{{"channel",int(a.levels.channel)},{"ranges",levels}}},{"curves",{{"channel",int(a.curves.channel)},{"channels",curves}}},
        {"hsvSettings",{{"range",a.hue.range},{"colorize",a.hue.colorize},{"invert",a.hue.invert},{"adjustments",hue},{"bands",bands}}}};
    const auto& s=a.tone;
    if(a.kind==AdjustmentKind::Exposure)j["exposureSettings"]={{"exposure",s.values[0]},{"offset",s.values[1]},{"gamma",s.values[2]}};
    if(a.kind==AdjustmentKind::GradientMap)j["gradientMapSettings"]={{"shadows",s.shadows},{"highlights",s.highlights},{"reversed",s.option}};
    if(a.kind==AdjustmentKind::BlackWhite){json b={{"tint",s.option},{"tintHue",s.values[6]},{"tintSaturation",s.values[7]}};int i=0;for(auto name:{"reds","yellows","greens","cyans","blues","magentas"})b[name]=s.values[i++];j["blackWhiteSettings"]=b;}
    if(a.kind==AdjustmentKind::ColorBalance){json b={{"preserveLuminosity",s.option},{"range",s.range}};int i=0;for(auto name:{"shadowCyanRed","shadowMagentaGreen","shadowYellowBlue","midCyanRed","midMagentaGreen","midYellowBlue","highlightCyanRed","highlightMagentaGreen","highlightYellowBlue"})b[name]=s.values[i++];j["colorBalanceSettings"]=b;}
    if(a.kind==AdjustmentKind::Grain)j["grainSettings"]={{"amount",s.values[0]},{"size",s.values[1]},{"roughness",s.values[2]},{"seed",s.seed}};
    if(a.kind==AdjustmentKind::AddNoise){j["noiseAmount"]=s.values[0];j["noiseGaussian"]=s.gaussian;j["noiseMonochromatic"]=s.option;j["noiseSeed"]=s.seed;}
    if(a.kind==AdjustmentKind::GaussianBlur)j["blurRadius"]=s.values[0];
    if(a.kind==AdjustmentKind::MotionBlur){j["motionAngle"]=s.values[0];j["motionDistance"]=s.values[1];}
    return j;
}
static std::shared_ptr<const LayerAdjustment> readAdjustment(const json& j){
    auto kind=j.at("kind").get<std::string>();int index=0;for(;index<12;++index)if(kind==adjustmentName(AdjustmentKind(index)))break;if(index==12)throw std::runtime_error("Unsupported adjustment kind.");auto a=std::make_shared<LayerAdjustment>(AdjustmentKind(index));
    std::set<std::string> allowed{"kind","levels","curves","hsvSettings"};const char* setting=a->kind==AdjustmentKind::Exposure?"exposureSettings":a->kind==AdjustmentKind::GradientMap?"gradientMapSettings":a->kind==AdjustmentKind::BlackWhite?"blackWhiteSettings":a->kind==AdjustmentKind::ColorBalance?"colorBalanceSettings":a->kind==AdjustmentKind::Grain?"grainSettings":nullptr;if(setting)allowed.insert(setting);if(a->kind==AdjustmentKind::GaussianBlur)allowed.insert("blurRadius");if(a->kind==AdjustmentKind::MotionBlur){allowed.insert("motionAngle");allowed.insert("motionDistance");}if(a->kind==AdjustmentKind::AddNoise)for(auto field:{"noiseAmount","noiseGaussian","noiseMonochromatic","noiseSeed"})allowed.insert(field);keys(j,allowed,"adjustment");
    auto array=[](const json& value,size_t size){if(!value.is_array()||value.size()!=size)throw std::runtime_error("Invalid adjustment settings.");};
    if(j.contains("levels")){const auto& s=j.at("levels");keys(s,{"channel","ranges"},"levels adjustment");a->levels.channel=LevelsChannel(s.at("channel").get<int>());array(s.at("ranges"),4);
        for(int i=0;i<4;++i){const auto& r=s["ranges"][i];array(r,5);a->levels.ranges[i]={r[0].get<double>(),r[1].get<double>(),r[2].get<double>(),r[3].get<double>(),r[4].get<double>()};}}
    if(j.contains("curves")){const auto& s=j.at("curves");keys(s,{"channel","channels"},"curves adjustment");a->curves.channel=LevelsChannel(s.at("channel").get<int>());array(s.at("channels"),4);
        for(int i=0;i<4;++i){const auto& p=s["channels"][i];if(!p.is_array()||p.size()<2||p.size()>32)throw std::runtime_error("Invalid adjustment settings.");a->curves.channels[i].clear();for(const auto& point:p){array(point,2);a->curves.channels[i].push_back({point[0].get<double>(),point[1].get<double>()});}}}
    if(j.contains("hsvSettings")){const auto& s=j.at("hsvSettings");keys(s,{"range","colorize","invert","adjustments","bands"},"hue adjustment");a->hue.range=s.at("range").get<int>();a->hue.colorize=s.at("colorize").get<bool>();a->hue.invert=s.at("invert").get<bool>();array(s.at("adjustments"),7);array(s.at("bands"),7);
        for(int i=0;i<7;++i){const auto& h=s["adjustments"][i];const auto& b=s["bands"][i];array(h,3);array(b,4);a->hue.adjustments[i]={h[0].get<double>(),h[1].get<double>(),h[2].get<double>()};a->hue.bands[i]={b[0].get<double>(),b[1].get<double>(),b[2].get<double>(),b[3].get<double>()};}}
    auto seed=[](const json& value){if(!value.is_number_integer()||value.get<double>()<0||value.get<double>()>4294967295.)throw std::runtime_error("Invalid adjustment seed.");return value.get<uint32_t>();};
    if(setting&&j.contains(setting)&&!j[setting].is_null()){
        const auto& s=j[setting];auto& t=a->tone;
        if(a->kind==AdjustmentKind::Grain){keys(s,{"amount","size","roughness","seed"},"grain adjustment");t.values[0]=s.at("amount").get<double>();t.values[1]=s.at("size").get<double>();t.values[2]=s.at("roughness").get<double>();if(s.contains("seed"))t.seed=seed(s.at("seed"));}
        if(a->kind==AdjustmentKind::Exposure){keys(s,{"exposure","offset","gamma"},"exposure adjustment");t.values[0]=s.at("exposure").get<double>();t.values[1]=s.at("offset").get<double>();t.values[2]=s.at("gamma").get<double>();}
        if(a->kind==AdjustmentKind::GradientMap){keys(s,{"shadows","highlights","reversed"},"gradient map adjustment");array(s.at("shadows"),3);array(s.at("highlights"),3);for(int i=0;i<3;++i){t.shadows[i]=s["shadows"][i].get<double>();t.highlights[i]=s["highlights"][i].get<double>();}t.option=s.at("reversed").get<bool>();}
        if(a->kind==AdjustmentKind::BlackWhite){keys(s,{"reds","yellows","greens","cyans","blues","magentas","tint","tintHue","tintSaturation"},"black white adjustment");int i=0;for(auto name:{"reds","yellows","greens","cyans","blues","magentas","tintHue","tintSaturation"})t.values[i++]=s.at(name).get<double>();t.option=s.at("tint").get<bool>();}
        if(a->kind==AdjustmentKind::ColorBalance){keys(s,{"shadowCyanRed","shadowMagentaGreen","shadowYellowBlue","midCyanRed","midMagentaGreen","midYellowBlue","highlightCyanRed","highlightMagentaGreen","highlightYellowBlue","preserveLuminosity","range"},"color balance adjustment");int i=0;for(auto name:{"shadowCyanRed","shadowMagentaGreen","shadowYellowBlue","midCyanRed","midMagentaGreen","midYellowBlue","highlightCyanRed","highlightMagentaGreen","highlightYellowBlue"})t.values[i++]=s.at(name).get<double>();t.option=s.at("preserveLuminosity").get<bool>();t.range=s.value("range",1);}
    }
    auto present=[&](const char* field){return j.contains(field)&&!j[field].is_null();};
    if(a->kind==AdjustmentKind::GaussianBlur&&present("blurRadius"))a->tone.values[0]=j["blurRadius"].get<double>();
    if(a->kind==AdjustmentKind::MotionBlur){if(present("motionAngle"))a->tone.values[0]=j["motionAngle"].get<double>();if(present("motionDistance"))a->tone.values[1]=j["motionDistance"].get<double>();}
    if(a->kind==AdjustmentKind::AddNoise){if(present("noiseAmount"))a->tone.values[0]=j["noiseAmount"].get<double>();if(present("noiseGaussian"))a->tone.gaussian=j["noiseGaussian"].get<bool>();if(present("noiseMonochromatic"))a->tone.option=j["noiseMonochromatic"].get<bool>();if(present("noiseSeed"))a->tone.seed=seed(j["noiseSeed"]);}
    if(!a->valid())throw std::runtime_error("Invalid adjustment settings.");return a;
}
