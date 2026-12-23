#ifndef CONTEXT_MANAGER_H
#define CONTEXT_MANAGER_H

#include <jni.h>

extern jobject g_context;

void initCx(JNIEnv *env, jobject context);

#endif