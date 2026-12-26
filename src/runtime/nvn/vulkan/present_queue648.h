// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <vulkan/vulkan.h>
// One executing and at most one waiting present. No frame dropping or unbounded backlog.
#define XTH_PRESENT_CAP648 2
typedef struct {
    VkSwapchainKHR swapchain;VkSemaphore wait;
    uint32_t image,present_id;uint64_t desired_ns;
    int timed,generated;
} XthPresentJob648;
typedef struct {uint64_t real,generated,worker_ns;VkResult error;} XthPresentResult648;
typedef struct {
    pthread_mutex_t mutex;pthread_cond_t changed;pthread_t thread;
    XthPresentJob648 jobs[XTH_PRESENT_CAP648];
    uint64_t write,read;int started,stop;
    XthPresentResult648 result;
    VkResult (*present)(void *,const XthPresentJob648 *);
    uint64_t (*now)(void);void *context;
} XthPresentQueue648;
static void *xth_present_worker648(void *opaque) {
    XthPresentQueue648 *q=opaque;
    pthread_mutex_lock(&q->mutex);
    for(;;) {
        while(q->read==q->write && !q->stop)pthread_cond_wait(&q->changed,&q->mutex);
        if(q->read==q->write && q->stop)break;
        XthPresentJob648 job=q->jobs[q->read%XTH_PRESENT_CAP648];
        pthread_mutex_unlock(&q->mutex);
        uint64_t before=q->now();VkResult result=q->present(q->context,&job);
        uint64_t elapsed=q->now()-before;
        pthread_mutex_lock(&q->mutex);
        q->result.worker_ns+=elapsed;
        if(result==VK_SUCCESS || result==VK_SUBOPTIMAL_KHR) {
            if(job.generated)q->result.generated++;else q->result.real++;
        } else if(q->result.error==VK_SUCCESS || result==VK_ERROR_SURFACE_LOST_KHR)q->result.error=result;
        q->read++;
        pthread_cond_broadcast(&q->changed);
    }
    pthread_mutex_unlock(&q->mutex);return NULL;
}
static int xth_present_start648(XthPresentQueue648 *q,VkResult (*present)(void *,const XthPresentJob648 *),void *context,uint64_t (*now)(void)) {
    memset(q,0,sizeof *q);q->present=present;q->context=context;q->now=now;
    if(pthread_mutex_init(&q->mutex,NULL))return 0;
    if(pthread_cond_init(&q->changed,NULL)){pthread_mutex_destroy(&q->mutex);return 0;}
    if(pthread_create(&q->thread,NULL,xth_present_worker648,q)) {
        pthread_cond_destroy(&q->changed);pthread_mutex_destroy(&q->mutex);return 0;
    }
    q->started=1;return 1;
}
static void xth_present_push648(XthPresentQueue648 *q,XthPresentJob648 job) {
    pthread_mutex_lock(&q->mutex);
    while(q->write-q->read>=XTH_PRESENT_CAP648)pthread_cond_wait(&q->changed,&q->mutex);
    q->jobs[q->write%XTH_PRESENT_CAP648]=job;q->write++;
    pthread_cond_broadcast(&q->changed);pthread_mutex_unlock(&q->mutex);
}
static XthPresentResult648 xth_present_take648(XthPresentQueue648 *q,int drain) {
    XthPresentResult648 result={0};if(!q->started)return result;
    pthread_mutex_lock(&q->mutex);
    while(drain && q->read!=q->write)pthread_cond_wait(&q->changed,&q->mutex);
    result=q->result;memset(&q->result,0,sizeof q->result);
    pthread_mutex_unlock(&q->mutex);return result;
}
static void xth_present_stop648(XthPresentQueue648 *q) {
    if(!q->started)return;
    pthread_mutex_lock(&q->mutex);q->stop=1;pthread_cond_broadcast(&q->changed);pthread_mutex_unlock(&q->mutex);
    pthread_join(q->thread,NULL);q->started=0;
    pthread_cond_destroy(&q->changed);pthread_mutex_destroy(&q->mutex);
}
