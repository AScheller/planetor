// Offline scan compiler. Four BC3 sRGB+height layers followed by BC5 tangent normals.
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <vector>
#include <fstream>
#include <iostream>
#include <string>
#include <cmath>
#include <cstdint>
using Bytes=std::vector<uint8_t>;
constexpr int edge=2048;
Bytes readImage(std::wstring name){
    std::wstring path=L"build/scans/"+name+L".rgba";
    Bytes data(edge*edge*4);
    std::ifstream file(path.c_str(),std::ios::binary);
    if(!file.read((char*)data.data(),data.size())||file.peek()!=EOF)
        throw std::runtime_error("Expected raw RGBA 2K map");
    return data;
}
uint64_t channel(const unsigned char* p){
    int lo=255,hi=0;
    for(int i=0;i<16;i++){lo=std::min(lo,int(p[i*4]));hi=std::max(hi,int(p[i*4]));}
    uint64_t bits=hi|(lo<<8);
    if(hi>lo)for(int i=0;i<16;i++){
        int n=((hi-p[4*i])*7+(hi-lo)/2)/(hi-lo);
        bits|=uint64_t(n==0?0:n==7?1:n+1)<<(16+3*i);
    }
    return bits;
}
uint64_t rgb(const unsigned char* data){
    int low=2000,high=-1,lo=0,hi=0;
    for(int i=0;i<64;i+=4){
        int l=data[i]*2+data[i+1]*4+data[i+2];
        if(l<low){low=l;lo=i;}
        if(l>high){high=l;hi=i;}
    }
    auto rgb565=[&](int i){return (data[i]>>3)*2048+(data[i+1]>>2)*32+(data[i+2]>>3);};
    int a=rgb565(hi),b=rgb565(lo);
    if(a<b)std::swap(a,b);
    uint64_t bits=a|(uint64_t(b)<<16);
    int order[]={0,2,3,1};
    for(int i=0;i<16;i++){
        int best=INT_MAX,choice=0;
        for(int j=0;j<4;j++){
            auto err=[&](int u,int v,int c){int d=u+((v-u)*j)/3-data[4*i+c];return d*d;};
            int e=err((a>>11)*255/31,(b>>11)*255/31,0)+2*err((a>>5&63)*255/63,(b>>5&63)*255/63,1)+err((a&31)*255/31,(b&31)*255/31,2);
            if(e<best){best=e;choice=order[j];}
        }
        bits|=uint64_t(choice)<<(32+2*i);
    }
    return bits;
}
int main()try{
    std::ofstream out("Materials/woodland.bc",std::ios::binary);
    for(bool normals:{false,true})for(std::wstring asset:{L"pine_bark",L"forest_leaves_02",L"forrest_ground_01",L"rock_face_03"}){
        std::wcerr<<asset<<std::endl;
        auto image=readImage(asset+(normals?L"-nor_dx":L"-Diffuse"));
        if(!normals){
            auto ao=readImage(asset+L"-AO"),height=readImage(asset+L"-Displacement");
            for(size_t i=0;i<image.size();i+=4){
                for(int c=0;c<3;c++)image[i+c]=uint8_t(image[i+c]*(.63f+.37f*ao[i]/255)+.5f);
                image[i+3]=height[i];
            }
        }
        for(int n=edge;n>=4;n/=2){
            for(int y=0;y<n;y+=4)for(int x=0;x<n;x+=4){
                unsigned char block[64];
                for(int j=0;j<4;j++)memcpy(block+j*16,image.data()+((y+j)*n+x)*4,16);
                uint64_t pair[]={channel(block+(normals?0:3)),normals?channel(block+1):rgb(block)};
                out.write(reinterpret_cast<char*>(pair),16);
            }
            for(int y=0;y<n;y+=2)for(int x=0;x<n;x+=2)for(int c=0;c<4;c++){
                auto p=image.data()+(y*n+x)*4+c;
                int a=*p,b=p[4],d=p[4*n],e=p[4*n+4];
                image[(y/2*n/2+x/2)*4+c]=uint8_t(normals||c==3?(a+b+d+e+2)/4:sqrt((a*a+b*b+d*d+e*e)*.25)+.5);
            }
        }
    }
    std::cout<<out.tellp()<<" bytes\n";
    return out&&out.tellp()==44739200?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
