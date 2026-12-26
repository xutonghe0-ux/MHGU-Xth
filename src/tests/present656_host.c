#include <assert.h>
#include <stdio.h>
#include "present_queue648.h"
#include "latency647.h"
static XthPresentQueue648 queue;
static HANDLE entered,release_call;
static unsigned order[1000],calls;
static DWORD worker_id,caller_id;
static uint64_t now_ns(void){LARGE_INTEGER f,n;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&n);return (uint64_t)(n.QuadPart*1e9/f.QuadPart);}
static VkResult mock(void *ctx,const XthPresentJob648 *job){
 assert(ctx==(void*)123);assert(GetCurrentThreadId()!=caller_id);worker_id=GetCurrentThreadId();
 unsigned i=calls++;order[i]=job->image;
 assert(job->wait==(VkSemaphore)(uintptr_t)(job->image+100));
 assert(job->swapchain==(VkSwapchainKHR)(uintptr_t)900);
 assert(job->desired_ns==1000000ull+job->image && job->timed==1);
 SetEvent(entered);WaitForSingleObject(release_call,INFINITE);
 return job->image==8?VK_ERROR_OUT_OF_DATE_KHR:job->image==9?VK_ERROR_SURFACE_LOST_KHR:job->image==7?VK_SUBOPTIMAL_KHR:VK_SUCCESS;
}
static XthPresentJob648 job(unsigned i){return (XthPresentJob648){.swapchain=(VkSwapchainKHR)(uintptr_t)900,.wait=(VkSemaphore)(uintptr_t)(i+100),.image=i,.present_id=i+1,.desired_ns=1000000ull+i,.timed=1,.generated=i%2};}
static void *producer(void *p){(void)p;xth_present_push648(&queue,job(2));return NULL;}
int main(void){
 caller_id=GetCurrentThreadId();entered=CreateEvent(NULL,TRUE,FALSE,NULL);release_call=CreateEvent(NULL,TRUE,FALSE,NULL);
 assert(xth_present_start648(&queue,mock,(void*)123,now_ns));
 xth_present_push648(&queue,job(0));assert(WaitForSingleObject(entered,2000)==WAIT_OBJECT_0);
 xth_present_push648(&queue,job(1));
 XthPresentResult648 r=xth_present_take648(&queue,0);assert(!r.real&&!r.generated);
 pthread_t p;assert(!pthread_create(&p,NULL,producer,NULL));Sleep(20);
 pthread_mutex_lock(&queue.mutex);assert(queue.write==2&&queue.read==0);pthread_mutex_unlock(&queue.mutex);
 assert(WaitForSingleObject(p,0)==WAIT_TIMEOUT);SetEvent(release_call);pthread_join(p,NULL);
 r=xth_present_take648(&queue,1);assert(r.real==2&&r.generated==1&&r.error==VK_SUCCESS&&r.worker_ns>0);
 assert(calls==3&&order[0]==0&&order[1]==1&&order[2]==2);
 r=xth_present_take648(&queue,0);assert(!r.real&&!r.generated&&!r.worker_ns&&!r.error);
 for(unsigned i=3;i<10;i++)xth_present_push648(&queue,job(i));
 r=xth_present_take648(&queue,1);assert(r.real==2&&r.generated==3&&r.error==VK_ERROR_SURFACE_LOST_KHR);
 for(unsigned i=0;i<200;i++)xth_present_push648(&queue,job(10+i));
 r=xth_present_take648(&queue,1);assert(r.real==100&&r.generated==100&&!r.error);
 for(unsigned i=0;i<calls;i++)assert(order[i]==i);
 xth_present_push648(&queue,job(210));xth_present_stop648(&queue);assert(calls==211&&!queue.started);
 // Recreate the worker after all jobs and handles have retired.
 assert(xth_present_start648(&queue,mock,(void*)123,now_ns));xth_present_push648(&queue,job(211));r=xth_present_take648(&queue,1);assert(r.generated==1);xth_present_stop648(&queue);
 assert(worker_id!=caller_id);
 assert(xth_lsfg_period647(60)==16666666ull);
 XthLsfgSize647 a=xth_lsfg_size647(1920,1080,60,120);assert(a.high&&a.w==1280&&a.h==720&&a.flow_w==640);
 a=xth_lsfg_size647(1920,1080,30,60);assert(!a.high&&a.w==1920&&a.h==1080&&a.flow_w==960);
 puts("PASS real threaded presentation queue, 2-request bound and backpressure, FIFO ordering, owned arguments, completed-only counters, error priority, drain, restart, LSFG processing size");
 CloseHandle(entered);CloseHandle(release_call);return 0;
}
