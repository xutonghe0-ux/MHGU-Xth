#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>

#include "se_sound.h"
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "../romfs.h"

// Only decoder and file/member names ship with Xth. Audio comes from the user's
// local resident archive after RomFS is mounted and remains in process memory.
#define SE_VOICES 4
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct {
    int active;
    double pos;  // sample index into the local decoded sound
    const int16_t *pcm;
    unsigned length;
    unsigned rate;
    float gain;
} se_voice_t;

static se_voice_t g_v[SE_VOICES];
static int g_trig_count = 0;  // diagnostic: total triggers fired (removed after device check)

static void trigger(const int16_t *pcm, unsigned length, unsigned rate, float gain) {
    pthread_mutex_lock(&g_lock);
    // Take a free voice; if all are busy, steal the oldest one so every notch still sounds,
    // following the scroll frequency even when notches come faster than a short SE finishes.
    int slot = -1;
    for (int i = 0; i < SE_VOICES; i++) if (!g_v[i].active) { slot = i; break; }
    if (slot < 0) {
        slot = 0;
        for (int i = 1; i < SE_VOICES; i++) if (g_v[i].pos < g_v[slot].pos) slot = i;
    }
    g_v[slot].active = 1;
    g_v[slot].pos = 0.0;
    g_v[slot].pcm = pcm;
    g_v[slot].length = length;
    g_v[slot].rate = rate;
    g_v[slot].gain = gain;
    g_trig_count++;
    int n = g_trig_count, v = slot;
    pthread_mutex_unlock(&g_lock);
    fprintf(stderr, "[se] trigger #%d voice=%d\n", n, v);
}

typedef struct { int16_t *pcm; unsigned length, rate; } LocalSound;
static LocalSound local_sounds[2];
static pthread_once_t prepare_once = PTHREAD_ONCE_INIT;
static uint32_t read32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static int16_t read16s(const uint8_t *p) { return (int16_t)(p[0] | (unsigned)p[1]<<8); }

static LocalSound decode_local(const uint8_t *data, size_t bytes) {
    LocalSound result = {0};
    // Resident mono DSP ADPCM, coefficients at 0x18, sample count/rate at 0x60,
    // compressed frames at 0x78. Unsupported formats fail silently without fallback assets.
    if (bytes < 0x80 || read32(data)!=2 || read32(data+4)!=0x01000001u) return result;
    unsigned samples=read32(data+0x60), rate=read32(data+0x64);
    if (!samples || samples>480000 || rate<8000 || rate>192000) return result;
    size_t last=(samples-1)/14u*8u + 1u + ((samples-1)%14u)/2u;
    if (last>=bytes-0x78) return result;
    int16_t *pcm=malloc((size_t)samples*sizeof(*pcm));
    if (!pcm) return result;
    int h0=0,h1=0;
    for (unsigned i=0;i<samples;i++) {
        const uint8_t *frame=data+0x78+(i/14u)*8u;
        unsigned ps=frame[0], n=i%14u, ci=(ps>>4)&7u;
        unsigned packed=frame[1+n/2];
        int nib=(n&1)?(int)(packed&15):(int)(packed>>4);
        if (nib>=8) nib-=16;
        int64_t pred=(int64_t)read16s(data+0x18+ci*4)*h0+(int64_t)read16s(data+0x1a+ci*4)*h1;
        int64_t value=((int64_t)nib*(2048<<(ps&15))+pred+1024)>>11;
        if(value>32767)value=32767;
        if(value< -32768)value=-32768;
        pcm[i]=(int16_t)value;h1=h0;h0=value;
    }
    return (LocalSound){pcm,samples,rate};
}
static void prepare_local(void) {
    const char *path=romfs_host_path("nativeNX/loc/arc/resident.arc");
    FILE *file=path?fopen(path,"rb"):NULL;
    if (!file) { fprintf(stderr,"[Xth] local UI audio unavailable: resident archive missing\n"); return; }
    uint8_t head[12];
    fseek(file,0,SEEK_END);long total=ftell(file);rewind(file);
    if(fread(head,1,sizeof head,file)!=sizeof head || memcmp(head,"ARC\0",4)) { fclose(file);return; }
    unsigned count=head[6]|(unsigned)head[7]<<8;
    if(total<12 || 12ull+count*80ull>(uint64_t)total) { fclose(file);return; }
    const char *names[]={"sound\\se\\system\\wav\\sys_cursor","sound\\se\\system\\wav\\sys_mix_success"};
    for(unsigned i=0;i<count;i++) {
        uint8_t entry[80];
        if(fseek(file,12+(long)i*80,SEEK_SET) || fread(entry,1,80,file)!=80)break;
        for(unsigned k=0;k<2;k++) {
            if(local_sounds[k].pcm || strlen(names[k])>=64 ||
               memcmp(entry,names[k],strlen(names[k])+1) || read32(entry+64)!=2042919769u)continue;
            unsigned compressed=read32(entry+68), size=read32(entry+72)&0x3fffffffu, offset=read32(entry+76);
            if(!compressed || compressed>1048576 || size<0x80 || size>1048576 ||
               (uint64_t)offset+compressed>(uint64_t)total)continue;
            uint8_t *packed=malloc(compressed),*raw=malloc(size);
            if(packed && raw && !fseek(file,offset,SEEK_SET) && fread(packed,1,compressed,file)==compressed) {
                uLongf length=size;
                if(uncompress(raw,&length,packed,compressed)==Z_OK && length==size)
                    {
                    LocalSound sound=decode_local(raw,size);
                    pthread_mutex_lock(&g_lock);local_sounds[k]=sound;pthread_mutex_unlock(&g_lock);
                }
            }
            free(packed);free(raw);
        }
    }
    fclose(file);
    fprintf(stderr,"[Xth] local UI audio cursor=%u mix=%u samples, memory only\n",local_sounds[0].length,local_sounds[1].length);
}
void se_sound_prepare(void) { pthread_once(&prepare_once,prepare_local); }
void se_switch_trigger(void) {
    pthread_mutex_lock(&g_lock);LocalSound sound=local_sounds[0];pthread_mutex_unlock(&g_lock);
    if(sound.pcm)trigger(sound.pcm,sound.length,sound.rate,0.85f);
}
void se_mix_success_trigger(void) {
    pthread_mutex_lock(&g_lock);LocalSound sound=local_sounds[1];pthread_mutex_unlock(&g_lock);
    if(sound.pcm)trigger(sound.pcm,sound.length,sound.rate,0.85f);
}

static inline float clamp1(float v) { return v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v; }

void se_switch_mix(float *output, int frames, int rate, int channels) {
    if (!output || frames <= 0 || rate <= 0 || channels < 2) return;
    pthread_mutex_lock(&g_lock);

    for (int vi = 0; vi < SE_VOICES; vi++) {
        se_voice_t *v = &g_v[vi];
        if (!v->active) continue;
        const double step = rate > 0 ? (double)v->rate / rate : 1.0;
        const float gain = v->gain / 32768.0f;
        for (int i = 0; i < frames; i++) {
            if (v->pos >= v->length) { v->active = 0; break; }
            int idx = (int)v->pos;
            float frac = (float)(v->pos - idx);
            int16_t a = v->pcm[idx];
            int16_t b = idx + 1 < v->length ? v->pcm[idx + 1] : a;
            float s = (a * (1.0f - frac) + b * frac) * gain;
            float *front = output + i * channels;
            front[0] = clamp1(front[0] + s);
            front[1] = clamp1(front[1] + s);
            v->pos += step;
        }
    }
    pthread_mutex_unlock(&g_lock);
}
