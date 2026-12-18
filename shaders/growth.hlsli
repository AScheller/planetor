// Chapman-Richards relative height. Vigor is a dimensionless site index.
// Kept identical for CPU model tests and the shader's live time lapse.
float development(float age,float vigor,float rate){
    float sizeFactor=1.f-exp(-.043f*age*vigor*rate);
    return sizeFactor*sqrt(sizeFactor);
}
