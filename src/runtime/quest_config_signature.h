#pragma once
// Serialized task scalar signature: excludes vtable, padding and local handles.
static uint32_t quest_config_scalar_signature(uint32_t a){
    static const unsigned char padding[]={33,39,47,89,109,123,137,151,165,179,191,197,203,209,229,230,231};
    uint32_t h=2166136261u;
    for(unsigned i=4;i<270;i++){
        if(i>=236&&i<268)continue;
        int skip=0;for(unsigned k=0;k<sizeof padding;k++)if(i==padding[k])skip=1;
        if(!skip)h=(h^LD8(a+i))*16777619u;
    }return h;
}
