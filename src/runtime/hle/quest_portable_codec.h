#pragma once
// Xth checkpoint format: canonical LE words, no serialized addresses.
#define PORT_WORDS 128u
#define PORT_BYTES (PORT_WORDS*4u)
#define PORT_KEYS 15u
#define PORT_KEY 10u
#define PORT_HP 25u
#define PORT_FLINCH 26u
#define PORT_SEVER 34u
#define PORT_COUNTS 42u
#define PORT_VISUAL 46u
#define PORT_PARTDEF 47u
#define PORT_ROWS 67u
#define PORT_PATH 91u
static uint32_t port_crc(const unsigned char *p,unsigned n){
    uint32_t c=~0u;for(unsigned i=0;i<n;i++){c^=p[i];for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&-(c&1u));}return ~c;
}
static void port_encode(const uint32_t *w,unsigned char *b){
    for(unsigned i=0;i<PORT_WORDS;i++)for(unsigned j=0;j<4;j++)b[4*i+j]=(unsigned char)(w[i]>>(8*j));
    for(unsigned j=0;j<4;j++)b[12+j]=0;
    uint32_t crc=port_crc(b,PORT_BYTES);for(unsigned j=0;j<4;j++)b[12+j]=(unsigned char)(crc>>(8*j));
}
static int port_decode(const unsigned char *b,unsigned n,uint32_t *w){
    if(n!=PORT_BYTES)return 1;
    unsigned char copy[PORT_BYTES];for(unsigned i=0;i<n;i++)copy[i]=b[i];
    uint32_t saved=0;for(unsigned j=0;j<4;j++){saved|=(uint32_t)b[12+j]<<(8*j);copy[12+j]=0;}
    if(port_crc(copy,n)!=saved)return 2;
    for(unsigned i=0;i<PORT_WORDS;i++){w[i]=0;for(unsigned j=0;j<4;j++)w[i]|=(uint32_t)b[4*i+j]<<(8*j);}
    if(w[0]!=0x50435158u||w[1]!=1||w[2]!=PORT_BYTES||w[4]!=0x6be3424cu||w[5]!=0x3bfb26afu)return 3;
    if(!w[PORT_KEY]||w[PORT_KEY+1]>=0x1000u||w[PORT_KEY+2]>=10000u||w[PORT_KEY+3]||!w[PORT_KEY+4]||w[PORT_KEY+4]>100000000u)return 4;
    if(w[PORT_KEY+5]!=0x3f800000u||w[PORT_KEY+6]!=w[PORT_KEY+4])return 5; // first trial: unmodified HP pool only
    if(!w[PORT_HP]||w[PORT_HP]>=w[PORT_KEY+4])return 6; // actual injured checkpoint required
    for(unsigned i=0;i<8;i++)if(w[PORT_FLINCH+i]>4095u||(w[PORT_SEVER+i]!=65535u&&w[PORT_SEVER+i]>32767u))return 7;
    for(unsigned i=0;i<4;i++)if(w[PORT_COUNTS+i])return 8;
    if(w[PORT_VISUAL])return 8;
    for(unsigned i=107;i<PORT_WORDS;i++)if(w[i])return 9;
    if(!(w[6]|w[7])||!(w[8]|w[9]))return 10;
    int null_seen=0;for(unsigned i=0;i<64;i++){unsigned c=(w[PORT_PATH+i/4]>>(8*(i%4)))&255u;if(!c)null_seen=1;else if(null_seen)return 11;}
    if(!null_seen)return 11;
    return 0;
}
static int port_match(const uint32_t *source,const uint32_t *target,unsigned *field){
    for(unsigned i=PORT_KEY;i<PORT_KEY+PORT_KEYS;i++)if(i!=PORT_KEY+10&&source[i]!=target[i]){*field=i;return 1;}
    for(unsigned i=PORT_PARTDEF;i<107;i++)if(!(i>=PORT_ROWS+8&&i<PORT_ROWS+16)&&source[i]!=target[i]){*field=i;return 2;}
    for(unsigned i=0;i<8;i++)if((source[PORT_SEVER+i]==65535u)!=(target[PORT_SEVER+i]==65535u)){*field=PORT_SEVER+i;return 3;}
    return 0;
}
