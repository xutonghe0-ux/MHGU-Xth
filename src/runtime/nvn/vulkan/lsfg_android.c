// SPDX-License-Identifier: GPL-3.0-or-later
#include "vk.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_system.h>
#include <jni.h>
void vk_lsfg_import(void) {
    JNIEnv *env=SDL_GetAndroidJNIEnv();jobject a=SDL_GetAndroidActivity();
    if(env && a) {
        jclass cls=(*env)->GetObjectClass(env,a);
        jmethodID method=cls?(*env)->GetMethodID(env,cls,"openLosslessImport","()V"):NULL;
        if(method)(*env)->CallVoidMethod(env,a,method);
        if((*env)->ExceptionCheck(env))(*env)->ExceptionClear(env);
        if(cls)(*env)->DeleteLocalRef(env,cls);
        (*env)->DeleteLocalRef(env,a);
    }
}
