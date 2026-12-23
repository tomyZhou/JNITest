
#include "Ae.h"
#include "init.h"
#include "log.h"
#include <jni.h>
#include <string>
#include <vector>
#include <fstream>
#include <cstdio>
#include <cstdint>
#include <android/log.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <sys/stat.h>
#include <unistd.h>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

// =====================================================
// 固定配置
// =====================================================

static const char *ASSET_FILE = "game.js";
static const char *OUTPUT_DIR = "";
static const char *OUTPUT_FILE = "game.zip";

static const size_t AES_KEY_SIZE = 32;
static const size_t GCM_NONCE_SIZE = 12;
static const size_t GCM_TAG_SIZE = 16;

// AES-256 KEY
// 必须与加密端完全一致
static const unsigned char AES_KEY[AES_KEY_SIZE] = {
        0x11, 0x22, 0x33, 0x44,
        0x55, 0x66, 0x77, 0x88,
        0x99, 0xaa, 0xbb, 0xcc,
        0xdd, 0xee, 0xff, 0x10,
        0x21, 0x32, 0x43, 0x54,
        0x65, 0x76, 0x87, 0x98,
        0xa9, 0xba, 0xcb, 0xdc,
        0xed, 0xfe, 0x0f, 0x01
};

// =====================================================
// JNI 异常检查
// =====================================================

static bool checkException(JNIEnv *env) {

    if (env->ExceptionCheck()) {
        LOGE("JNI Java exception:");
        env->ExceptionDescribe();
        env->ExceptionClear();
        return true;
    }

    return false;
}

// =====================================================
// AES-256-GCM 解密
//
// 文件格式：
// [12字节Nonce][Ciphertext][16字节Tag]
//
// Cipher.doFinal() 自动验证 Tag
// =====================================================

static bool aesDecrypt(
        JNIEnv *env,
        const std::vector<unsigned char> &encrypted,
        std::vector<unsigned char> &decrypted) {

    LOGD("Start AES-256-GCM decrypt");

    // 1. 检查文件长度
    if (encrypted.size() < GCM_NONCE_SIZE + GCM_TAG_SIZE) {
        LOGE("Encrypted file too small");
        return false;
    }

    // JNI数组长度限制
    size_t cipherSize = encrypted.size() - GCM_NONCE_SIZE;

    if (cipherSize > static_cast<size_t>(INT32_MAX)) {
        LOGE("Encrypted file too large");
        return false;
    }

    // 2. 从文件头读取Nonce，也就是IV，直接从加密内容里读取。不用手动设置
    jbyteArray nonceArray = env->NewByteArray(
            static_cast<jsize>(GCM_NONCE_SIZE)
    );

    if (!nonceArray || checkException(env)) {
        LOGE("Create nonce array failed");
        return false;
    }

    env->SetByteArrayRegion(
            nonceArray,
            0,
            static_cast<jsize>(GCM_NONCE_SIZE),
            reinterpret_cast<const jbyte *>(encrypted.data())
    );

    if (checkException(env)) {
        env->DeleteLocalRef(nonceArray);
        return false;
    }

    // 3. 创建AES SecretKeySpec
    jclass keyClass = env->FindClass(
            "javax/crypto/spec/SecretKeySpec"
    );

    if (!keyClass || checkException(env)) {
        env->DeleteLocalRef(nonceArray);
        return false;
    }

    jmethodID keyConstructor = env->GetMethodID(
            keyClass,
            "<init>",
            "([BLjava/lang/String;)V"
    );

    if (!keyConstructor || checkException(env)) {
        env->DeleteLocalRef(keyClass);
        env->DeleteLocalRef(nonceArray);
        return false;
    }

    jbyteArray keyArray = env->NewByteArray(
            static_cast<jsize>(AES_KEY_SIZE)
    );

    if (!keyArray || checkException(env)) {
        env->DeleteLocalRef(keyClass);
        env->DeleteLocalRef(nonceArray);
        return false;
    }

    env->SetByteArrayRegion(
            keyArray,
            0,
            static_cast<jsize>(AES_KEY_SIZE),
            reinterpret_cast<const jbyte *>(AES_KEY)
    );

    if (checkException(env)) {
        env->DeleteLocalRef(keyArray);
        env->DeleteLocalRef(keyClass);
        env->DeleteLocalRef(nonceArray);
        return false;
    }

    jstring aesName = env->NewStringUTF("AES");

    jobject secretKey = env->NewObject(
            keyClass,
            keyConstructor,
            keyArray,
            aesName
    );

    if (!secretKey || checkException(env)) {
        env->DeleteLocalRef(aesName);
        env->DeleteLocalRef(keyArray);
        env->DeleteLocalRef(keyClass);
        env->DeleteLocalRef(nonceArray);
        return false;
    }

    // 4. 创建GCMParameterSpec
    jclass gcmClass = env->FindClass(
            "javax/crypto/spec/GCMParameterSpec"
    );

    if (!gcmClass || checkException(env)) {
        return false;
    }

    jmethodID gcmConstructor = env->GetMethodID(
            gcmClass,
            "<init>",
            "(I[B)V"
    );

    if (!gcmConstructor || checkException(env)) {
        return false;
    }

    jobject gcmSpec = env->NewObject(
            gcmClass,
            gcmConstructor,
            128,
            nonceArray
    );

    if (!gcmSpec || checkException(env)) {
        return false;
    }

    // 5. 创建Cipher
    jclass cipherClass = env->FindClass(
            "javax/crypto/Cipher"
    );

    if (!cipherClass || checkException(env)) {
        return false;
    }

    jmethodID getInstance = env->GetStaticMethodID(
            cipherClass,
            "getInstance",
            "(Ljava/lang/String;)Ljavax/crypto/Cipher;"
    );

    if (!getInstance || checkException(env)) {
        return false;
    }

    jstring transformation = env->NewStringUTF(
            "AES/GCM/NoPadding"
    );

    jobject cipher = env->CallStaticObjectMethod(
            cipherClass,
            getInstance,
            transformation
    );

    if (!cipher || checkException(env)) {
        LOGE("Get AES-GCM Cipher failed");
        return false;
    }

    // 6. 初始化解密
    jmethodID initMethod = env->GetMethodID(
            cipherClass,
            "init",
            "(ILjava/security/Key;Ljava/security/spec/AlgorithmParameterSpec;)V"
    );

    if (!initMethod || checkException(env)) {
        return false;
    }

    env->CallVoidMethod(
            cipher,
            initMethod,
            2,              // Cipher.DECRYPT_MODE
            secretKey,
            gcmSpec
    );

    if (checkException(env)) {
        LOGE("Cipher init failed");
        return false;
    }

    LOGD("AES-GCM initialized");

    // 7. 获取doFinal
    jmethodID doFinal = env->GetMethodID(
            cipherClass,
            "doFinal",
            "([B)[B"
    );

    if (!doFinal || checkException(env)) {
        return false;
    }

    // 8. 获取密文数据
    // 前12字节Nonce不参与doFinal
    std::vector<unsigned char> cipherData(
            encrypted.begin() + GCM_NONCE_SIZE,
            encrypted.end()
    );

    jbyteArray inputArray = env->NewByteArray(
            static_cast<jsize>(cipherData.size())
    );

    if (!inputArray || checkException(env)) {
        return false;
    }

    env->SetByteArrayRegion(
            inputArray,
            0,
            static_cast<jsize>(cipherData.size()),
            reinterpret_cast<const jbyte *>(cipherData.data())
    );

    if (checkException(env)) {
        LOGE("Set encrypted data failed");
        return false;
    }

    LOGD("Encrypted data size = %d",
         static_cast<int>(cipherData.size()));

    // 9. 解密并验证Tag
    jbyteArray result = (jbyteArray) env->CallObjectMethod(
            cipher,
            doFinal,
            inputArray
    );

    if (checkException(env)) {
        LOGE("AES-GCM authentication failed");
        return false;
    }

    if (!result) {
        LOGE("Decrypt result is null");
        return false;
    }

    // 10. 获取明文
    jsize resultSize = env->GetArrayLength(result);

    decrypted.resize(static_cast<size_t>(resultSize));

    env->GetByteArrayRegion(
            result,
            0,
            resultSize,
            reinterpret_cast<jbyte *>(decrypted.data())
    );

    if (checkException(env)) {
        LOGE("Read decrypt result failed");
        return false;
    }

    LOGD("AES-GCM decrypt success");
    LOGD("Decrypted size = %d", resultSize);

    // 11. 释放JNI引用
    env->DeleteLocalRef(result);
    env->DeleteLocalRef(inputArray);
    env->DeleteLocalRef(cipher);
    env->DeleteLocalRef(transformation);
    env->DeleteLocalRef(cipherClass);
    env->DeleteLocalRef(gcmSpec);
    env->DeleteLocalRef(gcmClass);
    env->DeleteLocalRef(secretKey);
    env->DeleteLocalRef(aesName);
    env->DeleteLocalRef(keyArray);
    env->DeleteLocalRef(keyClass);
    env->DeleteLocalRef(nonceArray);

    return true;
}

// =====================================================
// 获取应用目录
// Context -> getExternalFilesDir(null)
// =====================================================

static std::string getPrivateDir(
        JNIEnv *env,
        jobject context) {

    if (!context) {
        LOGE("Context is null");
        return "";
    }

    jclass contextClass = env->GetObjectClass(context);

    if (!contextClass) return "";

    jmethodID getExternalFilesDir = env->GetMethodID(
            contextClass,
            "getExternalFilesDir",
            "(Ljava/lang/String;)Ljava/io/File;"
    );

    if (!getExternalFilesDir || checkException(env)) {
        env->DeleteLocalRef(contextClass);
        return "";
    }

    jobject fileObject = env->CallObjectMethod(
            context,
            getExternalFilesDir,
            nullptr
    );

    if (checkException(env) || !fileObject) {
        env->DeleteLocalRef(contextClass);
        return "";
    }

    jclass fileClass = env->GetObjectClass(fileObject);

    jmethodID getAbsolutePath = env->GetMethodID(
            fileClass,
            "getAbsolutePath",
            "()Ljava/lang/String;"
    );


    jstring path = (jstring) env->CallObjectMethod(
            fileObject,
            getAbsolutePath
    );

    const char *str = env->GetStringUTFChars(
            path,
            nullptr
    );

    std::string result(str);

    LOGD("Private directory = %s", str);

    env->ReleaseStringUTFChars(path, str);

    env->DeleteLocalRef(path);
    env->DeleteLocalRef(fileClass);
    env->DeleteLocalRef(fileObject);
    env->DeleteLocalRef(contextClass);

    return result;
}

// =====================================================
// JNI 主函数
// 只接收Context
// =====================================================


jboolean des(
        JNIEnv *env,
        jobject thiz,
        jobject context) {

    LOGD("Start game decrypt");

    if (!context) {
        LOGE("Context is null");
        return JNI_FALSE;
    }

    bool success = false;

    std::string tempPath;

    do {

        // 1. 获取AssetManager
        jclass contextClass = env->GetObjectClass(context);

        if (!contextClass) break;

        jmethodID getAssets = env->GetMethodID(
                contextClass,
                "getAssets",
                "()Landroid/content/res/AssetManager;"
        );

        if (!getAssets || checkException(env)) {
            env->DeleteLocalRef(contextClass);
            break;
        }

        jobject assetManager = env->CallObjectMethod(
                context,
                getAssets
        );

        if (checkException(env) || !assetManager) {
            env->DeleteLocalRef(contextClass);
            break;
        }

        AAssetManager *manager = AAssetManager_fromJava(
                env,
                assetManager
        );

        if (!manager) {
            env->DeleteLocalRef(assetManager);
            env->DeleteLocalRef(contextClass);
            break;
        }

        // 2. 打开Assets文件
        AAsset *asset = AAssetManager_open(
                manager,
                ASSET_FILE,
                AASSET_MODE_STREAMING
        );

        env->DeleteLocalRef(assetManager);
        env->DeleteLocalRef(contextClass);

        if (!asset) {
            LOGE("Open assets/game.js failed");
            break;
        }

        off_t length = AAsset_getLength(asset);

        if (length < 28 ||
            length > 100 * 1024 * 1024) {

            LOGE("Invalid encrypted file size");
            AAsset_close(asset);
            break;
        }

        // 3. 读取加密文件
        std::vector<unsigned char> encrypted(
                static_cast<size_t>(length)
        );

        size_t totalRead = 0;

        while (totalRead < encrypted.size()) {

            size_t remain = encrypted.size() - totalRead;

            size_t chunk = remain > 8192 ? 8192 : remain;

            int readSize = AAsset_read(
                    asset,
                    encrypted.data() + totalRead,
                    chunk
            );

            if (readSize <= 0) {
                break;
            }

            totalRead += static_cast<size_t>(readSize);
        }

        AAsset_close(asset);

        if (totalRead != encrypted.size()) {
            LOGE("Read encrypted file failed");
            break;
        }

        LOGD("Encrypted file size = %d",
             static_cast<int>(encrypted.size()));

        // 4. AES-256-GCM解密
        std::vector<unsigned char> decrypted;

        if (!aesDecrypt(env, encrypted, decrypted)) {
            LOGE("AES-GCM decrypt failed");
            break;
        }

        // 5. 获取应用私有目录
        std::string dirPath = getPrivateDir(
                env,
                context
        );

        if (dirPath.empty()) {
            LOGE("Get private directory failed");
            break;
        }

        // 6. 创建game目录
        std::string outputDir = dirPath ;   //为什么创建game目录不起作用,文件管理器看不到// + "/" + OUTPUT_DIR;

        struct stat st;
        //   检查目录是否存在
        if (stat(outputDir.c_str(), &st) == 0) {

            if (S_ISDIR(st.st_mode)) {

                LOGD("Directory already exists: %s",
                     outputDir.c_str());

            } else {

                LOGE("Path exists but is not a directory: %s",
                     outputDir.c_str());

                break;
            }

        } else {

            // 创建目录
            if (mkdir(outputDir.c_str(), 0700) != 0) {

                LOGE("mkdir failed: errno=%d, error=%s",
                     errno, strerror(errno));

                break;
            }

            LOGD("Directory created successfully");
        }

        // 再次验证目录
        if (stat(outputDir.c_str(), &st) != 0 ||
            !S_ISDIR(st.st_mode)) {

            LOGE("Directory verification failed");
            break;
        }

        LOGD("Final output directory = %s",outputDir.c_str());


        // 7. 输出文件路径
        std::string outputPath =outputDir + "/" + OUTPUT_FILE;

        tempPath = outputPath + ".tmp";

        // 8. 写入临时文件
        std::ofstream out(
                tempPath,
                std::ios::binary |
                std::ios::out |
                std::ios::trunc
        );

        if (!out.is_open()) {
            LOGE("Open output file failed");
            break;
        }

        if (!decrypted.empty()) {

            out.write(
                    reinterpret_cast<const char *>(decrypted.data()),
                    static_cast<std::streamsize>(decrypted.size())
            );
        }

        out.flush();

        success = out.good();

        out.close();

        if (!success) {
            LOGE("Write decrypted file failed");
            break;
        }

        // 9. 原子替换目标文件
        if (std::rename(
                tempPath.c_str(),
                outputPath.c_str()
        ) != 0) {

            LOGE("Rename output file failed");
            success = false;
            break;
        }

        LOGD("Decrypt success");
        LOGD("Output file = %s", outputPath.c_str());
        LOGD("Output size = %d",
             static_cast<int>(decrypted.size()));

    } while (false);

    if (!success && !tempPath.empty()) {
        std::remove(tempPath.c_str());
    }

    return success ? JNI_TRUE : JNI_FALSE;
}
