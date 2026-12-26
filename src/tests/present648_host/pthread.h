// Test-only pthread compatibility using real Windows synchronization and threads.
#pragma once
#include <windows.h>
#include <stdlib.h>
typedef SRWLOCK pthread_mutex_t;typedef CONDITION_VARIABLE pthread_cond_t;typedef HANDLE pthread_t;
static int pthread_mutex_init(pthread_mutex_t *m,void *a){(void)a;InitializeSRWLock(m);return 0;}
static int pthread_mutex_destroy(pthread_mutex_t *m){(void)m;return 0;}
static int pthread_mutex_lock(pthread_mutex_t *m){AcquireSRWLockExclusive(m);return 0;}
static int pthread_mutex_unlock(pthread_mutex_t *m){ReleaseSRWLockExclusive(m);return 0;}
static int pthread_cond_init(pthread_cond_t *c,void *a){(void)a;InitializeConditionVariable(c);return 0;}
static int pthread_cond_destroy(pthread_cond_t *c){(void)c;return 0;}
static int pthread_cond_wait(pthread_cond_t *c,pthread_mutex_t *m){return SleepConditionVariableSRW(c,m,INFINITE,0)?0:1;}
static int pthread_cond_broadcast(pthread_cond_t *c){WakeAllConditionVariable(c);return 0;}
typedef struct{void *(*fn)(void *);void *arg;} XthTestThread;
static DWORD WINAPI xth_test_start(void *p){XthTestThread t=*(XthTestThread*)p;free(p);t.fn(t.arg);return 0;}
static int pthread_create(pthread_t *t,void *a,void *(*fn)(void *),void *arg){(void)a;XthTestThread *p=malloc(sizeof *p);if(!p)return 1;*p=(XthTestThread){fn,arg};*t=CreateThread(NULL,0,xth_test_start,p,0,NULL);if(!*t){free(p);return 1;}return 0;}
static int pthread_join(pthread_t t,void **v){(void)v;WaitForSingleObject(t,INFINITE);CloseHandle(t);return 0;}
