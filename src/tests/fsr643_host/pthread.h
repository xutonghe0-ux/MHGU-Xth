#pragma once
#include <stdint.h>
typedef int pthread_mutex_t;
typedef int pthread_cond_t;
typedef uintptr_t pthread_t;
#define pthread_mutex_init(...) 0
#define pthread_mutex_destroy(...) 0
#define pthread_mutex_lock(...) 0
#define pthread_mutex_unlock(...) 0
#define pthread_cond_init(...) 0
#define pthread_cond_destroy(...) 0
#define pthread_cond_broadcast(...) 0
#define pthread_cond_signal(...) 0
#define pthread_join(...) 0
#define pthread_create(...) 1

#define pthread_cond_timedwait(...) 110
