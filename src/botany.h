#pragma once
// Compile deterministic bud transitions once into unit-height geometry.
// One instruction describes a tapered strip in the local frame of its plant.
// Radius changes, age, wind, snow load and phenology are applied on the GPU.
namespace botany {
enum class Phase { Bud, Internode, Fork, Spray, Rest };
enum class Species { Pine, Hardwood, Shrub };
struct Strip {float4 start,end,side;};
static_assert(sizeof(Strip)==48);
// The shader reads one centreline and two margins at seven stations.
// Both halves share the midrib. Indices are reused by every shoot.
constexpr unsigned bladeStations=7,bladeStride=3*bladeStations,bladesPerShoot=16;
constexpr unsigned indicesPerShoot=bladesPerShoot*(bladeStations-1)*12;
constexpr unsigned treeSprays=55,bushSprays=10;
inline std::vector<uint16_t> leafIndices(){
    static_assert(treeSprays*bladesPerShoot*bladeStride<=65536);
    std::vector<uint16_t> elements;
    elements.reserve(treeSprays*indicesPerShoot);
    for(unsigned leaf=0;leaf<treeSprays*bladesPerShoot;leaf++)
        for(unsigned j=0;j+1<bladeStations;j++)for(unsigned side=0;side<2;side++){
            unsigned base=leaf*bladeStride+j*3+side;
            for(unsigned offset:{0u,3u,1u,1u,3u,4u})elements.push_back(uint16_t(base+offset));
        }
    return elements;
}
constexpr int treeQuads=176,bushQuads=30,variants=8;
constexpr int stoneOffset=(2*treeQuads+bushQuads)*variants;
constexpr int count=stoneOffset+24*48;
struct Compiler {
    std::vector<Strip> code;
    uint32_t seed=0;
    float next(){seed=mix32(seed+103);return float(seed&65535)/65536;}
    V horizontal(double a){return {cos(a),sin(a),0};}
    V up{0,0,1};
    void pair(V a,V b,float width,float tip,int type){
        auto axis=(b-a).unit();
        auto u=axis.cross(up).unit(),v=u.cross(axis);
        double turn=(next()-.5)*.84;
        for(int p=0;p<2;p++,turn+=90*rad){
            V tangent=u*cos(turn)+v*sin(turn);
            code.push_back({pack(a,width),pack(b,tip),pack(tangent,float(type))});
        }
    }
    void form(Species species,int variant){
        bool pine=species==Species::Pine,bush=species==Species::Shrub;
        int limbs=pine?44:bush?5:11;
        seed=mix32(3531+int(species)*93+variant*503);
        float low=bush?0.f:.196f+next()*.192f;
        // Stable growth habits per specimen. Branches share their
        // attachment points even as the leading shoot loses dominance.
        float habit=(variant+.5f)/variants;
        float spread=(pine?.72f:.78f)+next()*.31f+.30f*habit;
        float crownLift=1.23f-.55f*habit;
        float dominance=.83f+.28f*next();
        V opening=horizontal(variant*2.399963);
        if(!pine&&!bush)low=.16f+next()*.29f;
        size_t first=code.size();
        for(int i=0;i<limbs;i++){
            double t=(i+next()*.68)/limbs;
            double az=i*2.399963+(next()-.5)*1.13;
            if(pine)az=(i%5)*1.256637+(i/5)*2.399963+(next()-.5)*.55;
            auto dir=horizontal(az);
            V start{},node{},fork[2]{};
            float r=.0067f*float(1-.54*t);
            Phase state=Phase::Bud;
            while(state!=Phase::Rest){
                switch(state){
                case Phase::Bud:
                    start=up*(bush?0:low+t*((pine?.984:.718)-low));
                    state=Phase::Internode;
                    break;
                case Phase::Internode:
                    if(pine){
                        double l=(.122+.141*next())*pow(1-t,.52+.29*habit)*spread;
                        node=start+dir*(l*.54)+up*(l*(.49*t-.26*next()));
                        pair(start,node,float(l*.27),float(l*.19),1);
                        state=Phase::Spray;
                    }else{
                        float lead=(i==0?dominance:1.f);
                        double reach=bush?(.14+.34*next())*spread:(.050+.123*next())*spread*(1-.5*t);
                        double lift=bush?(.21+.48*next())*crownLift:.054+.102*next();
                        node=start+dir*reach+up*(lift*lead)+opening*(reach*.17);
                        pair(start,node,bush?.019f:r,bush?.009f:r*.57f,-6);
                        state=Phase::Fork;
                    }
                    break;
                case Phase::Fork:
                    for(int j=0;j<2;j++){
                        auto lateral=horizontal(az+(j?1:-1)*(.33+.83*next()));
                        double reach=bush?(.18+.30*next())*spread:(.063+.096*next())*spread*(1-.42*t);
                        double lift=bush?(.10+.38*next())*crownLift:(.021+.096*next())*crownLift;
                        fork[j]=node+lateral*reach+up*lift;
                        if(!bush)pair(node,fork[j],r*.58f,r*.26f,-6);
                    }
                    state=Phase::Spray;
                    break;
                case Phase::Spray:
                    if(pine){
                        double l=(node-start).len();
                        V tip=node+horizontal(az+.51*(next()-.5))*(l*1.14)+up*(l*(.94*t-.37*next()));
                        pair(node,tip,float(l*.446),float(l*.201),1);
                    }else if(bush){
                        for(V tip:fork){
                            float leafMass=.14f+.126f*next();
                            pair(node,tip,leafMass,leafMass*(.44f+.35f*next()),2);
                        }
                    }else{
                        for(int k=0;k<5;k++){
                            V base=k==4?node:fork[k/2];
                            auto twig=horizontal(az+(k-2)*.82+.64*next());
                            double lift=(.019+.127*next()-.012*t)*crownLift;
                            V tip=base+twig*((.086+.105*next())*spread)+up*lift;
                            float mass=.067f+.049f*next();
                            pair(base,tip,mass,mass*(.52f+.36f*next()),2);
                        }
                    }
                    state=Phase::Rest;
                    break;
                default:throw std::runtime_error("Invalid plant transition");
                }
            }
        }
        if(code.size()-first!=(bush?bushQuads:treeQuads))throw std::runtime_error("Plant instruction budget");
    }
    // Each plane cuts an initially rounded block. Smooth river stones,
    // bedded slabs and columnar blocks have distinct fracture distributions.
    void rock(int variant){
        enum class Stage { Mass, Fracture, Weather, Finish };
        seed=mix32(variant+786);
        int family=variant%3;
        float depth=family==0?.34f:family==1?.96f:.64f;
        double width=.49+.46*next(),lean=next()*.39-.19;
        V planes[9];double cut[9];
        for(int i=0;i<9;i++){
            planes[i]=(horizontal(i*2.4+next())+up*(1.72*next()-.63)).unit();
            cut[i]=.57+next()*.41;
        }
        for(int ring=0;ring<6;ring++)for(int j=0;j<8;j++){
            Stage state=Stage::Mass;
            V p{};
            while(state!=Stage::Finish){
                switch(state){
                case Stage::Mass:{
                    double z[]={-.82,-.24,.15,.65,.90,1};
                    double r[]={.53,.96,1,.89,.53,0};
                    double radius=family==2?sqrt(std::max(0.,1-z[ring]*z[ring])):r[ring];
                    p=horizontal(j*45*rad+.09*sin(j*77.+variant))*radius+up*z[ring];
                    state=Stage::Fracture;break;
                }
                case Stage::Fracture:
                    for(int i=0;i<9;i++){
                        double d=p.dot(planes[i]);
                        if(d>cut[i])p=p*(cut[i]/d);
                    }
                    state=Stage::Weather;break;
                case Stage::Weather:
                    if(family==2)p=p*.25+p.unit()*.75;
                    p={p.x+lean*p.z,p.y*width,p.z*depth+.15*lean*p.x};
                    code.push_back({pack(p,float(family)),{},{}});
                    state=Stage::Finish;break;
                default:throw std::runtime_error("Invalid rock transition");
                }
            }
        }
    }
    std::vector<Strip> compile(){
        code.clear();code.reserve(count);
        for(auto kind:{Species::Pine,Species::Hardwood,Species::Shrub})
            for(int i=0;i<variants;i++)form(kind,i);
        for(int i=0;i<24;i++)rock(i);
        if(code.size()!=count)throw std::runtime_error("Unexpected specimen count");
        return std::move(code);
    }
};
std::vector<Strip> programs(){
    // Bump this ABI version whenever the compiler rules or strip layout change.
    const std::filesystem::path path="cache/specimens-v3.bin";
    std::vector<Strip> code(count);
    size_t bytes=count*sizeof(Strip);
    uint64_t hash;
    std::ifstream in(path,std::ios::binary);
    if(in.read((char*)&hash,8)&&in.read((char*)code.data(),bytes)&&hash==digest(code.data(),bytes))return code;
    in.close();
    code=Compiler{}.compile();
    hash=digest(code.data(),bytes);
    std::ofstream out(path,std::ios::binary);
    if(out)out.write((char*)&hash,8).write((char*)code.data(),bytes);
    return code;
}
}
