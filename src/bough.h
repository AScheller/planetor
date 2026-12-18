#pragma once
// Draw branch sprays and entire distant silhouettes from the same primitives.
// Premultiplied leaf coverage, directional tint, independent bark, abscission rank.
// Two rows of 512px tiles, followed by a manually packed filtered pyramid.
constexpr int foliageWidth=2048,foliageBytes=foliageWidth*foliageWidth*4;
std::vector<uint32_t> boughAtlas(){
    std::vector<uint32_t> pixels(foliageWidth*foliageWidth);
    for(int tile=0;tile<8;tile++){
        unsigned seed=127+tile*397;
        auto random=[&](){seed=mix32(seed+11);return (seed&65535)/65536.f;};
        auto draw=[&](float x,float y,float a,float b,float width,float value,bool stem,float rank=.5f){
            float len=hypotf(a-x,b-y);
            if(len<.02f)return;
            float dx=(a-x)/len,dy=(b-y)/len;
            int steps=int(len*1.52f)+1;
            for(int i=0;i<=steps;i++){
                float t=float(i)/steps;
                float r=stem?width*(1-.47f*t):width*sqrtf(4*t*(1-t))*(1.12f-.32f*t);
                float mid=stem?0:width*.34f*t*(t-1);
                int span=int(r+.7f);
                for(int j=-span;j<=span;j++){
                    int u=int(x+(a-x)*t-dy*(j+mid)+.5f);
                    int v=int(y+(b-y)*t+dx*(j+mid)+.5f);
                    if(u<2||u>509||v<2||v>509)continue;
                    auto& px=pixels[u+tile%4*512+(v+tile/4*512)*foliageWidth];
                    if(stem){px|=0xff0000;continue;}
                    float vein=j==0?1.12f:j<0?.84f:1;
                    unsigned light=unsigned(saturate(value*vein*(.9f+.16f*t))*255);
                    px=(px&0xff0000)|255|(light<<8)|(unsigned(rank*255)<<24);
                }
            }
        };
        bool broad=tile%4>=2,distant=tile>=4;
        auto twig=[&](float x,float y,float dx,float dy,float scale,float tint){
            float angle=atan2f(dy,dx);
            draw(x,y,x+dx,y+dy,1.3f*scale,0,true);
            float group=random();
            int leaves=broad?9:25;
            for(int l=0;l<leaves;l++){
                float t=(l+.65f*random())/leaves;
                float a=angle+(l%2?1:-1)*(.31f+random()*1.14f);
                float size=(broad?13:11)*scale*(.48f+random()*.86f)*(1.12f-.28f*t);
                float u=x+dx*t,v=y+dy*t;
                draw(u,v,u+size*cosf(a),v+size*sinf(a),broad?size*(.15f+.2f*random()):.69f*scale,
                    tint*(.55f+.52f*random()+.19f*t),false,.31f*group+.69f*random());
            }
        };
        if(!distant){
            auto axis=[&](float x){return 256+8*sin(x*.016f+tile)+4*sin(x*.027f)-.025f*x;};
            for(int i=0;i<30;i++){
                float x=i*15.8f;
                draw(x,axis(x),x+16,axis(x+16),6.f-i*.16f,.4f,true);
            }
            int forks=broad?15:22;
            for(int i=0;i<forks;i++){
                float t=(i+random())/forks;
                float x=26+407*t,y=axis(x),sign=i%2?-1.f:1.f;
                float dx=std::min(460-x,(92+random()*104)*(1-.4f*t));
                float dy=sign*(72+random()*133)*powf(1-t,broad?.44f:.81f);
                draw(x,y,x+dx,y+dy,3,0,true);
                int count=broad?8:11;
                for(int j=0;j<count;j++){
                    float q=(j+random())/count;
                    float a=x+dx*q,b=y+dy*q;
                    float length=23+random()*39;
                    float angle=atan2f(dy,dx)+(j%2?1:-1)*(.49f+.74f*random());
                    twig(a,b,length*cosf(angle),length*sinf(angle),broad?1.18f:.90f,.41f+.38f*q+.17f*t);
                }
            }
            twig(447,axis(447),38,0,1,.85f);
        }else{
            // Crown envelopes in an upright plane. Twigs radiate from a kinked leader.
            float trunk=broad?315.f:494.f;
            for(int k=0;k<15;k++){
                float y=k*trunk/15;
                draw(256+4*sin(y*.021f),y,256+4*sin((y+trunk/15)*.021f),y+trunk/15,10-.56f*k,0,true);
            }
            int count=broad?43:91;
            for(int i=0;i<count;i++){
                float t=(i+random())/count;
                float x=256,y=broad?108+192*t:64+418*t;
                float extent=broad?sqrtf(1-t*t):powf(1-t,.72f);
                float dx=(i%2?1:-1)*(65+150*random())*extent;
                float dy=broad?65+124*t+55*random():-36+50*random();
                draw(x,y,x+dx*.6f,y+dy*.39f,5-3*t,0,true);
                draw(x+dx*.6f,y+dy*.39f,x+dx,y+dy,2.1f,0,true);
                for(int j=0;j<16;j++){
                    float q=.15f+.85f*random(),a=random()*6.283f;
                    float u=x+dx*q,v=y+dy*q*(.57f+.43f*q);
                    float l=(broad?54:31)*(.43f+.63f*random());
                    twig(u,v,l*cosf(a),l*sinf(a),broad?.55f:.39f,.39f+.29f*q+.25f*t);
                }
            }
        }
    }
    for(int size=1024;size>=16;size/=2){
        int src=2048-size*2,dst=2048-size;
        for(int y=0;y<size/2;y++)for(int x=0;x<size;x++){
            unsigned sum[4]{};
            for(int j=0;j<2;j++)for(int i=0;i<2;i++){
                auto pixel=pixels[(src+2*y+j)*2048+2*x+i];
                for(int c=0;c<4;c++)sum[c]+=(pixel>>(8*c))&255;
            }
            for(int c=0;c<4;c++)pixels[(dst+y)*2048+x]|=((sum[c]+2)/4)<<(8*c);
        }
    }
    return pixels;
}
