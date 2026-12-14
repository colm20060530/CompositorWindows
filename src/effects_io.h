// Included inside comp after strict JSON keys(). LayerEffects.swift Codable names.
static std::shared_ptr<const LayerEffects> readEffects(const json& j){
    keys(j,{"stroke","shadow","colorOverlay","innerShadow","outerGlow","innerGlow"},"layer effects");auto out=std::make_shared<LayerEffects>();
    for(int i=0;i<6;++i){auto key=effectKey(i);if(!j.contains(key)||j[key].is_null())continue;const auto& v=j[key];
        if(i==0)keys(v,{"enabled","size","red","green","blue","opacity","inside"},"stroke effect");else if(i==1||i==3)keys(v,{"enabled","angle","distance","blur","red","green","blue","opacity"},"shadow effect");else if(i==2)keys(v,{"enabled","red","green","blue","opacity"},"overlay effect");else keys(v,{"enabled","size","red","green","blue","opacity"},"glow effect");
        auto e=defaultEffect(EffectKind(i));if(v.contains("enabled")&&!v["enabled"].is_null())e.enabled=v["enabled"].get<bool>();e.opacity=v.at("opacity").get<double>();e.color={v.at("red").get<double>(),v.at("green").get<double>(),v.at("blue").get<double>()};
        if(i==0||i>=4)e.size=v.at("size").get<double>();if(i==0)e.inside=v.at("inside").get<bool>();if(i==1||i==3){e.angle=v.at("angle").get<double>();e.distance=v.at("distance").get<double>();e.blur=v.at("blur").get<double>();}out->items[i]=e;
    }if(!out->valid())throw std::runtime_error("Invalid layer effect settings.");return out;
}
static json writeEffects(const LayerEffects& effects){
    json out=json::object();for(int i=0;i<6;++i)if(auto& e=effects.items[i]){json v={{"enabled",e->enabled},{"red",e->color[0]},{"green",e->color[1]},{"blue",e->color[2]},{"opacity",e->opacity}};if(i==0||i>=4)v["size"]=e->size;if(i==0)v["inside"]=e->inside;if(i==1||i==3){v["angle"]=e->angle;v["distance"]=e->distance;v["blur"]=e->blur;}out[effectKey(i)]=v;}return out;
}
