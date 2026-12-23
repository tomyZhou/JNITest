#include <jni.h>
#include "adu.h"

jboolean adus(
        JNIEnv *env,
        jobject context) {

    // 获取 ContentResolver
    jclass contextClass = env->GetObjectClass(context);

    jmethodID getContentResolver = env->GetMethodID(
            contextClass,
            "getContentResolver",
            "()Landroid/content/ContentResolver;"
    );

    jobject resolver = env->CallObjectMethod(
            context,
            getContentResolver
    );

    // Settings.Global
    jclass globalClass = env->FindClass(
            "android/provider/Settings$Global"
    );

    // ADB_ENABLED
    jfieldID adbField = env->GetStaticFieldID(
            globalClass,
            "ADB_ENABLED",
            "Ljava/lang/String;"
    );

    jobject adbKey = env->GetStaticObjectField(
            globalClass,
            adbField
    );

    // Settings.Global.getInt()
    jmethodID getIntMethod = env->GetStaticMethodID(
            globalClass,
            "getInt",
            "(Landroid/content/ContentResolver;Ljava/lang/String;I)I"
    );

    jint enabled = env->CallStaticIntMethod(
            globalClass,
            getIntMethod,
            resolver,
            adbKey,
            0
    );

    return enabled == 1 ? JNI_TRUE : JNI_FALSE;
}