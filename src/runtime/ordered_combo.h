#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
static inline int ordered_name_equal(const char *text,size_t n,const char *name) {
 if(strlen(name)!=n)return 0;for(size_t i=0;i<n;i++)if(tolower((unsigned char)text[i])!=tolower((unsigned char)name[i]))return 0;return 1;
}

static const char *const ordered_combo_names[16] = {
    "A","B","X","Y","L3","R3","L","R","ZL","ZR","Plus","Minus","Left","Up","Right","Down"
};
// Stored order is meaningful: retain enabled entries, append newly enabled entries.
static inline void ordered_combo_edit(const char *old, uint32_t mask, char *out, size_t size) {
    uint32_t seen=0; size_t used=0; if(!size)return;out[0]=0;
    for(int pass=0;pass<2;pass++) {
        const char *p=old;
        for(int j=0;j<16;j++) {
            int b=pass?j:-1;
            if(!pass) {
                if(!*p)break;
                size_t n=strcspn(p,"+");
                for(int i=0;i<16;i++)if(ordered_name_equal(p,n,ordered_combo_names[i])){b=i;break;}
                p+=n;if(*p=='+')p++;
            }
            if(b<0||!(mask&(1u<<b))||(seen&(1u<<b)))continue;
            size_t n=strlen(ordered_combo_names[b]);
            if(used+n+(used!=0)>=size)return;
            if(used)out[used++]='+';
            memcpy(out+used,ordered_combo_names[b],n+1);used+=n;seen|=1u<<b;
        }
    }
}
// Cumulative holds: R, then R+X, then R+X+A. Order changes actual rising edges.
static inline uint32_t ordered_combo_prefix(const char *text, unsigned count) {
    uint32_t mask=0;
    while(*text&&count--) {
        size_t n=strcspn(text,"+");
        for(int b=0;b<16;b++)if(ordered_name_equal(text,n,ordered_combo_names[b]))mask|=1u<<b;
        text+=n;if(*text=='+')text++;
    }
    return mask;
}
