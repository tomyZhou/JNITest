//
// Created by admin on 2026/12/21.
//

#include "uz.h"

#include <jni.h>
#include <string>
#include <android/log.h>

#define LOG_TAG "JNI_ZIP"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

bool uz(
        JNIEnv* env,
        jobject context
) {


    // 第1：获取输入路径 获取 context.getExternalFilesDir(null)
    jclass contextClass = env->GetObjectClass(context);

    jmethodID getExternalFilesDir = env->GetMethodID(
            contextClass,
            "getExternalFilesDir",
            "(Ljava/lang/String;)Ljava/io/File;"
    );

    jobject dirFile = env->CallObjectMethod(
            context,
            getExternalFilesDir,
            nullptr
    );

    if (dirFile == nullptr || env->ExceptionCheck()) {
        env->ExceptionClear();
        LOGE("getExternalFilesDir failed");
        return JNI_FALSE;
    }

    // File.getAbsolutePath()
    jclass fileClassA = env->FindClass("java/io/File");

    jmethodID getAbsolutePath = env->GetMethodID(
            fileClassA,
            "getAbsolutePath",
            "()Ljava/lang/String;"
    );

    jstring jDirPath = (jstring) env->CallObjectMethod(
            dirFile,
            getAbsolutePath
    );

    const char* dirPath = env->GetStringUTFChars(
            jDirPath, nullptr
    );

    std::string baseDir(dirPath);

    env->ReleaseStringUTFChars(jDirPath, dirPath);
    env->DeleteLocalRef(jDirPath);
    env->DeleteLocalRef(dirFile);
    env->DeleteLocalRef(fileClassA);
    env->DeleteLocalRef(contextClass);

    // 设置 ZIP 路径
    std::string zipPath = baseDir + "/game.zip";
    LOGD("ZIP Path: %s", zipPath.c_str());



    // 第2：获取输出路径，获取filesDir 内部私有目录  /data/data/com.example.app/files
    // 1. 获取 context.getFilesDir()
    jclass contextClass2 = env->GetObjectClass(context);

    jmethodID getFilesDir = env->GetMethodID(
            contextClass2,
            "getFilesDir",
            "()Ljava/io/File;"
    );

    jobject outFilesDir = env->CallObjectMethod(
            context,
            getFilesDir
    );

    jclass fileClassOut = env->FindClass("java/io/File");
    jmethodID getFileAbsolutePath = env->GetMethodID(
            fileClassOut,
            "getAbsolutePath",
            "()Ljava/lang/String;"
    );

// 3. 将 File 对象转换成 jstring
    jstring joutPath = (jstring) env->CallObjectMethod(
            outFilesDir,
            getFileAbsolutePath
    );

// 4. 转换成 C++ std::string
    const char* pathStr = env->GetStringUTFChars(joutPath, nullptr);

    std::string outPath(pathStr);

    LOGD("FilesDir: %s", pathStr);

// 5. 释放资源
    env->ReleaseStringUTFChars(joutPath, pathStr);

    env->DeleteLocalRef(joutPath);
    env->DeleteLocalRef(outFilesDir);
    env->DeleteLocalRef(fileClassOut);
    env->DeleteLocalRef(contextClass2);

    // 设置解压目录
    std::string outputDir = outPath  + "/game";
    LOGD("Output Dir: %s", outputDir.c_str());

    //3:开始
    // FileInputStream
    jclass fisClass = env->FindClass("java/io/FileInputStream");
    jmethodID fisInit = env->GetMethodID(
            fisClass, "<init>", "(Ljava/lang/String;)V"
    );

    jstring jZipPath = env->NewStringUTF(zipPath.c_str());
    jobject fis = env->NewObject(fisClass, fisInit, jZipPath);
    env->DeleteLocalRef(jZipPath);

    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        LOGE("Cannot open ZIP file");
        return false;
    }

    // ZipInputStream
    jclass zisClass = env->FindClass("java/util/zip/ZipInputStream");
    jmethodID zisInit = env->GetMethodID(
            zisClass, "<init>", "(Ljava/io/InputStream;)V"
    );

    jobject zis = env->NewObject(zisClass, zisInit, fis);

    // File
    jclass fileClassNew = env->FindClass("java/io/File");
    jmethodID fileInit = env->GetMethodID(
            fileClassNew, "<init>", "(Ljava/lang/String;)V"
    );

    // File.getCanonicalPath()
    jmethodID canonicalPath = env->GetMethodID(
            fileClassNew, "getCanonicalPath", "()Ljava/lang/String;"
    );

    // File.mkdirs()
    jmethodID mkdirs = env->GetMethodID(
            fileClassNew, "mkdirs", "()Z"
    );

    // FileOutputStream
    jclass fosClass = env->FindClass("java/io/FileOutputStream");
    jmethodID fosInit = env->GetMethodID(
            fosClass, "<init>", "(Ljava/lang/String;)V"
    );

    // ZipInputStream.getNextEntry()
    jmethodID getNextEntry = env->GetMethodID(
            zisClass, "getNextEntry",
            "()Ljava/util/zip/ZipEntry;"
    );

    // ZipInputStream.read(byte[])
    jmethodID readMethod = env->GetMethodID(
            zisClass, "read", "([B)I"
    );

    // ZipInputStream.closeEntry()
    jmethodID closeEntry = env->GetMethodID(
            zisClass, "closeEntry", "()V"
    );

    // Buffer
    const int BUFFER_SIZE = 8192;
    jbyteArray buffer = env->NewByteArray(BUFFER_SIZE);

    jstring jOutputDir = env->NewStringUTF(outputDir.c_str());
    jobject rootFile = env->NewObject(fileClassNew, fileInit, jOutputDir);
    env->DeleteLocalRef(jOutputDir);

    jstring rootCanonical = (jstring) env->CallObjectMethod(
            rootFile, canonicalPath
    );

    const char* rootPath = env->GetStringUTFChars(rootCanonical, nullptr);
    std::string root = rootPath;
    env->ReleaseStringUTFChars(rootCanonical, rootPath);
    env->DeleteLocalRef(rootCanonical);

    // Create root directory
    env->CallBooleanMethod(rootFile, mkdirs);

    // Iterate ZIP entries
    jobject entry;

    while ((entry = env->CallObjectMethod(zis, getNextEntry)) != nullptr) {

        // ZipEntry.getName()
        jclass entryClass = env->GetObjectClass(entry);
        jmethodID getName = env->GetMethodID(
                entryClass, "getName", "()Ljava/lang/String;"
        );

        jmethodID isDirectory = env->GetMethodID(
                entryClass, "isDirectory", "()Z"
        );

        jstring jEntryName = (jstring) env->CallObjectMethod(
                entry, getName
        );

        const char* entryName = env->GetStringUTFChars(
                jEntryName, nullptr
        );

        std::string relativePath(entryName);

        env->ReleaseStringUTFChars(jEntryName, entryName);

        // Prevent ZIP Slip
        if (relativePath.empty() ||
            relativePath[0] == '/' ||
            relativePath.find('\\') != std::string::npos ||
            relativePath.find(':') != std::string::npos ||
            relativePath.find("../") != std::string::npos ||
            relativePath == "..") {

            LOGE("Invalid ZIP entry: %s", relativePath.c_str());
            env->DeleteLocalRef(jEntryName);
            env->DeleteLocalRef(entryClass);
            env->DeleteLocalRef(entry);
            env->CallVoidMethod(zis, closeEntry);
            continue;
        }

        std::string fullPath = root + "/" + relativePath;

        jstring jFullPath = env->NewStringUTF(fullPath.c_str());
        jobject outputFile = env->NewObject(
                fileClassNew, fileInit, jFullPath
        );
        env->DeleteLocalRef(jFullPath);

        // Verify canonical path is inside root
        jstring jCanonical = (jstring) env->CallObjectMethod(
                outputFile, canonicalPath
        );

        const char* canonical = env->GetStringUTFChars(
                jCanonical, nullptr
        );

        std::string canonicalStr(canonical);
        env->ReleaseStringUTFChars(jCanonical, canonical);
        env->DeleteLocalRef(jCanonical);

        if (canonicalStr.compare(0, root.size() + 1, root + "/") != 0) {
            LOGE("ZIP Slip blocked");
            env->DeleteLocalRef(outputFile);
            env->DeleteLocalRef(jEntryName);
            env->DeleteLocalRef(entryClass);
            env->DeleteLocalRef(entry);
            env->CallVoidMethod(zis, closeEntry);
            continue;
        }

        jboolean isDir = env->CallBooleanMethod(entry, isDirectory);

        if (isDir) {
            env->CallBooleanMethod(outputFile, mkdirs);
        } else {
            // Create parent directory
            jmethodID getParentFile = env->GetMethodID(
                    fileClassNew, "getParentFile", "()Ljava/io/File;"
            );

            jobject parent = env->CallObjectMethod(
                    outputFile, getParentFile
            );

            if (parent != nullptr) {
                env->CallBooleanMethod(parent, mkdirs);
                env->DeleteLocalRef(parent);
            }

            // FileOutputStream
            const char* path = env->GetStringUTFChars(
                    jEntryName, nullptr
            );

            // Use canonical path for output
            jstring jCanonicalPath = env->NewStringUTF(
                    canonicalStr.c_str()
            );

            jobject fos = env->NewObject(
                    fosClass, fosInit, jCanonicalPath
            );

            env->DeleteLocalRef(jCanonicalPath);

            while (true) {
                jint count = env->CallIntMethod(
                        zis, readMethod, buffer
                );

                if (count <= 0) break;

                jmethodID writeMethod = env->GetMethodID(
                        fosClass, "write", "([BII)V"
                );

                env->CallVoidMethod(
                        fos, writeMethod, buffer, 0, count
                );
            }

            jmethodID closeFos = env->GetMethodID(
                    fosClass, "close", "()V"
            );

            env->CallVoidMethod(fos, closeFos);
            env->DeleteLocalRef(fos);

            env->ReleaseStringUTFChars(jEntryName, path);
        }

        env->CallVoidMethod(zis, closeEntry);

        env->DeleteLocalRef(outputFile);
        env->DeleteLocalRef(jEntryName);
        env->DeleteLocalRef(entryClass);
        env->DeleteLocalRef(entry);
    }

    // Close streams
    jmethodID closeZis = env->GetMethodID(
            zisClass, "close", "()V"
    );

    env->CallVoidMethod(zis, closeZis);

    env->DeleteLocalRef(buffer);
    env->DeleteLocalRef(zis);
    env->DeleteLocalRef(fis);
    env->DeleteLocalRef(rootFile);

    LOGD("ZIP extraction finished");
    return true;
}
