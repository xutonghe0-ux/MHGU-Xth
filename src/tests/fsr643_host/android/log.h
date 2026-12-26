#pragma once
#include <stdarg.h>
#include <stdio.h>
#define ANDROID_LOG_INFO 1
#define ANDROID_LOG_WARN 2
#define ANDROID_LOG_ERROR 3
static int __android_log_print(int l,const char*t,const char*f,...) {va_list a;va_start(a,f);int n=vprintf(f,a);va_end(a);puts("");return n;}
