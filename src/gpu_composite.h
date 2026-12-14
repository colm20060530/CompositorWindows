#pragma once
#include <wrl/client.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d3dcompiler.lib")

namespace comp {
// Integer source-over follows compositeRegion, including its opacity lookup.
// Bounded strips keep document dimensions independent of D3D texture limits.
class StripCompositor {
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    Ptr<ID3D11Device> device;
    Ptr<ID3D11DeviceContext> context;
    Ptr<ID3D11ComputeShader> shader;
    Ptr<ID3D11Buffer> parameters;
    Ptr<ID3D11Texture2D> source,target,readback;
    Ptr<ID3D11ShaderResourceView> input;
    Ptr<ID3D11UnorderedAccessView> output;
    static constexpr int side=1024;
    struct Params { unsigned x,y,width,height,scale[256]; };
    static void require(HRESULT result){
        if(FAILED(result))throw std::runtime_error("Direct3D compositor unavailable.");
    }
public:
    explicit StripCompositor(D3D_DRIVER_TYPE driver){
        D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
        require(D3D11CreateDevice(nullptr,driver,nullptr,0,&level,1,D3D11_SDK_VERSION,&device,nullptr,&context));
        static const char code[]=R"(
Texture2D<uint> source : register(t0);
RWTexture2D<uint> target : register(u0);
cbuffer Settings : register(b0) { uint2 origin; uint2 extent; uint4 table[64]; };
uint scaleByte(uint v){return table[v>>2][v&3];}
[numthreads(16,16,1)]
void main(uint3 id:SV_DispatchThreadID){
    if(any(id.xy>=extent))return;
    uint2 pos=origin+id.xy;
    uint src=source[id.xy];
    uint alpha=scaleByte(src>>24);
    if(alpha==0)return;
    uint dst=target[pos];
    uint result=0;
    [unroll] for(uint shift=0;shift<32;shift+=8){
        uint b=scaleByte((src>>shift)&255);
        result|=((b+(((dst>>shift)&255)*(255-alpha)+127)/255)&255)<<shift;
    }
    target[pos]=result;
})";
        Ptr<ID3DBlob> binary,errors;
        require(D3DCompile(code,sizeof(code)-1,nullptr,nullptr,nullptr,"main","cs_5_0",0,0,&binary,&errors));
        require(device->CreateComputeShader(binary->GetBufferPointer(),binary->GetBufferSize(),nullptr,&shader));
        D3D11_BUFFER_DESC cb{};
        cb.ByteWidth=sizeof(Params);cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        require(device->CreateBuffer(&cb,nullptr,&parameters));
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=desc.Height=side;
        desc.MipLevels=desc.ArraySize=desc.SampleDesc.Count=1;
        desc.Format=DXGI_FORMAT_R32_UINT;
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        require(device->CreateTexture2D(&desc,nullptr,&source));
        require(device->CreateShaderResourceView(source.Get(),nullptr,&input));
        desc.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
        require(device->CreateTexture2D(&desc,nullptr,&target));
        require(device->CreateUnorderedAccessView(target.Get(),nullptr,&output));
        desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        require(device->CreateTexture2D(&desc,nullptr,&readback));
        context->CSSetShader(shader.Get(),nullptr,0);
        context->CSSetConstantBuffers(0,1,parameters.GetAddressOf());
        context->CSSetShaderResources(0,1,input.GetAddressOf());
        context->CSSetUnorderedAccessViews(0,1,output.GetAddressOf(),nullptr);
    }
    static bool supported(const Document& doc){
        unsigned count=0;
        for(const auto& l:doc.layers){
            if(!l.visible)continue;
            if(l.isGroup||!l.parentID.empty()||!l.maskSourceID.empty()||l.adjustment||
                (l.mask&&l.maskEnabled)||(l.effects&&l.effects->visible())||l.blend!=Blend::Normal)return false;
            if(!l.image)continue;
            if(l.rotation||l.flipX||l.flipY||l.width!=l.image->width||l.height!=l.image->height||
               l.x!=std::floor(l.x)||l.y!=std::floor(l.y))return false;
            ++count;
        }
        return count>=2;
    }
    Image render(const Document& doc){
        Image image(doc.width,doc.height);

        for(int y=0;y<doc.height;y+=side)for(int x=0;x<doc.width;x+=side){
            int w=std::min(side,doc.width-x),h=std::min(side,doc.height-y);
            // Explicit upload avoids stale edge pixels on drivers that defer UAV clears.
            static const std::vector<unsigned> transparent(side*side);
            context->UpdateSubresource(target.Get(),0,nullptr,transparent.data(),side*4,0);
            for(const auto& l:doc.layers){
                if(!l.visible||!l.image||l.opacity<=0)continue;
                int left=std::max(x,int(l.x)),top=std::max(y,int(l.y));
                int right=std::min(x+w,int(l.x)+l.image->width);
                int bottom=std::min(y+h,int(l.y)+l.image->height);
                if(right<=left||bottom<=top)continue;
                Params p{UINT(left-x),UINT(top-y),UINT(right-left),UINT(bottom-top),{}};
                for(int i=0;i<256;++i)p.scale[i]=unsigned(std::lround(i*l.opacity));
                D3D11_BOX box{0,0,0,p.width,p.height,1};
                context->UpdateSubresource(source.Get(),0,&box,&l.image->at(left-int(l.x),top-int(l.y)),l.image->width*4,0);
                context->UpdateSubresource(parameters.Get(),0,nullptr,&p,0,0);
                context->Dispatch((p.width+15)/16,(p.height+15)/16,1);
            }
            D3D11_BOX area{0,0,0,UINT(w),UINT(h),1};
            context->CopySubresourceRegion(readback.Get(),0,0,0,0,target.Get(),0,&area);
            D3D11_MAPPED_SUBRESOURCE mapped{};
            require(context->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped));
            for(int i=0;i<h;++i)
                memcpy(&image.at(x,y+i),static_cast<const BYTE*>(mapped.pData)+size_t(i)*mapped.RowPitch,w*4);
            context->Unmap(readback.Get(),0);
        }
        return image;
    }
};
// Destroy driver resources before the thread enters TLS teardown under the loader lock.
class PreviewCompositor {
    std::unique_ptr<StripCompositor> gpu;
    bool unavailable=false;
public:
    Image render(const Document& doc,CompositeCache& cache){
        if(!unavailable&&uint64_t(doc.width)*doc.height>=1000000&&StripCompositor::supported(doc)){
            try{
                if(!gpu)gpu=std::make_unique<StripCompositor>(D3D_DRIVER_TYPE_HARDWARE);
                cache=CompositeCache{};
                return gpu->render(doc);
            }catch(const std::exception&){
                gpu.reset();
                unavailable=true;
            }
        }
        return composite(doc,&cache);
    }
};
}
