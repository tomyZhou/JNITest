//
// Created by admin on 2026/12/19.
//
#ifndef DEVICE_H
#define DEVICE_H

#include <jni.h>
#include <android/log.h>

#define LOG_TAG "DeviceInfo"
#define LOGD(...) \
    __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

#define LOGE(...) \
    __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

jstring getLg(JNIEnv *env, jobject thiz);

jboolean andfix(JNIEnv *env,jstring lang,jstring tz,jboolean adst);

#endif


