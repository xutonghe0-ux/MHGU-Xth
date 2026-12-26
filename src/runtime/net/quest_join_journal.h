#pragma once
#include "quest_join_transaction.h"


// Pointer-free scalar record transport core. Native capture/apply adapters must
// supply complete records and stable object generations. No guest memory access.
#define JJOIN_CAP 64u
#define JJOIN_WORDS 24u
enum { JJOIN_SET=1,JJOIN_REMOVE=2 };
typedef struct {
    uint64_t seq,generation;
    uint32_t domain,id,op,count,words[JJOIN_WORDS];
} JoinChange;
typedef struct {
    JoinTxKey key;
    uint64_t cut,last,applied;
    unsigned count,coverage;
    bool begun,invalid;
    JoinChange queued[JJOIN_CAP];
} JoinJournal;
static inline bool jj_record_valid(const JoinChange*r){
    return r&&r->seq&&r->generation&&r->domain&&
      !(r->domain&(r->domain-1))&&!(r->domain&~JTX_COVERAGE)&&
      r->count<=JJOIN_WORDS&&((r->op==JJOIN_SET&&r->count)||
      (r->op==JJOIN_REMOVE&&!r->count));
}
static inline bool jj_begin(JoinJournal*j,JoinTxKey key,uint64_t cut,unsigned coverage){
    if(!j||!jtx_key_valid(key)||!cut||coverage!=JTX_COVERAGE)return false;
    *j=(JoinJournal){.key=key,.cut=cut,.last=cut,.applied=cut,.coverage=coverage,.begun=true};return true;
}
// Called by one owner thread after packet authentication. Duplicates only count
// as harmless while their exact record remains available for comparison.
static inline bool jj_offer(JoinJournal*j,JoinTxKey key,const JoinChange*r){
    if(!j||!j->begun||j->invalid||!jtx_same(j->key,key))return false;
    if(!jj_record_valid(r)){j->invalid=true;return false;}
    if(r->seq<=j->applied){j->invalid=true;return false;}
    if(r->seq<=j->last){
        for(unsigned i=0;i<j->count;i++)if(j->queued[i].seq==r->seq){
            const JoinChange*q=&j->queued[i];
            bool same=q->generation==r->generation&&q->domain==r->domain&&q->id==r->id&&
                      q->op==r->op&&q->count==r->count;
            if(same)for(unsigned k=0;k<r->count;k++)if(q->words[k]!=r->words[k])same=false;
            if(!same)j->invalid=true;return same;
        }
        j->invalid=true;return false;
    }
    if(j->last==UINT64_MAX||r->seq!=j->last+1||j->count==JJOIN_CAP){j->invalid=true;return false;}
    j->queued[j->count++]=*r;j->last=r->seq;return true;
}
static inline bool jj_peek(const JoinJournal*j,JoinChange*out){
    if(!j||!out||!j->begun||j->invalid||!j->count)return false;
    *out=j->queued[0];return true;
}
// Must be called only after native application was verified. Failure does not
// silently discard a change or advance the activation barrier.
static inline bool jj_applied(JoinJournal*j,uint64_t seq,bool native_verified){
    if(!j||j->invalid||!j->count||!native_verified||j->queued[0].seq!=seq)return false;
    j->applied=seq;--j->count;
    for(unsigned i=0;i<j->count;i++)j->queued[i]=j->queued[i+1];return true;
}
static inline bool jj_caught_up(const JoinJournal*j,JoinTxKey key,uint64_t barrier){
    return j&&j->begun&&!j->invalid&&jtx_same(j->key,key)&&barrier>=j->cut&&
           !j->count&&j->applied==barrier&&j->last==barrier;
}
