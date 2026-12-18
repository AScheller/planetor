#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <fstream>
#include <chrono>
#include <filesystem>
#include <cstring>
#include <unordered_map>
#include <mutex>
#include "world.h"
#include "residency.h"
#include "bough.h"
#include "botany.h"
using Microsoft::WRL::ComPtr;
using Res=ComPtr<ID3D12Resource>;
using PSO=ComPtr<ID3D12PipelineState>;
constexpr auto rgba=DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr UINT64 basinBytes=basinWidth*basinWidth*sizeof(float4);
constexpr int UIW=960,UIH=2304;
constexpr int toolCount=22;
struct ToolImage{
    int x=0,y=0,w=0,h=0;
    UINT revision=0;
    std::vector<DWORD> rgb;
};
std::array<ToolImage,toolCount> toolImages;
ToolImage modalImage;
std::vector<int> layerOrder{0}; // zero = main editor, other IDs = page + 1
int uiLeft=0,uiTop=0;
UINT uiRevision=0,uiRight=0,uiBase=0;
constexpr UINT64 patchBytes=sizeof(Patch)*maxPatches,treeBytes=(92160+65536)*sizeof(Tree);
constexpr UINT64 uiBytes=UIW*UIH*4, noiseBytes=N*N*N*4;
int W=1440,H=900;
HWND window;
bool noiseChanged=true,adaptive=true;

float renderScale=1;
void check(HRESULT hr,int line){
    if(FAILED(hr)){
        char msg[256];sprintf_s(msg,"DX12 error 0x%08X (line %d)",unsigned(hr),line);
        throw std::runtime_error(msg);
    }
}
#define DX(x) check((x),__LINE__)
UINT visibleTrees=0,detailedTrees=0;
struct Renderer {
    std::vector<Tree> runs[9];
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12GraphicsCommandList> cmd;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<IDXGISwapChain3> swap;
    ComPtr<ID3D12Fence> fence;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12DescriptorHeap> rtvs,dsv,srvs;
    PSO precipitation,terrain,forestPSO,compose,resolve,terrainShadow,forestShadow,leafShadowPSO;
    PSO cloudsPSO,panelPSO;
    struct CachedPanel{
        Res gpu,staging[2];
        UINT revision=0;
    };
    std::array<CachedPanel,toolCount> toolCache;
    CachedPanel modalCache;
    std::vector<Res> retiredPanels;
    // Two 34 x 34 fields per face, including one texel of seam padding.
    static constexpr int atlasW=80,atlasH=204;
    std::vector<float4> atmosphereData=std::vector<float4>(atlasW*atlasH);
    UINT lastUI=~0u;
    uint64_t climateVersion=UINT64_MAX;
    Res climateAtlas,skyVolume,pine,shadowMap,terrainData,frameUniforms,history[2],drainage;
    uint64_t uploadedBasin=~uint64_t(0);
    Camera previous{};
    Simulation priorSimulation{};
    float4* uniforms=nullptr;
    unsigned historyFrames=0;
    int lastMapMode=0;
    double lastTan=0;
    float lastTime=0;
    unsigned historySlot=0;
    PSO bake;
    TerrainCache tiles;
    Atlas gpuAtlas;
    Res streamBins,streamData,binUpload,reachUpload,specimens,specimenUpload;
    Res detailMaps[2],detailUpload[2];
    void uploadMaterials(){
        if(detailMaps[0])return;
        std::ifstream input("Materials/woodland.bc",std::ios::binary|std::ios::ate);
        if(!input||input.tellg()!=44739200)throw std::runtime_error("Missing or incomplete Materials/woodland.bc");
        input.seekg(0);
        for(int i=0;i<2;i++){
            // BC3 includes height in alpha. BC5 stores DX tangent normals.
            auto format=i?DXGI_FORMAT_BC5_UNORM:DXGI_FORMAT_BC3_UNORM_SRGB;
            auto& tex=detailMaps[i];
            tex=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,2048,2048,4,format,D3D12_RESOURCE_FLAG_NONE,
                       D3D12_RESOURCE_STATE_COPY_DEST,D3D12_HEAP_TYPE_DEFAULT,10);
            auto desc=tex->GetDesc();
            D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout[40];
            UINT rows[40];UINT64 widths[40],bytes=0;
            device->GetCopyableFootprints(&desc,0,40,0,layout,rows,widths,&bytes);
            auto& uploadBuffer=detailUpload[i];uploadBuffer=buffer(bytes);
            char* data;DX(uploadBuffer->Map(0,nullptr,(void**)&data));
            for(UINT sub=0;sub<40;sub++){
                auto& f=layout[sub];
                char* dst=data+f.Offset;
                if(f.Footprint.RowPitch==widths[sub])input.read(dst,rows[sub]*widths[sub]);
                else for(UINT y=0;y<rows[sub];y++)input.read(dst+y*f.Footprint.RowPitch,widths[sub]);
                D3D12_TEXTURE_COPY_LOCATION loc{tex.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
                loc.SubresourceIndex=sub;
                D3D12_TEXTURE_COPY_LOCATION src{uploadBuffer.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
                src.PlacedFootprint=f;
                cmd->CopyTextureRegion(&loc,0,0,0,&src,nullptr);
            }
            uploadBuffer->Unmap(0,nullptr);
            if(!input)throw std::runtime_error("Failed to load material array");
            barrier(tex.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            device->CreateShaderResourceView(tex.Get(),nullptr,handle(srvs.Get(),11+i));
        }
    }
    void uploadNetwork(){
        if(gpuAtlas==world.network)return;
        gpuAtlas=world.network;
        auto transfer=[&](Res& dest,Res& src,const auto& values){
            UINT64 bytes=values.size()*sizeof(values[0]);
            dest=create(D3D12_RESOURCE_DIMENSION_BUFFER,bytes,1,1,DXGI_FORMAT_UNKNOWN,
                D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COPY_DEST);
            src=buffer(bytes);
            void* data;DX(src->Map(0,nullptr,&data));
            memcpy(data,values.data(),bytes);src->Unmap(0,nullptr);
            cmd->CopyBufferRegion(dest.Get(),0,src.Get(),0,bytes);
            barrier(dest.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        };
        if(!specimens)transfer(specimens,specimenUpload,botany::programs());
        transfer(streamBins,binUpload,gpuAtlas->bins);
        transfer(streamData,reachUpload,gpuAtlas->reaches);
    }
    std::vector<Tree> staging=std::vector<Tree>(92160);
    std::vector<RootSpan> rootBatch=std::vector<RootSpan>(32768);
    Res screens[2],lit,material,depth,noise,overlay,upload,ib,leafIB,leafDepth;
    UINT64 serial=0;
    HANDLE event=CreateEvent(nullptr,FALSE,FALSE,nullptr);
    BYTE* mapped=nullptr;
    UINT indexCount=0;
    std::wstring gpu;
    ComPtr<ID3D12QueryHeap> times;
    Res metrics;
    UINT64 frequency;
    double timings[5]{};
    bool flight=false;
    double gpuAverage=0,gpuVariation=0;
    int stableFrames=0;
    float travelBlend=0;
    void adapt(){
        if(!flight||!adaptive){renderScale=1;return;}
        double ms=0;
        for(auto dt:timings)ms+=dt;
        float cap=float(std::min(1.,sqrt(2304000./(W*double(H)))));
        float floor=std::min(cap,std::max(.34f,cap*.67f));
        renderScale=clamp(renderScale,floor,cap);
        if(ms<=0||historyFrames<3)return;
        // Leave headroom for CPU placement and command submission when
        // close foliage fills the screen. Limit one-off scheduling spikes.
        bool close=cam.alt-cam.ground<100 && mapMode!=3;
        double sample=gpuAverage>0?std::min(ms,gpuAverage+5):ms;
        gpuAverage=gpuAverage>0?.83*gpuAverage+.17*sample:sample;
        gpuVariation=.9*gpuVariation+.1*abs(sample-gpuAverage);
        double estimate=gpuAverage+(close?1.35:0.)*gpuVariation;
        if(++stableFrames>8 && estimate>(close?11.65:14.7)){
            renderScale=std::max(floor,renderScale*(close?.935f:.91f));
            stableFrames=0;
        }else if(stableFrames>45 && estimate<(close?9.5:10.4)){
            renderScale=std::min(cap,renderScale*1.04f);
            stableFrames=0;
        }
    }
    void profile(){
        D3D12_QUERY_HEAP_DESC desc{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,6,0};
        DX(device->CreateQueryHeap(&desc,IID_PPV_ARGS(&times)));
        metrics=buffer(6*sizeof(UINT64),true);
        DX(queue->GetTimestampFrequency(&frequency));
    }
    void stamp(int i){if(times)cmd->EndQuery(times.Get(),D3D12_QUERY_TYPE_TIMESTAMP,i);}
    ~Renderer(){
        try{finish();}catch(...){}
        CloseHandle(event);
    }
    // Record into the other allocator and upload arena while the GPU
    // consumes the last frame. Submit only after its fence has retired, so
    // this overlaps CPU work without accumulating a deep input queue.
    ComPtr<ID3D12CommandAllocator> spareAllocator;
    ComPtr<ID3D12DescriptorHeap> shaderHeap,spareHeap;
    Res spareUpload,spareUniforms;
    BYTE* spareMapped=nullptr;
    float4* spareValues=nullptr;
    bool pipelined=false,inFlight=false;
    void finish(){
        if(!inFlight)return;
        if(fence->GetCompletedValue()<serial){
            DX(fence->SetEventOnCompletion(serial,event));
            if(WaitForSingleObject(event,15000)!=WAIT_OBJECT_0)throw std::runtime_error("GPU timeout");
        }
        DX(device->GetDeviceRemovedReason());
        inFlight=false;
        if(times){
            UINT64* t;DX(metrics->Map(0,nullptr,(void**)&t));
            for(int i=0;i<5;i++)timings[i]=double(t[i+1]-t[i])*1000/frequency;
            metrics->Unmap(0,nullptr);
        }
    }
    void prepareFrame(){
        if(inFlight&&(!pipelined||gpuAtlas!=world.network))finish();
        if(!inFlight)return;
        std::swap(allocator,spareAllocator);
        std::swap(upload,spareUpload);std::swap(mapped,spareMapped);
        std::swap(frameUniforms,spareUniforms);std::swap(uniforms,spareValues);
        std::swap(shaderHeap,spareHeap);
    }
    void barrier(ID3D12Resource* res,D3D12_RESOURCE_STATES before,D3D12_RESOURCE_STATES after){
        D3D12_RESOURCE_BARRIER b{};
        b.Transition={res,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,before,after};cmd->ResourceBarrier(1,&b);
    }
    auto handle(ID3D12DescriptorHeap* h,int slot=0){
        auto out=h->GetCPUDescriptorHandleForHeapStart();
        out.ptr+=slot*device->GetDescriptorHandleIncrementSize(h->GetDesc().Type);
        return out;
    }
    Res create(D3D12_RESOURCE_DIMENSION dim,UINT64 w,int h,int d,DXGI_FORMAT fmt,D3D12_RESOURCE_FLAGS flags,
               D3D12_RESOURCE_STATES state,D3D12_HEAP_TYPE type=D3D12_HEAP_TYPE_DEFAULT,UINT16 mipCount=1){
        D3D12_HEAP_PROPERTIES heap{};heap.Type=type;
        D3D12_RESOURCE_DESC desc{dim,0,w,UINT(h),UINT16(d),mipCount,fmt,{1,0},
            dim==D3D12_RESOURCE_DIMENSION_BUFFER?D3D12_TEXTURE_LAYOUT_ROW_MAJOR:D3D12_TEXTURE_LAYOUT_UNKNOWN,flags};
        Res res;DX(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,state,nullptr,IID_PPV_ARGS(&res)));
        return res;
    }
    Res buffer(UINT64 size,bool read=false){
        return create(D3D12_RESOURCE_DIMENSION_BUFFER,size,1,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_FLAG_NONE,
            read?D3D12_RESOURCE_STATE_COPY_DEST:D3D12_RESOURCE_STATE_GENERIC_READ,
            read?D3D12_HEAP_TYPE_READBACK:D3D12_HEAP_TYPE_UPLOAD);
    }
    void targets(){
        historyFrames=0;renderScale=1;gpuAverage=gpuVariation=0;stableFrames=0;
        for(int i=0;i<2;++i){
            DX(swap->GetBuffer(i,IID_PPV_ARGS(&screens[i])));
            device->CreateRenderTargetView(screens[i].Get(),nullptr,handle(rtvs.Get(),i));
        }
        for(int i=0;i<2;++i){
            history[i]=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,W,H,1,DXGI_FORMAT_R16G16B16A16_FLOAT,
                D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            device->CreateRenderTargetView(history[i].Get(),nullptr,handle(rtvs.Get(),4+i));
        }
        skyVolume=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,(W+1)/2,(H+1)/2,1,DXGI_FORMAT_R16G16B16A16_FLOAT,
            D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        device->CreateRenderTargetView(skyVolume.Get(),nullptr,handle(rtvs.Get(),6));
        device->CreateShaderResourceView(skyVolume.Get(),nullptr,handle(srvs.Get(),8));
        lit=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,W,H,1,DXGI_FORMAT_R11G11B10_FLOAT,
            D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        device->CreateRenderTargetView(lit.Get(),nullptr,handle(rtvs.Get(),3));
        device->CreateShaderResourceView(lit.Get(),nullptr,handle(srvs.Get(),4));
        material=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,W,H,1,DXGI_FORMAT_R16G16B16A16_FLOAT,
            D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        device->CreateRenderTargetView(material.Get(),nullptr,handle(rtvs.Get(),2));
        device->CreateShaderResourceView(material.Get(),nullptr,handle(srvs.Get(),1));
        depth=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,W,H,1,DXGI_FORMAT_R32_TYPELESS,
            D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        D3D12_DEPTH_STENCIL_VIEW_DESC ds{DXGI_FORMAT_D32_FLOAT,D3D12_DSV_DIMENSION_TEXTURE2D};
        device->CreateDepthStencilView(depth.Get(),&ds,handle(dsv.Get()));
        D3D12_SHADER_RESOURCE_VIEW_DESC view{DXGI_FORMAT_R32_FLOAT,D3D12_SRV_DIMENSION_TEXTURE2D,D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING};
        view.Texture2D.MipLevels=1;
        device->CreateShaderResourceView(depth.Get(),&view,handle(srvs.Get(),2));
    }
    void resize(int w,int h){
        if(w==W&&h==H)return;
        finish();W=w;H=h;
        for(auto& back:screens)back.Reset();
        DX(swap->ResizeBuffers(2,W,H,rgba,0));targets();
    }
    // Key the bytecode cache on every source file so live shader edits stay safe.
    static uint64_t shaderKey(){
        uint64_t h=14695981039346656037ull;
        for(auto name:{"planet.hlsl","terrain.hlsli","parameters.inc","forest.hlsli","detail.hlsli","clouds.hlsli","growth.hlsli","riverbed.hlsli"}){
            std::ifstream file(std::string("shaders/")+name,std::ios::binary);
            if(!file)throw std::runtime_error(std::string("Missing shader ")+name);
            for(char ch;file.get(ch);)h=(h^static_cast<unsigned char>(ch))*1099511628211ull;
        }
        return h;
    }
    std::unordered_map<std::string,ComPtr<ID3DBlob>> shaderBlobs;
    std::mutex shaderMutex;
    ComPtr<ID3DBlob> compile(const char* entry,const char* profile){
        std::string id=std::string(entry)+"@"+profile;
        {
            std::lock_guard<std::mutex> lock(shaderMutex);
            if(auto it=shaderBlobs.find(id);it!=shaderBlobs.end())return it->second;
        }
        ComPtr<ID3DBlob> blob,error;
        static const auto key=shaderKey();
        std::error_code ec;
        std::filesystem::create_directories("cache",ec);
        auto path=std::filesystem::path("cache")/(std::string(entry)+"-"+std::to_string(key)+".cso");
        if(FAILED(D3DReadFileToBlob(path.c_str(),&blob))){
            HRESULT hr=D3DCompileFromFile(L"shaders/planet.hlsl",nullptr,D3D_COMPILE_STANDARD_FILE_INCLUDE,
                entry,profile,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob,&error);
            if(FAILED(hr)&&error)throw std::runtime_error((char*)error->GetBufferPointer());
            DX(hr);D3DWriteBlobToFile(blob.Get(),path.c_str(),TRUE);
        }
        std::lock_guard<std::mutex> lock(shaderMutex);
        return shaderBlobs[id]=blob;
    }
    void warmShaders(){
        static const std::pair<const char*,const char*> list[]={
            {"bakeCS","cs_5_1"},{"screenVS","vs_5_1"},{"panelPS","ps_5_1"},{"rainVS","vs_5_1"},{"rainPS","ps_5_1"},
            {"volumePS","ps_5_1"},{"terrainShadowVS","vs_5_1"},{"leafShadowVS","vs_5_1"},{"forestShadowVS","vs_5_1"},
            {"shadowPS","ps_5_1"},{"terrainVS","vs_5_1"},{"terrainPS","ps_5_1"},{"forestVS","vs_5_1"},{"materialPS","ps_5_1"},
            {"composePS","ps_5_1"},{"resolvePS","ps_5_1"}
        };
        shaderKey();
        std::vector<std::future<void>> jobs;
        jobs.reserve(std::size(list));
        for(auto [entry,profile]:list)
            jobs.push_back(std::async(std::launch::async,[this,entry,profile](){compile(entry,profile);}));
        for(auto& job:jobs)job.get();
    }
    PSO pipeline(const char* vs,bool scene,bool final=false,int shadow=0,bool volume=false,bool panels=false){
        auto v=compile(vs,"vs_5_1");
        ComPtr<ID3DBlob> p;
        bool falling=strcmp(vs,"rainVS")==0;
        if(shadow!=1)p=compile(panels?"panelPS":falling?"rainPS":volume?"volumePS":shadow?"shadowPS":scene?(strcmp(vs,"terrainVS")==0?"terrainPS":"materialPS"):final?"resolvePS":"composePS","ps_5_1");
        D3D12_GRAPHICS_PIPELINE_STATE_DESC desc{};
        desc.pRootSignature=root.Get();
        desc.VS={v->GetBufferPointer(),v->GetBufferSize()};
        if(p)desc.PS={p->GetBufferPointer(),p->GetBufferSize()};
        desc.SampleMask=UINT_MAX;
        auto& rt=desc.BlendState.RenderTarget[0];
        rt={FALSE,FALSE,D3D12_BLEND_ONE,D3D12_BLEND_ZERO,D3D12_BLEND_OP_ADD,
            D3D12_BLEND_ONE,D3D12_BLEND_ZERO,D3D12_BLEND_OP_ADD,D3D12_LOGIC_OP_NOOP,D3D12_COLOR_WRITE_ENABLE_ALL};
        if(falling||panels){
            rt.BlendEnable=TRUE;rt.SrcBlend=D3D12_BLEND_SRC_ALPHA;rt.DestBlend=D3D12_BLEND_INV_SRC_ALPHA;
        }
        desc.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;
        desc.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;
        desc.RasterizerState.DepthClipEnable=TRUE;
        desc.DepthStencilState.DepthEnable=scene;
        desc.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ALL;
        desc.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_GREATER;
        desc.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        desc.NumRenderTargets=shadow?0:final?2:1;
        if(final)desc.RTVFormats[1]=DXGI_FORMAT_R16G16B16A16_FLOAT;
        bool isCompose=!shadow&&!scene&&!final&&!volume&&!panels&&!falling;
        desc.RTVFormats[0]=shadow?DXGI_FORMAT_UNKNOWN:(volume||scene)?DXGI_FORMAT_R16G16B16A16_FLOAT:isCompose?DXGI_FORMAT_R11G11B10_FLOAT:rgba;
        desc.DSVFormat=scene?DXGI_FORMAT_D32_FLOAT:DXGI_FORMAT_UNKNOWN;
        desc.SampleDesc.Count=1;
        PSO result;DX(device->CreateGraphicsPipelineState(&desc,IID_PPV_ARGS(&result)));return result;
    }
    void init(){
        ComPtr<IDXGIFactory4> factory;DX(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIAdapter1> adapter;
        ComPtr<IDXGIFactory6> factory6;
        if(SUCCEEDED(factory.As(&factory6))){
            for(UINT i=0;factory6->EnumAdapterByGpuPreference(i,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&adapter))==S_OK;i++){
                DXGI_ADAPTER_DESC1 desc{};adapter->GetDesc1(&desc);
                if(!(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)&&
                    SUCCEEDED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)))){
                    gpu=desc.Description;break;
                }
                adapter.Reset();
            }
        }
        if(!device)for(UINT i=0;factory->EnumAdapters1(i,&adapter)==S_OK;i++){
            DXGI_ADAPTER_DESC1 desc{};adapter->GetDesc1(&desc);
            if(!(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)&&
                SUCCEEDED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)))){
                gpu=desc.Description;break;
            }
            adapter.Reset();
        }
        if(!device)throw std::runtime_error("No DX12 graphics adapter found");
        D3D12_COMMAND_QUEUE_DESC q{};
        DX(device->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)));
        DX(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&allocator)));
        DX(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),nullptr,IID_PPV_ARGS(&cmd)));
        DX(cmd->Close());DX(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
        DXGI_SWAP_CHAIN_DESC1 sc{};sc.Width=W;sc.Height=H;sc.Format=rgba;sc.SampleDesc.Count=1;
        sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sc.BufferCount=2;sc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;
        ComPtr<IDXGISwapChain1> chain;
        DX(factory->CreateSwapChainForHwnd(queue.Get(),window,&sc,nullptr,nullptr,&chain));DX(chain.As(&swap));
        DX(factory->MakeWindowAssociation(window,DXGI_MWA_NO_ALT_ENTER));
        auto heap=[&](auto type,UINT count,auto& out,bool visible=false){
            D3D12_DESCRIPTOR_HEAP_DESC desc{type,count,visible?D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE:D3D12_DESCRIPTOR_HEAP_FLAG_NONE,0};
            DX(device->CreateDescriptorHeap(&desc,IID_PPV_ARGS(&out)));
        };
        heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV,7,rtvs);
        heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV,3,dsv);
        heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,15,srvs);
        heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,15,shaderHeap,true);
        heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,15,spareHeap,true);
        targets();
        shadowMap=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,1024,1024,1,DXGI_FORMAT_R32_TYPELESS,
            D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        D3D12_DEPTH_STENCIL_VIEW_DESC depthView{DXGI_FORMAT_D32_FLOAT,D3D12_DSV_DIMENSION_TEXTURE2D};
        device->CreateDepthStencilView(shadowMap.Get(),&depthView,handle(dsv.Get(),1));
        D3D12_SHADER_RESOURCE_VIEW_DESC sunView{DXGI_FORMAT_R32_FLOAT,D3D12_SRV_DIMENSION_TEXTURE2D,D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING};
        sunView.Texture2D.MipLevels=1;
        device->CreateShaderResourceView(shadowMap.Get(),&sunView,handle(srvs.Get(),5));
        leafDepth=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,1024,1024,1,DXGI_FORMAT_R32_TYPELESS,
            D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        device->CreateDepthStencilView(leafDepth.Get(),&depthView,handle(dsv.Get(),2));
        device->CreateShaderResourceView(leafDepth.Get(),&sunView,handle(srvs.Get(),14));
        pine=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,foliageWidth,foliageWidth,1,rgba,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COMMON);
        device->CreateShaderResourceView(pine.Get(),nullptr,handle(srvs.Get(),7));
        drainage=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,basinWidth,basinWidth,1,DXGI_FORMAT_R32G32B32A32_FLOAT,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COMMON);
        device->CreateShaderResourceView(drainage.Get(),nullptr,handle(srvs.Get(),9));
        climateAtlas=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,atlasW,atlasH,1,DXGI_FORMAT_R32G32B32A32_FLOAT,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COMMON);
        device->CreateShaderResourceView(climateAtlas.Get(),nullptr,handle(srvs.Get(),10));
        contacts=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,256,256,1,DXGI_FORMAT_R8G8_UNORM,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COMMON);
        device->CreateShaderResourceView(contacts.Get(),nullptr,handle(srvs.Get(),13));
        upload=buffer(contactOffset+footprints.size());
        DX(upload->Map(0,nullptr,reinterpret_cast<void**>(&mapped)));
        DX(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&spareAllocator)));
        spareUpload=buffer(contactOffset+footprints.size());
        DX(spareUpload->Map(0,nullptr,reinterpret_cast<void**>(&spareMapped)));
        spareUniforms=buffer(256);
        DX(spareUniforms->Map(0,nullptr,reinterpret_cast<void**>(&spareValues)));
        auto data=indices();indexCount=UINT(data.size());
        ib=buffer(indexCount*2);void* dst;
        DX(ib->Map(0,nullptr,&dst));memcpy(dst,data.data(),indexCount*2);ib->Unmap(0,nullptr);
        auto leafGrid=botany::leafIndices();
        leafIB=buffer(leafGrid.size()*2);
        DX(leafIB->Map(0,nullptr,&dst));memcpy(dst,leafGrid.data(),leafGrid.size()*2);leafIB->Unmap(0,nullptr);
        noise=create(D3D12_RESOURCE_DIMENSION_TEXTURE3D,N,N,N,rgba,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COMMON);
        overlay=create(D3D12_RESOURCE_DIMENSION_TEXTURE2D,UIW,UIH,1,DXGI_FORMAT_B8G8R8A8_UNORM,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COMMON);
        device->CreateShaderResourceView(noise.Get(),nullptr,handle(srvs.Get(),0));
        device->CreateShaderResourceView(overlay.Get(),nullptr,handle(srvs.Get(),3));
        terrainData=create(D3D12_RESOURCE_DIMENSION_BUFFER,maxPatches*33ull*33*12,1,1,DXGI_FORMAT_UNKNOWN,
            D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
        frameUniforms=buffer(256);
        DX(frameUniforms->Map(0,nullptr,reinterpret_cast<void**>(&uniforms)));
        D3D12_ROOT_PARAMETER params[12]{};
        params[11].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;params[11].Descriptor={21,0};
        params[10].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;params[10].Descriptor={16,0};
        params[8].ParameterType=params[9].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        params[8].Descriptor={13,0};params[9].Descriptor={14,0};
        params[7].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;
        params[7].Descriptor={2,0};
        params[5].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        params[5].Descriptor={8,0};
        params[6].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;
        params[6].Descriptor={0,0};
        params[4].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;
        params[4].Descriptor={1,0};
        params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        params[0].Constants={0,0,36};
        for(UINT i=1;i<=2;++i){params[i].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;params[i].Descriptor={i-1,0};}
        D3D12_DESCRIPTOR_RANGE range[]={{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,6,2,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,4,9,0,6},{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,1,15,0,10},{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,4,17,0,11}};
        params[3].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        params[3].DescriptorTable={4,range};
        D3D12_STATIC_SAMPLER_DESC samp{};
        samp.Filter=D3D12_FILTER_MIN_MAG_MIP_LINEAR;samp.MaxAnisotropy=1;
        samp.AddressU=samp.AddressV=samp.AddressW=D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        samp.ComparisonFunc=D3D12_COMPARISON_FUNC_ALWAYS;samp.MaxLOD=D3D12_FLOAT32_MAX;
        D3D12_STATIC_SAMPLER_DESC samplers[]={samp,samp};
        auto& pcf=samplers[1];
        pcf.ShaderRegister=1;pcf.Filter=D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
        pcf.AddressU=pcf.AddressV=pcf.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        pcf.ComparisonFunc=D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        D3D12_ROOT_SIGNATURE_DESC desc{12,params,2,samplers,D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
        ComPtr<ID3DBlob> sig,err;
        DX(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&sig,&err));
        DX(device->CreateRootSignature(0,sig->GetBufferPointer(),sig->GetBufferSize(),IID_PPV_ARGS(&root)));
        warmShaders();
        auto cs=compile("bakeCS","cs_5_1");
        D3D12_COMPUTE_PIPELINE_STATE_DESC bakeDesc{};
        bakeDesc.pRootSignature=root.Get();
        bakeDesc.CS={cs->GetBufferPointer(),cs->GetBufferSize()};
        DX(device->CreateComputePipelineState(&bakeDesc,IID_PPV_ARGS(&bake)));
        panelPSO=pipeline("screenVS",false,false,0,false,true);
        precipitation=pipeline("rainVS",false);
        cloudsPSO=pipeline("screenVS",false,false,0,true);
        terrainShadow=pipeline("terrainShadowVS",true,false,1);
        leafShadowPSO=pipeline("leafShadowVS",true,false,2);
        forestShadow=pipeline("forestShadowVS",true,false,2);
        terrain=pipeline("terrainVS",true);forestPSO=pipeline("forestVS",true);compose=pipeline("screenVS",false);resolve=pipeline("screenVS",false,true);
    }
    void copyTexture(Res& dest,UINT64 offset,const void* bytes,UINT64 size){
        auto d=dest->GetDesc();
        if(dest.Get()==overlay.Get()){
            d.Height=UINT(size/(UIW*4));
            d.Width=std::max(64u,(uiRight+63u)&~63u);
            for(UINT row=0;row<d.Height;++row)
                memcpy(mapped+offset+row*d.Width*4,static_cast<const BYTE*>(bytes)+row*UIW*4,d.Width*4);
        }else memcpy(mapped+offset,bytes,size);
        D3D12_TEXTURE_COPY_LOCATION src{upload.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        src.PlacedFootprint={offset,{d.Format,UINT(d.Width),d.Height,d.DepthOrArraySize,UINT(d.Width)*(d.Format==DXGI_FORMAT_R32G32B32A32_FLOAT?16u:d.Format==DXGI_FORMAT_R8_UNORM?1u:d.Format==DXGI_FORMAT_R8G8_UNORM?2u:4u)}};
        D3D12_TEXTURE_COPY_LOCATION target{dest.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        auto read=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE|D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        barrier(dest.Get(),serial?read:D3D12_RESOURCE_STATE_COMMON,D3D12_RESOURCE_STATE_COPY_DEST);
        cmd->CopyTextureRegion(&target,0,0,0,&src,nullptr);
        barrier(dest.Get(),D3D12_RESOURCE_STATE_COPY_DEST,read);
    }
    // Red holds 32 m of fine contact occlusion. Green stores the accumulated
    // crown cover over 128 m, independent of the current view direction.
    Res contacts;
    static constexpr UINT64 contactOffset=patchBytes+treeBytes+uiBytes+noiseBytes+1024+foliageBytes+basinBytes+atlasW*atlasH*sizeof(float4);
    std::array<uint8_t,256*256*2> footprints{};
    void contactPass(Tree* batch,UINT nearby,UINT shrubs,UINT grasses,UINT stones,V anchor,V floorOffset){
        if(serial&&(mapMode==3||cam.alt-cam.ground>=64))return;
        footprints.fill(0);
        auto stampFoot=[&](V p,float radius,float strength,int channel=0){
            float scale=channel?2.f:8.f;
            float x=float(p.dot(cam.east))*scale+127.5f,y=float(p.dot(cam.north))*scale+127.5f;
            float r=radius*scale;
            if(r<.5f||x<-r||y<-r||x>255+r||y>255+r)return;
            for(int j=std::max(0,int(y-r));j<=std::min(255,int(y+r));j++)
                for(int i=std::max(0,int(x-r));i<=std::min(255,int(x+r));i++){
                    float a=1-((x-i)*(x-i)+(y-j)*(y-j))/(r*r);
                    if(a<=0)continue;
                    auto& tap=footprints[(j*256+i)*2+channel];
                    if(channel)tap+=uint8_t((255-tap)*strength*a*a);
                    else tap=std::max(tap,uint8_t(strength*a*a));
                }
        };
        float leaf=climate::canopy(cam.up,float(cam.ground),climate::at(cam.up,cam.ground)).leaf;
        for(auto& tree:trees){
            auto [a,b]=tree;
            V p=anchor+V{a.x,a.y,a.z};
            if(p.dot(p)>125*125)continue;
            float age=std::max(0.f,world.standAge-42*(1-b.x)*(1-b.x)*(1-b.x));
            float height=a.w*development(age,b.y,world.growthRate);
            float cover=clamp(.65f+.25f*leaf,.4f,.9f)*smoothstep(1.f,6.f,height);
            stampFoot(p,.44f*height*world.treeWidth*world.crownSpread,cover,1);
        }
        for(UINT i=0;i<nearby;i++){
            auto [a,b]=batch[i];
            float age=std::max(0.f,world.standAge-42*(1-b.x)*(1-b.x)*(1-b.x));
            stampFoot(anchor+V{a.x,a.y,a.z},.073f*a.w*development(age,b.y,world.growthRate),222);
        }
        for(UINT i=0;i<grasses+stones;i++){
            auto a=batch[i<grasses?51200+i:92159-(i-grasses)].base;
            stampFoot(floorOffset+V{a.x,a.y,a.z},a.w<0?-1.5f*a.w:a.w*.91f,a.w<0?248.f:i<shrubs?178.f:87.f);
        }
        copyTexture(contacts,contactOffset,footprints.data(),footprints.size());
    }
    // Each floating page is a small local GPU buffer. Retain the old
    // allocations through the preceding submission's fence when resizing.
    void drawPanels(){
        bool open[toolCount+1]{};
        for(int id:layerOrder)open[id]=true;
        for(int i=0;i<toolCount;i++)if(!open[i+1]&&toolCache[i].gpu){
            auto& cache=toolCache[i];
            retiredPanels.push_back(std::move(cache.gpu));
            for(auto& stagingBuffer:cache.staging)retiredPanels.push_back(std::move(stagingBuffer));
            cache.revision=0;
        }
        if(!modalImage.w&&modalCache.gpu){
            retiredPanels.push_back(std::move(modalCache.gpu));
            for(auto& stagingBuffer:modalCache.staging)retiredPanels.push_back(std::move(stagingBuffer));
            modalCache.revision=0;
        }
        if(!uiBase&&!modalImage.w)return;
        cmd->SetPipelineState(panelPSO.Get());
        auto drawCached=[&](const ToolImage& src,CachedPanel& slot){
            if(!src.w||!src.h)return;
            if(slot.revision!=src.revision){
                UINT64 bytes=UINT64(src.w)*src.h*4;
                UINT64 capacity=(bytes+262143)&~UINT64(262143);
                auto& panelUpload=slot.staging[serial&1];
                if(!panelUpload||panelUpload->GetDesc().Width<bytes)panelUpload=buffer(capacity);
                void* data;DX(panelUpload->Map(0,nullptr,&data));
                memcpy(data,src.rgb.data(),bytes);panelUpload->Unmap(0,nullptr);
                if(!slot.gpu||slot.gpu->GetDesc().Width<bytes){
                    if(slot.gpu)retiredPanels.push_back(std::move(slot.gpu));
                    slot.gpu=create(D3D12_RESOURCE_DIMENSION_BUFFER,capacity,1,1,DXGI_FORMAT_UNKNOWN,
                                    D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COPY_DEST);
                }else barrier(slot.gpu.Get(),D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);
                cmd->CopyBufferRegion(slot.gpu.Get(),0,panelUpload.Get(),0,bytes);
                barrier(slot.gpu.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                slot.revision=src.revision;
            }
            D3D12_RECT clip{src.x,src.y,src.x+src.w,src.y+src.h};
            cmd->RSSetScissorRects(1,&clip);
            float4 bounds{float(src.x),float(src.y),float(src.w),float(src.h)};
            cmd->SetGraphicsRoot32BitConstants(0,4,&bounds,0);
            cmd->SetGraphicsRootShaderResourceView(11,slot.gpu->GetGPUVirtualAddress());
            cmd->DrawInstanced(3,1,0,0);
        };
        if(uiBase)for(int id:layerOrder){
            if(id){
                drawCached(toolImages[id-1],toolCache[id-1]);
                continue;
            }
            int x=uiLeft,y=uiTop,w=uiRight,h=uiBase;
            D3D12_RECT clip{x,y,x+w,y+h};
            cmd->RSSetScissorRects(1,&clip);
            float4 bounds{float(x),float(y),float(w),0.f};
            cmd->SetGraphicsRoot32BitConstants(0,4,&bounds,0);
            cmd->SetGraphicsRootShaderResourceView(11,upload->GetGPUVirtualAddress());
            cmd->DrawInstanced(3,1,0,0);
        }
        if(modalImage.w)drawCached(modalImage,modalCache);
    }
    void draw(float time,const void* ui,const std::string& capture="",bool present=true){
        prepareFrame();
        DX(allocator->Reset());DX(cmd->Reset(allocator.Get(),nullptr));
        stamp(0);
        adapt();
        int rw=std::max(1,int(round(W*renderScale))),rh=std::max(1,int(round(H*renderScale)));
        uniforms[5]={float(W),float(H),float(uiLeft),float(uiTop)};
        auto current=swap->GetCurrentBackBufferIndex();
        auto back=screens[current].Get();
        uploadNetwork();uploadMaterials();
        UINT dirty=tiles.bind();
        V motion=cam.up*(R+cam.alt)-previous.up*(R+previous.alt);
        Simulation snapshot=world;
        float ageDelta=abs(world.standAge-priorSimulation.standAge);
        if(world.yearRate!=0)snapshot.standAge=priorSimulation.standAge;
        if(world.dayRate!=0)snapshot.sun=priorSimulation.sun;
        bool edited=memcmp(&snapshot,&priorSimulation,sizeof(snapshot))!=0;
        priorSimulation=world;
        if(lastMapMode!=mapMode){lastMapMode=mapMode;historyFrames=0;}
        if(edited||noiseChanged||cam.forward.dot(previous.forward)<.93||motion.len()>std::max(28.,.15*(cam.alt-cam.ground))
            ||time<lastTime||abs(lastTan-fovTan)>.04)historyFrames=0;
        if(!historyFrames){previous=cam;lastTan=fovTan;motion={};}
        static const float jitter[8][2]={{0,-.167f},{-.25f,.167f},{.25f,-.389f},{-.375f,-.056f},
            {.125f,.278f},{-.125f,-.278f},{.375f,.056f},{-.4375f,.389f}};
        auto j=jitter[historyFrames%8];
        float travelTarget=smoothstep(.15f,.95f,float(motion.len()));
        travelBlend=historyFrames?travelBlend+(travelTarget-travelBlend)*(travelTarget>travelBlend?.28f:.07f):0;
        float overlap=std::min(.65f,world.lodBlend*(1.32f+.30f*travelBlend));
        uniforms[0]=pack(previous.forward,lastTan);
        uniforms[1]=pack(previous.right,aspect);
        uniforms[2]=pack(previous.top);
        uniforms[3]=pack(motion,historyFrames);
        uniforms[4]={j[0]+.0546875f,j[1],float(historyFrames%8),time-lastTime};
        previous=cam;lastTan=fovTan;lastTime=time;++historyFrames;
        device->CreateShaderResourceView(history[1-historySlot].Get(),nullptr,handle(srvs.Get(),6));
        if(!patches.empty())memcpy(mapped,patches.data(),sizeof(Patch)*patches.size());
        // A crown can intersect both frusta. Pack camera-only, shared and
        // shadow-only runs consecutively, so each tree is uploaded just once.
        Tree* batch=staging.data();
        for(auto& bin:runs)bin.clear();
        V anchor=(forestOrigin-cam.up)*R-cam.up*cam.alt;
        V light=cam.light(),sx=light.cross(abs(light.y)<.8?V{0,1,0}:V{1,0,0}).unit(),sy=sx.cross(light);
        double span=clamp((cam.alt-cam.ground)*3+48,48.,2800.);
        bool casting=mapMode!=3&&cam.alt-cam.ground<3000&&world.shadows>0&&cam.up.dot(light)>-.09;
        double tx=aspect*fovTan,ty=fovTan,ex=sqrt(1+tx*tx),ey=sqrt(1+ty*ty);
        auto visible=[&](V p,double radius){
            double z=p.dot(cam.forward);
            return z+radius>0&&abs(p.dot(cam.right))<=z*tx+radius*ex&&abs(p.dot(cam.top))<=z*ty+radius*ey;
        };
        double spread=world.treeWidth*world.crownSpread;
        double crown=sqrt(.36+spread*spread*.36);
        if(mapMode!=3)for(auto& t:trees){
            auto a=t.base;
            V p=anchor+V{a.x,a.y,a.z};
            double d2=p.dot(p);
            if(d2>=770*770)continue;
            V center=p+cam.up*(a.w*.48);
            double radius=crown*a.w+2;
            bool view=visible(center,radius);
            bool shadow=casting&&abs(center.dot(sx))<span+radius&&abs(center.dot(sy))<span+radius;
            if(!view&&!shadow)continue;
            int lod=d2<world.macroRange*world.macroRange&&view?0:d2<world.nearTrees*world.nearTrees?1:2;
            runs[lod*3+(view?int(shadow):2)].push_back(t);
        }
        UINT begin[10]{};
        for(int i=0;i<9;i++){
            std::copy(runs[i].begin(),runs[i].end(),batch+begin[i]);
            begin[i+1]=begin[i]+UINT(runs[i].size());
        }
        visibleTrees=begin[2]+begin[5]-begin[3]+begin[8]-begin[6];
        detailedTrees=begin[2];
        UINT grasses=0,farGrass=0,stones=0;
        bool localShadows=casting&&world.leafShadow>0&&cam.alt-cam.ground<12;
        auto isShrub=[&](const Tree& t){
            float f=t.base.w*137.21f*3.13f;
            return f-floorf(f)<world.shrubCover*(.05f+.28f*t.biology.x);
        };
        auto isFern=[](const Tree& t){
            float f=t.base.w*137.21f*1.72f;
            return t.biology.x>.44f&&f-floorf(f)<.27f;
        };
        // One independent run for the small shadow map. Retain off-screen
        // casters for nearby receivers, including foliage just behind the eye.
        UINT shadeStart=UINT(51200+groundCover.size()),shadeCount=0;
        V floorOffset=(floorOrigin-cam.up)*R-cam.up*cam.alt;
        if(mapMode!=3)for(auto& item:groundCover){
            auto a=item.base;
            V p=V{a.x,a.y,a.z}+floorOffset;
            double d2=p.dot(p);
            if(localShadows&&a.w>0&&d2<144&&abs(p.dot(sx))<6+3.7*a.w&&abs(p.dot(sy))<6+3.7*a.w)
                batch[shadeStart+shadeCount++]=item;
            if(d2>=66*66||!visible(p,abs(a.w)*3.7+1.5))continue;
            if(a.w<0)batch[92159-stones++]=item;
            else if(d2<std::max(256.f,world.macroRange*world.macroRange)||isShrub(item)||isFern(item))batch[51200+grasses++]=item;
            else batch[51200+groundCover.size()-1-farGrass++]=item;
        }
        assert(shadeStart+shadeCount<=92160-stones);
        auto shadeBushes=std::partition(batch+shadeStart,batch+shadeStart+shadeCount,isShrub);
        UINT shadeShrubs=UINT(shadeBushes-(batch+shadeStart));
        auto fernDetail=[&](const Tree& t){
            auto a=t.base;
            V p=V{a.x,a.y,a.z}+floorOffset;
            return isFern(t)&&p.dot(p)<std::min(64.f,world.macroRange*world.macroRange);
        };
        auto shadeFerns=std::partition(shadeBushes,batch+shadeStart+shadeCount,fernDetail);
        auto firstGrass=batch+51200;
        auto bushes=std::partition(firstGrass,firstGrass+grasses,[&](const Tree& t){
            auto a=t.base;
            V p=V{a.x,a.y,a.z}+floorOffset;
            return p.dot(p)<world.macroRange*world.macroRange&&isShrub(t);
        });
        UINT shrubs=UINT(bushes-firstGrass);
        auto fineEnd=std::partition(bushes,firstGrass+grasses,[&](const Tree& t){
            auto a=t.base;
            V p=V{a.x,a.y,a.z}+floorOffset;
            return p.dot(p)<world.macroRange*world.macroRange&&!isFern(t)&&!isShrub(t);
        });
        auto smoothEnd=std::partition(bushes,fineEnd,[&](const Tree& t){
            auto a=t.base;
            V p=V{a.x,a.y,a.z}+floorOffset;
            return p.dot(p)<std::min(36.f,world.macroRange*world.macroRange);
        });
        auto fernEnd=std::partition(fineEnd,firstGrass+grasses,fernDetail);
        // Subdivide rock surfaces only above a projected radius of 45 pixels.
        auto firstRock=batch+92160-stones;
        auto coarse=std::partition(firstRock,batch+92160,[&](const Tree& t){
            auto a=t.base;
            V p=V{a.x,a.y,a.z}+floorOffset;
            double radius=-a.w*rh/(90*fovTan);
            return p.dot(p)<std::min(radius*radius,double(world.macroRange*world.macroRange));
        });
        UINT detailedRocks=UINT(coarse-firstRock);
        auto uploadInstances=[&](size_t base,size_t count){
            if(count)memcpy(mapped+patchBytes+base*sizeof(Tree),batch+base,count*sizeof(Tree));
        };
        UINT roots=0;
        V offsetRoots=(rootStand.anchor-cam.up)*R;
        if(mapMode!=3)for(auto& segment:rootStand.segments){
            auto a=segment.base;
            V p=offsetRoots+V{a.x,a.y,a.z}-cam.up*cam.alt;
            double z=p.dot(cam.forward);
            if(z< -3||p.dot(p)>world.rootRange*world.rootRange||
                abs(p.dot(cam.right))>z*aspect*fovTan+3||abs(p.dot(cam.top))>z*fovTan+3)continue;
            rootBatch[roots++]=segment;
        }
        if(roots)memcpy(mapped+patchBytes+92160*sizeof(Tree),rootBatch.data(),roots*sizeof(RootSpan));
        uploadInstances(0,begin[9]);
        uploadInstances(51200,grasses);
        uploadInstances(shadeStart,shadeCount);
        uploadInstances(51200+groundCover.size()-farGrass,farGrass);
        uploadInstances(92160-stones,stones);
        float4 treeAnchor=pack((forestOrigin-cam.up)*R);
        float4 floorAnchor=pack((floorOrigin-cam.up)*R);
        D3D12_INDEX_BUFFER_VIEW leafView{leafIB->GetGPUVirtualAddress(),botany::treeSprays*botany::indicesPerShoot*2,DXGI_FORMAT_R16_UINT};
        auto drawForest=[&](PSO& state){
            cmd->SetPipelineState(state.Get());
            auto instances=[&](UINT first,UINT count,UINT vertices,float mode,float4 anchor){
                if(!count)return;
                anchor.w=mode;
                cmd->SetGraphicsRoot32BitConstants(0,4,&anchor,28);
                cmd->SetGraphicsRootShaderResourceView(2,upload->GetGPUVirtualAddress()+patchBytes+sizeof(Tree)*first);
                if(mode==4000||mode==5000||mode==8000||mode==9000){
                    cmd->IASetIndexBuffer(&leafView);
                    cmd->DrawIndexedInstanced(vertices*botany::indicesPerShoot,count,0,0,0);
                }else cmd->DrawInstanced(vertices,count,0,0);
            };
            if(&state==&leafShadowPSO){
                instances(shadeStart,shadeCount,180,1500,floorAnchor);
                instances(shadeStart,shadeShrubs,botany::bushSprays,5000,floorAnchor);
                instances(shadeStart+shadeShrubs,UINT(shadeFerns-shadeBushes),20,8000,floorAnchor);
                instances(0,detailedTrees,botany::treeSprays,4000,treeAnchor);
                return;
            }
            if(&state!=&forestShadow){
                instances(51200,shrubs,180,1500,floorAnchor);
                instances(UINT(smoothEnd-batch),UINT(firstGrass+grasses-smoothEnd),180,1500,floorAnchor);
                instances(UINT(smoothEnd-batch),UINT(fineEnd-smoothEnd),360,6000,floorAnchor);
                instances(UINT(bushes-batch),UINT(smoothEnd-bushes),4,9000,floorAnchor);
                instances(UINT(51200+groundCover.size()-farGrass),farGrass,30,1680,floorAnchor);
            }
            instances(92160,roots,48,2200,pack(offsetRoots));
            instances(92160-stones,detailedRocks,384*9,7000,floorAnchor);
            instances(92160-stones+detailedRocks,stones-detailedRocks,384,1800,floorAnchor);
            const bool sunPass=&state==&forestShadow;
            for(int lod=0;lod<3;lod++){
                int k=lod*3+int(sunPass);
                const UINT vertices[]={882+6*botany::treeQuads,126+6*botany::treeQuads,18};
                const float mode[]={3000,0,1200};
                instances(begin[k],begin[k+2]-begin[k],vertices[lod],mode[lod],treeAnchor);
                // At the widest overlap the distant layer may reach the
                // detailed trunk band too. Always supply its complement.
                if(lod==1||(lod==0&&world.nearTrees*(1-overlap)<world.macroRange))
                    instances(begin[k],begin[k+2]-begin[k],18,1200,treeAnchor);
            }
            if(!sunPass){
                instances(0,detailedTrees,botany::treeSprays,4000,treeAnchor);
                instances(51200,shrubs,botany::bushSprays,5000,floorAnchor);
                instances(UINT(fineEnd-batch),UINT(fernEnd-fineEnd),20,8000,floorAnchor);
            }
        };
        contactPass(batch,begin[5],shrubs,grasses,stones,anchor,floorOffset);
        if(lastUI!=uiRevision){
            if(uiBase||!serial){
                UINT rows=std::max(1u,uiBase);
                copyTexture(overlay,patchBytes+treeBytes,ui,UINT64(rows)*UIW*4);
            }
            lastUI=uiRevision;
        }
        if(!serial)copyTexture(pine,patchBytes+treeBytes+uiBytes+noiseBytes+1024,boughAtlas().data(),foliageBytes);
        // Project camera-relative positions into fixed cube coordinates in
        // double precision on the CPU, keeping shader offsets small.
        uniforms[6]=uniforms[7]=uniforms[8]={};
        uniforms[9]={float(mapMode),ageDelta,float(uiRight),float(uiBase)};
        if(basin){
            const auto& f=basin->frame;
            auto p=f.offset(cam.up);
            double k=cam.up.dot(f.normal);
            if(k>.45&&p.len()<170){
                auto axis=[&](V d,double offset){
                    return pack((d-f.normal*(cam.up.dot(d)/k))*(1/(basinPitch*k)),float(offset));
                };
                uniforms[6]=axis(f.u,p.x);uniforms[7]=axis(f.v,p.y);
                uniforms[8]=pack(f.normal*(1/(R*k)),1-smoothstep(5000,13500,float(cam.alt)));
            }
        }
        if(uploadedBasin!=basinVersion){
            static const std::vector<float4> empty(basinWidth*basinWidth);
            copyTexture(drainage,patchBytes+treeBytes+uiBytes+noiseBytes+1024+foliageBytes,
                        basin?basin->cells.data():empty.data(),basinBytes);
            uploadedBasin=basinVersion;
        }
        if(noiseChanged){
            copyTexture(noise,patchBytes+treeBytes+uiBytes,lattice.data(),noiseBytes);noiseChanged=false;
        }
        if(climateVersion!=climate::system.revision){
            climateVersion=climate::system.revision;
            for(int f=0;f<6;f++)for(int y=0;y<34;y++)for(int x=0;x<34;x++){
                int cell=climate::adjacent(f,x-1,y-1),index=(34*f+y)*atlasW+x;
                const auto& row=climate::system.data.state[cell];
                const auto& g=climate::system.grid[cell];
                atmosphereData[index]={row.snow[0],row.snow[1],row.snow[2],row.snow[3]};
                atmosphereData[index+40]={row.liquid,row.rain,row.soil/std::max(.04f,1-g.ocean),row.melt};
            }
            copyTexture(climateAtlas,patchBytes+treeBytes+uiBytes+noiseBytes+1024+foliageBytes+basinBytes,
                        atmosphereData.data(),atlasW*atlasH*sizeof(float4));
        }
        auto c=climate::at(cam.up,cam.ground),eye=climate::at(cam.up,cam.alt);
        float strength=sqrtf(saturate(c.rain*.2f))*(1-smoothstep(world.base,world.base+world.thickness*.74f,float(cam.alt)));
        float surfaceWet=saturate((c.soil-.48f)*1.5f+c.melt*.35f+c.rain*(1-c.frozen)*.34f);
        float accumulation=climate::packDepth(c.snow,float(cam.ground));
        uniforms[10]={c.river,c.lake,c.sea,accumulation};
        uniforms[11]={strength,eye.frozen,surfaceWet,world.clouds};
        uniforms[12]={c.soil,saturate(.22f*(c.melt+c.rain*(1-c.frozen))),0,0};
        auto growth=climate::canopy(cam.up,float(cam.ground),c);
        uniforms[13]={growth.leaf,growth.amber,growth.flush,growth.mix};
        double latitudeMeters=cam.lat*rad*R;
        double col=cam.lon*rad*R*cos(floor(latitudeMeters/512)*512/R);
        V eyeWorld=cam.up*(R+cam.alt);
        auto snap=[&](V axis){return float(std::remainder(eyeWorld.dot(axis),12./1024));};
        uniforms[15]={float(fmod(col,256)),float(fmod(latitudeMeters,256)),snap(sx),snap(sy)};
        uniforms[14]={growth.activity,c.temp,climate::sky().warmth,travelBlend};
        // Snap the wide and local projections independently in light space.
        uniforms[12].z=float(std::remainder(eyeWorld.dot(sx),span/512));
        uniforms[12].w=float(std::remainder(eyeWorld.dot(sy),span/512));
        float4 constants[]={pack(cam.up,cam.alt),pack(cam.forward,fovTan),pack(cam.right,aspect),pack(cam.top,.055),
            pack(cam.light(),time),{world.sea,world.relief,world.scale,world.snow},{c.cover,world.exposure,float(rw),float(rh)},
            pack((forestOrigin-cam.up)*R),{float(fmod(cam.up.x*R,4096)),float(fmod(cam.up.y*R,4096)),float(fmod(cam.up.z*R,4096)),float(cam.alt-cam.ground)}};
        cmd->SetGraphicsRootSignature(root.Get());
        cmd->SetGraphicsRootConstantBufferView(7,frameUniforms->GetGPUVirtualAddress());
        constexpr UINT64 simOffset=patchBytes+treeBytes+uiBytes+noiseBytes;
        static_assert(simOffset%256==0);
        Simulation render=world;
        render.clouds=c.cover;
        render.standAge=std::max(0.f,world.standAge-c.dormant);
        memcpy(mapped+simOffset,&render,sizeof(render));
        cmd->SetGraphicsRootConstantBufferView(4,upload->GetGPUVirtualAddress()+simOffset);
        cmd->SetGraphicsRoot32BitConstants(0,36,constants,0);
        cmd->SetGraphicsRootShaderResourceView(1,upload->GetGPUVirtualAddress());
        cmd->SetGraphicsRootShaderResourceView(2,upload->GetGPUVirtualAddress()+patchBytes);
        device->CopyDescriptorsSimple(15,handle(shaderHeap.Get()),handle(srvs.Get()),D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        ID3D12DescriptorHeap* heaps[]={shaderHeap.Get()};cmd->SetDescriptorHeaps(1,heaps);
        cmd->SetGraphicsRootDescriptorTable(3,shaderHeap->GetGPUDescriptorHandleForHeapStart());
        if(dirty){
            auto read=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
            barrier(terrainData.Get(),read,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
            cmd->SetComputeRootSignature(root.Get());
            cmd->SetComputeRootShaderResourceView(8,streamBins->GetGPUVirtualAddress());
            cmd->SetComputeRootShaderResourceView(9,streamData->GetGPUVirtualAddress());
            cmd->SetComputeRootShaderResourceView(1,upload->GetGPUVirtualAddress());
            cmd->SetComputeRootDescriptorTable(3,shaderHeap->GetGPUDescriptorHandleForHeapStart());
            cmd->SetComputeRootConstantBufferView(4,upload->GetGPUVirtualAddress()+simOffset);
            cmd->SetComputeRootUnorderedAccessView(6,terrainData->GetGPUVirtualAddress());
            cmd->SetPipelineState(bake.Get());
            cmd->Dispatch(18,UINT(patches.size()),1);
            barrier(terrainData.Get(),D3D12_RESOURCE_STATE_UNORDERED_ACCESS,read);
        }
        cmd->SetGraphicsRootShaderResourceView(10,specimens->GetGPUVirtualAddress());
        cmd->SetGraphicsRootShaderResourceView(5,terrainData->GetGPUVirtualAddress());
        D3D12_VIEWPORT view{0,0,float(rw),float(rh),0,1};D3D12_RECT rect{0,0,rw,rh};
        cmd->RSSetViewports(1,&view);cmd->RSSetScissorRects(1,&rect);
        cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        auto rtv=handle(rtvs.Get(),2),ds=handle(dsv.Get());
        constexpr auto read=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        barrier(material.Get(),read,D3D12_RESOURCE_STATE_RENDER_TARGET);
        barrier(depth.Get(),read,D3D12_RESOURCE_STATE_DEPTH_WRITE);
        cmd->OMSetRenderTargets(1,&rtv,FALSE,&ds);
        float clear[4]={};cmd->ClearRenderTargetView(rtv,clear,0,nullptr);
        cmd->ClearDepthStencilView(ds,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
        D3D12_INDEX_BUFFER_VIEW indicesView{ib->GetGPUVirtualAddress(),indexCount*2,DXGI_FORMAT_R16_UINT};
        cmd->IASetIndexBuffer(&indicesView);
        if(casting){
            barrier(shadowMap.Get(),read,D3D12_RESOURCE_STATE_DEPTH_WRITE);
            auto sm=handle(dsv.Get(),1);
            D3D12_VIEWPORT sunView{0,0,1024,1024,0,1};D3D12_RECT region{0,0,1024,1024};
            cmd->RSSetViewports(1,&sunView);cmd->RSSetScissorRects(1,&region);
            cmd->OMSetRenderTargets(0,nullptr,FALSE,&sm);
            cmd->ClearDepthStencilView(sm,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
            cmd->SetPipelineState(terrainShadow.Get());
            cmd->DrawIndexedInstanced(indexCount,UINT(patches.size()),0,0,0);
            drawForest(forestShadow);
            if(localShadows){
                auto local=handle(dsv.Get(),2);
                barrier(leafDepth.Get(),read,D3D12_RESOURCE_STATE_DEPTH_WRITE);
                cmd->OMSetRenderTargets(0,nullptr,FALSE,&local);
                cmd->ClearDepthStencilView(local,D3D12_CLEAR_FLAG_DEPTH,0,0,0,nullptr);
                drawForest(leafShadowPSO);
                cmd->IASetIndexBuffer(&indicesView);
                barrier(leafDepth.Get(),D3D12_RESOURCE_STATE_DEPTH_WRITE,read);
            }
            cmd->OMSetRenderTargets(1,&rtv,FALSE,&ds);
            cmd->RSSetViewports(1,&view);cmd->RSSetScissorRects(1,&rect);
            barrier(shadowMap.Get(),D3D12_RESOURCE_STATE_DEPTH_WRITE,read);
        }
        stamp(1);
        cmd->SetPipelineState(terrain.Get());
        cmd->DrawIndexedInstanced(indexCount,UINT(patches.size()),0,0,0);
        stamp(2);
        if(mapMode!=3 && (!trees.empty()||grasses||farGrass||stones)){
            drawForest(forestPSO);
        }
        stamp(3);
        barrier(material.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,read);
        barrier(depth.Get(),D3D12_RESOURCE_STATE_DEPTH_WRITE,read);
        if(mapMode!=3 && cam.alt<world.base && c.cover>0 && world.density>0){
            barrier(skyVolume.Get(),read,D3D12_RESOURCE_STATE_RENDER_TARGET);
            auto sky=handle(rtvs.Get(),6);
            D3D12_VIEWPORT low{0,0,float((rw+1)/2),float((rh+1)/2),0,1};
            cmd->RSSetViewports(1,&low);
            cmd->OMSetRenderTargets(1,&sky,FALSE,nullptr);
            cmd->SetPipelineState(cloudsPSO.Get());cmd->DrawInstanced(3,1,0,0);
            barrier(skyVolume.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,read);
            cmd->RSSetViewports(1,&view);
        }
        barrier(lit.Get(),read,D3D12_RESOURCE_STATE_RENDER_TARGET);
        rtv=handle(rtvs.Get(),3);
        cmd->OMSetRenderTargets(1,&rtv,FALSE,nullptr);cmd->SetPipelineState(compose.Get());cmd->DrawInstanced(3,1,0,0);
        stamp(4);
        barrier(lit.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,read);
        barrier(back,D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_RENDER_TARGET);
        view.Width=float(W);view.Height=float(H);rect.right=W;rect.bottom=H;
        cmd->RSSetViewports(1,&view);cmd->RSSetScissorRects(1,&rect);
        auto target=history[historySlot].Get();
        barrier(target,read,D3D12_RESOURCE_STATE_RENDER_TARGET);
        D3D12_CPU_DESCRIPTOR_HANDLE pair[]={handle(rtvs.Get(),current),handle(rtvs.Get(),4+historySlot)};
        cmd->OMSetRenderTargets(2,pair,FALSE,nullptr);
        cmd->SetPipelineState(resolve.Get());cmd->DrawInstanced(3,1,0,0);
        UINT drops=UINT(34500*strength*world.dropDensity);
        if(drops && !mapMode){
            cmd->OMSetRenderTargets(1,pair,FALSE,nullptr);
            cmd->SetPipelineState(precipitation.Get());
            cmd->DrawInstanced(6,drops,0,0);
        }
        barrier(target,D3D12_RESOURCE_STATE_RENDER_TARGET,read);
        cmd->OMSetRenderTargets(1,pair,FALSE,nullptr);
        drawPanels();
        historySlot^=1;
        stamp(5);
        if(times)cmd->ResolveQueryData(times.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,6,metrics.Get(),0);
        Res output;int pitch=(W*4+255)&~255;
        if(!capture.empty()){
            output=buffer(UINT64(pitch)*H,true);
            D3D12_TEXTURE_COPY_LOCATION dst{output.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
            dst.PlacedFootprint={0,{rgba,UINT(W),UINT(H),1,UINT(pitch)}};
            D3D12_TEXTURE_COPY_LOCATION src{back,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
            barrier(back,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_COPY_SOURCE);
            cmd->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
            barrier(back,D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_PRESENT);
        }else barrier(back,D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT);
        DX(cmd->Close());
        finish();retiredPanels.clear();
        ID3D12CommandList* lists[]={cmd.Get()};queue->ExecuteCommandLists(1,lists);
        if(present)DX(swap->Present(1,0));
        DX(queue->Signal(fence.Get(),++serial));inFlight=true;
        if(!pipelined||output||binUpload||detailUpload[0]){
            finish();
            binUpload.Reset();reachUpload.Reset();specimenUpload.Reset();for(auto& res:detailUpload)res.Reset();
        }
        if(output){
            BYTE* bytes;DX(output->Map(0,nullptr,(void**)&bytes));
            std::ofstream out(capture,std::ios::binary);
            BITMAPFILEHEADER fh{0x4d42,DWORD(54+4*W*H),0,0,54};
            BITMAPINFOHEADER info{40,W,-H,1,32,BI_RGB};
            out.write((char*)&fh,14);out.write((char*)&info,40);
            for(int y=0;y<H;++y){
                auto row=bytes+y*pitch;
                for(int x=0;x<W;++x)std::swap(row[x*4],row[x*4+2]);
                out.write((char*)row,W*4);
            }
            output->Unmap(0,nullptr);
            if(!out)throw std::runtime_error("Capture write failed");
        }
    }
};
