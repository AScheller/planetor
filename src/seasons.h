#pragma once
// Solar declination and equation of time from NOAA's fractional-year series.
// Longitudes east of Greenwich and true noon at the subsolar meridian.
namespace seasons {
double wrap(double x,double period){return x-period*floor(x/period);}
struct Sun {
    V direction;
    double day,utc,correction,decl;
    float warmth; // northern seasonal temperature, delayed after solstice
    double local(double longitude)const{return wrap(utc+longitude/15+correction,24);}
    double daylight(double latitude)const{
        return 24*acos(clamp(-tan(latitude*rad)*tan(decl),-1.,1.))/(180*rad);
    }
};
Sun solar(const Settings& s,double hours){
    double day=wrap(s.startDay-1+(s.startUTC+hours*s.orbitRate)/24,365);
    double utc=wrap(s.startUTC+hours,24);
    double g=360*rad/365*(day-.5);
    double eq=229.18*(.000075+.001868*cos(g)-.032077*sin(g)-.014615*cos(2*g)-.040849*sin(2*g))/60;
    double tilt=sin(s.tilt*rad)/sin(23.44*rad);
    double decl=.006918-.399912*cos(g)+.070257*sin(g)-.006758*cos(2*g)+.000907*sin(2*g)-.002697*cos(3*g)+.00148*sin(3*g);
    decl=asin(tilt*sin(decl));
    double lon=(12-utc-eq)*15*rad;
    return {{cos(decl)*sin(lon),sin(decl),-cos(decl)*cos(lon)},day+1,utc,eq,decl,
            float(-cos(g-.31)*tilt*s.seasonHeat)};
}
float moisture(const Settings& s,float y,float variation){
    if(s.solarMode<.5f)return 0;
    float lat=abs(y);
    float dry=1-smoothstep(.04f,.25f,abs(lat-.46f));
    return clamp(s.zoneStrength*(.23f*(1-smoothstep(.08f,.37f,lat))-.21f*dry+.22f*variation),-.45f,.45f);
}
float sunlight(const Settings& s,const Sun& sun,V d){
    return float(s.solarMode>=.5f?d.dot(sun.direction):sin(s.sun*rad));
}
float meanTemp(const Settings& s,const Sun& sun,V d,float ocean){
    float y=float(d.y);
    return s.airTemp-34*y*y+(s.solarMode>=.5f?sun.warmth*y*20*(1-.63f*ocean):0);
}
float temp(const Settings& s,const Sun& sun,V d,float ocean){
    float noon=sunlight(s,sun,d);
    return meanTemp(s,sun,d,ocean)+(s.solarMode<.5f?4*(saturate(noon)-.5f):
        (noon-.24f)*(5.4f-4.3f*ocean));
}
struct Canopy {
    float leaf,amber,flush,mix,activity;
    const char* zone;
};
Canopy foliage(const Settings& s,const Sun& sun,V d,float h,float soil,float variation,float ocean){
    float y=float(d.y);
    float mean=s.airTemp-34*y*y-h*s.lapse*.001f;
    float air=meanTemp(s,sun,d,ocean)-h*s.lapse*.001f;
    float humid=moisture(s,y,variation)+s.humidity;
    float tropical=smoothstep(16,23,mean);
    float warmth=sun.warmth*(y<0?-1.f:1.f);
    float photoperiod=float(sun.daylight(asin(y)/rad));
    float onset=smoothstep(s.budTemp-4,s.budTemp+5,air);
    float cooling=smoothstep(-.28f,.23f,float(sin(360*rad*(sun.day-200)/365)*(y<0?-1:1)));
    float leaf=onset*smoothstep(8.7f,11.8f,photoperiod);
    float fall=cooling*(1-smoothstep(10.4f,13.2f,photoperiod))*(1-tropical);
    leaf=lerp(leaf,1.f,tropical);
    float flush=(1-cooling)*(1-smoothstep(.15f,.78f,warmth))*(1-tropical);
    float drought=1-smoothstep(.025f,.28f,soil);
    float activity=onset*smoothstep(0,11,photoperiod)*(1-drought*(1-.5f*s.droughtTolerance))*(1-smoothstep(31,46,air));
    float mix=s.broadleaf*smoothstep(-9,8,mean)*clamp(1.12f+humid*.65f,.4f,1.45f);
    if(s.solarMode<.5f){leaf=1;fall=flush=drought=0;activity=1;}
    const char* zone=mean< -6?(h>2400?"Alpine":"Polar"):mean<2?"Tundra":humid<-.2f?"Arid":
        mean<8?"Boreal":mean<17?"Temperate":mean<22?"Subtropical":"Tropical";
    return {lerp(1,leaf*(1-.6f*drought),s.leafFall),saturate(fall+.55f*drought),flush,saturate(mix),activity,zone};
}
}
