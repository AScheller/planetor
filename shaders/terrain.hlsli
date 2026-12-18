// Shared by the vertex shader and the CPU surface queries. Distances in metres.
// The four channels of a periodic lattice provide independent fields.
float elevation(float3 n, float sea, float relief, float scale, float4 shape) {
    float3 p = n * (2.24f * scale);
    float4 warp = field(p*1.73f);
    p = p + make3(warp.x,warp.y,warp.z)*shape.x;
    float4 a = field(p);
    float4 b = field(p*2.13f);
    float base = a.x + b.y*0.52f + warp.w*0.21f - sea;
    float belt = smoothstep(-0.15f,0.44f,a.z + b.x*0.47f);
    float h = base * 2900.0f;
    float3 q = n * (10.13f * scale) + make3(a.y,a.x,b.z)*0.73f;
    float amp = 870.0f;
    float ridges = 0.0f;
    float weight = 1.0f;
    for(int i=0;i<6;i++) {
        float4 v=field(q);
        h += amp*v.z;
        float r = 1.0f - abs(v.x+v.w*0.24f);
        r = r*r;
        ridges += weight*r;
        weight *= 0.72f*(0.6f+0.4f*r);
        q = q*2.072f;
        amp *= 0.56f;
    }
    float mountain = belt * smoothstep(-950.0f,800.0f,h);
    h += mountain * (ridges-0.64f) * 1140.0f * shape.y;
    float rough = 0.11f+mountain*(0.4f+0.65f*smoothstep(0.7f,1.9f,ridges));
    // Cascaded creases from ~8 km down to ~4 m.
    amp = 2050.0f*rough*shape.w;
    float detail = 0.0f;
    float gain = 1.0f;
    for(int j=0;j<12;j++) {
        float4 v=field(q);
        float cut=abs(v.x+v.y*0.23f);
        // Concentrate incisions in the low parts of the preceding octave.
        float channel=1.0f-smoothstep(0.0f,0.28f,abs(v.z+0.32f*v.w));
        float bed=smoothstep(-0.15f,0.78f,cut);
        detail -= amp*channel*bed*shape.z*0.38f;
        q=q+make3(v.z,v.w,v.x)*(shape.z*0.11f);
        detail += amp*gain*(0.33f-cut+v.w*0.14f);
        gain = 0.6f+0.4f*smoothstep(0.06f,0.52f,cut);
        q = make3(q.y*0.8f-q.z*0.6f, q.y*0.6f+q.z*0.8f, q.x)*2.031f;
        amp *= 0.485f;
    }
    return clamp((h+detail)*relief, -11000.0f, 9100.0f);
}
