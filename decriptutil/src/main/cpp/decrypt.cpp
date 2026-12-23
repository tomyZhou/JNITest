//
// Created by admin on 2026/12/19.
//

#include "decrypt.h"

#include <jni.h>
#include <string>
#include <fstream>
#include <vector>
#in

extern "C"
JNIEXPORT jboolean JNICALL
Java_com_example_app_NativeDecrypt_decryptAsset(
        JNIEnv *env,
        jobject thiz,) {

    bool success = false;

    const char *asset = env->GetStringUTFChars(assetName, nullptr);
    const char *output = env->GetStringUTFChars(outputName, nullptr);
    const char *keyStr = env->GetStringUTFChars(key, nullptr);
    const char *ivStr = env->GetStringUTFChars(iv, nullptr);

    do {
        // 1. 获取 Context.getAssets()
        jclass contextClass = env->GetObjectClass(context);

        jmethodID getAssets = env->GetMethodID(
                contextClass,
                "getAssets",
                "()Landroid/content/res/AssetManager;"
        );

        jobject assetManager = env->CallObjectMethod(
                context, getAssets
        );

        if (env->ExceptionCheck() || !assetManager) {
            env->ExceptionClear();
            break;
        }

        // 2. 获取 AAssetManager
        AAssetManager *manager =
                AAssetManager_fromJava(env, assetManager);

        if (!manager) break;

        // 3. 打开 assets 文件
        AAsset *file = AAssetManager_open(
                manager, asset, AASSET_MODE_STREAMING
        );

        if (!file) break;

        off_t length = AAsset_getLength(file);

        if (length <= 0 || length > 100 * 1024 * 1024) {
            AAsset_close(file);
            break;
        }

        std::vector<unsigned char> encrypted(length);

        int readSize = AAsset_read(
                file, encrypted.data(), length
        );

        AAsset_close(file);

        if (readSize != length) break;

        // 4. AES-256-CBC 解密
        EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();

        if (!ctx) break;

        std::vector<unsigned char> decrypted(length + 16);

        int outLen1 = 0;
        int outLen2 = 0;

        bool ok = EVP_DecryptInit_ex(
                ctx,
                EVP_aes_256_cbc(),
                nullptr,
                reinterpret_cast<const unsigned char *>(keyStr),
                reinterpret_cast<const unsigned char *>(ivStr)
        ) == 1;

        if (ok) {
            ok = EVP_DecryptUpdate(
                    ctx,
                    decrypted.data(),
                    &outLen1,
                    encrypted.data(),
                    readSize
            ) == 1;
        }

        if (ok) {
            ok = EVP_DecryptFinal_ex(
                    ctx,
                    decrypted.data() + outLen1,
                    &outLen2
            ) == 1;
        }

        EVP_CIPHER_CTX_free(ctx);

        if (!ok) break;

        // 5. 获取 Context.getFilesDir()
        jmethodID getFilesDir = env->GetMethodID(
                contextClass,
                "getFilesDir",
                "()Ljava/io/File;"
        );

        jobject directory = env->CallObjectMethod(
                context, getFilesDir
        );

        if (env->ExceptionCheck() || !directory) {
            env->ExceptionClear();
            break;
        }

        jclass fileClass = env->GetObjectClass(directory);

        jmethodID getAbsolutePath = env->GetMethodID(
                fileClass,
                "getAbsolutePath",
                "()Ljava/lang/String;"
        );

        jstring dirPath = (jstring) env->CallObjectMethod(
                directory, getAbsolutePath
        );

        if (env->ExceptionCheck() || !dirPath) {
            env->ExceptionClear();
            break;
        }

        const char *dir = env->GetStringUTFChars(
                dirPath, nullptr
        );

        std::string outputPath = std::string(dir) + "/" + output;

        env->ReleaseStringUTFChars(dirPath, dir);

        // 6. 写入私有目录
        std::ofstream out(
                outputPath,
                std::ios::binary | std::ios::trunc
        );

        if (!out.is_open()) break;

        out.write(
                reinterpret_cast<const char *>(decrypted.data()),
                outLen1 + outLen2
        );

        out.flush();

        success = out.good();

        out.close();

        env->DeleteLocalRef(dirPath);
        env->DeleteLocalRef(directory);
        env->DeleteLocalRef(fileClass);
        env->DeleteLocalRef(assetManager);
        env->DeleteLocalRef(contextClass);

    } while (false);

    env->ReleaseStringUTFChars(assetName, asset);
    env->ReleaseStringUTFChars(outputName, output);
    env->ReleaseStringUTFChars(key, keyStr);
    env->ReleaseStringUTFChars(iv, ivStr);

    return success ? JNI_TRUE : JNI_FALSE;
}
