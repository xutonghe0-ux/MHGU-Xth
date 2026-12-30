static char *material_read668(const char *path) {
    FILE *file=fopen(path,"rb");
    if (!file) return NULL;
    const size_t limit=65536;
    char *src=malloc(limit+1);
    if (!src) { fclose(file); return NULL; }
    size_t len=fread(src,1,limit+1,file);
    bool bad=ferror(file)||!len||len>limit||memchr(src,0,len);
    fclose(file);
    if (bad) { free(src); return NULL; }
    src[len]=0;
    return src;
}

// Preserve the game's descriptors, interpolators, coverage and depth. Replace the
// first material color output after the original fragment entry point executes.
static char *material_wrap668(const char *original,const char *effect) {
    const char *entry=strstr(original,"void main() {");
    if (!entry || !strstr(original,"layout(location = 0) out vec4 c0;")) return NULL;
    if (!strncmp(effect,"\xef\xbb\xbf",3)) effect+=3;
    const char *const forbidden[]={"#","layout","uniform","buffer","image","atomic","shared","gl_FragDepth",
                                  "gl_SampleMask","discard","void main","sampler","subpass"};
    for (size_t i=0;i<sizeof(forbidden)/sizeof(*forbidden);++i)
        if (strstr(effect,forbidden[i])) return NULL;
    size_t prefix=entry-original;
    size_t cap=strlen(original)+strlen(effect)+192;
    char *result=malloc(cap);
    if (result)
        snprintf(result,cap,"%.*svoid xthOriginal668%s\n%s\n"
                 "void main() { xthOriginal668(); c0 = XthMaterial(c0); }\n",
                 (int)prefix,original,entry+strlen("void main"),effect);
    return result;
}
