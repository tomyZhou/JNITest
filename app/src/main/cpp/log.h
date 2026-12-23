//
// Created by admin on 2026/12/19.
//

#ifndef JNITEST_LOG_H
#define JNITEST_LOG_H

#define LOG_TAG "log"
#define LOGD(...) \
    __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

#define LOGE(...) \
    __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

#endif //JNITEST_LOG_H
