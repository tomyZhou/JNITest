//
// Created by admin on 2026/12/19.
//

#include "tz.h"
#include <jni.h>

jstring getTz(
        JNIEnv *env,
        jobject thiz) {

    jclass timeZoneClass = env->FindClass("java/util/TimeZone");

    jmethodID getDefault = env->GetStaticMethodID(
            timeZoneClass,
            "getDefault",
            "()Ljava/util/TimeZone;"
    );

    jobject timeZone = env->CallStaticObjectMethod(
            timeZoneClass,
            getDefault
    );

    jmethodID getID = env->GetMethodID(
            timeZoneClass,
            "getID",
            "()Ljava/lang/String;"
    );

    jstring timeZoneId = (jstring) env->CallObjectMethod(timeZone,getID);

    env->DeleteLocalRef(timeZone);
    env->DeleteLocalRef(timeZoneClass);

    return timeZoneId;
}
