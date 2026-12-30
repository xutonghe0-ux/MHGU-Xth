#include <stdio.h>
// Single-pass ReShade FX subset. Keep the existing presentation descriptor layout.
static char *custom_source664(void) {
    FILE *file=fopen("custom.glsl","rb");
    bool fx=!file;
    if(fx)file=fopen("custom.fx","rb");
    if(!file)return NULL;
    char *buf=malloc(65537);
    if(!buf){fclose(file);return NULL;}
    size_t n=fread(buf,1,65537,file);
    bool bad=ferror(file)||!n||n>65536||memchr(buf,0,n);
    fclose(file);
    if(bad){free(buf);return NULL;}
    buf[n]=0;
    char *body=buf;
    if(!strncmp(body,"\xef\xbb\xbf",3))body+=3;
    char entry[128]="";
    if(fx){
        char *tech=strstr(body,"technique");
        char *ps=tech?strstr(tech,"PixelShader"):NULL;
        char *eq=ps?strchr(ps,'='):NULL;
        if(!eq||strstr(ps+11,"PixelShader")||sscanf(eq+1," %127[a-zA-Z0-9_]",entry)!=1){free(buf);return NULL;}
        *tech=0;
        const char *remove[]={"#include \"ReShade.fxh\"","<none>",": SV_Target",": SV_POSITION",": TEXCOORD0",": TEXCOORD",": SV_Position"};
        for(size_t i=0;i<sizeof(remove)/sizeof(*remove);i++){
            char *p;
            while((p=strstr(body,remove[i])))memset(p,' ',strlen(remove[i]));
        }
        char *p;
        while((p=strstr(body,"ReShade::BackBuffer")))memset(p,' ',9);
    }
    const char *blocked[]={"layout","uniform","buffer ","imageStore","subpass","shared ","#","gl_FragDepth","push_constant"};
    for(size_t i=0;i<sizeof(blocked)/sizeof(*blocked);i++)
        if(strstr(body,blocked[i])){free(buf);return NULL;}
    char *out=malloc(n+2048);
    if(out)snprintf(out,n+2048,
        "#version 450\nlayout(set=0,binding=0) uniform sampler2D BackBuffer;\n"
        "layout(location=0) in vec2 uv;\nlayout(location=0) out vec4 o;\n"
        "#define BUFFER_PIXEL_SIZE (1.0/vec2(textureSize(BackBuffer,0)))\n"
        "#define float2 vec2\n#define float3 vec3\n#define float4 vec4\n#define tex2D texture\n"
        "#define lerp mix\n#define frac fract\n#define saturate(x) clamp(x,0.0,1.0)\n"
        "%s\nvoid main(){o=vec4((%s(%s)).rgb,1.0);}\n",body,fx?entry:"XthMain",
        fx?(strstr(body,"float4 pos")?"gl_FragCoord,uv":"uv"):"uv,texture(BackBuffer,uv).rgb");
    free(buf);
    return out;
}
