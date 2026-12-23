//
// Created by admin on 2026/12/19.
//


#include "strut.h"
#include <cstring>

bool equals(JNIEnv *env, jstring str, const char *target) {

    if (env == nullptr || str == nullptr || target == nullptr) {
        return false;
    }

    const char *value = env->GetStringUTFChars(str, nullptr);

    if (value == nullptr) {
        return false;
    }

    bool result = strcmp(value, target) == 0;

    env->ReleaseStringUTFChars(str, value);

    return result;
}