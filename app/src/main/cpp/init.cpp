#include "init.h"

jobject g_context = nullptr;

void initCx(JNIEnv *env, jobject context) {

    if (g_context != nullptr) {
        env->DeleteGlobalRef(g_context);
        g_context = nullptr;
    }

    jclass cls = env->GetObjectClass(context);

    jmethodID method = env->GetMethodID(
            cls,
            "getApplicationContext",
            "()Landroid/content/Context;"
    );

    jobject appContext = env->CallObjectMethod(context, method);

    g_context = env->NewGlobalRef(appContext);

    env->DeleteLocalRef(appContext);
    env->DeleteLocalRef(cls);
}