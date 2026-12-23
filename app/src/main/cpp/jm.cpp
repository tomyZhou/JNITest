#include <jni.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>

#include <string>
#include <vector>
#include <fstream>
#include <cstdio>

#define LOG_TAG "NativeCrypto"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

// AES-256 密钥：32字节
// 仅用于演示，正式环境不建议硬编码在SO中
static const unsigned char AES_KEY[32] = {
        0x11, 0x22, 0x33, 0x44,
        0x55, 0x66, 0x77, 0x88,
        0x99, 0xaa, 0xbb, 0xcc,
        0xdd, 0xee, 0xff, 0x10,
        0x21, 0x32, 0x43, 0x54,
        0x65, 0x76, 0x87, 0x98,
        0xa9, 0xba, 0xcb, 0xdc,
        0xed, 0xfe, 0x0f, 0x01
};

// AES CBC IV（16字节）
static const unsigned char AES_IV[16] = {
        0x11, 0x22, 0x33, 0x44,
        0x55, 0x66, 0x77, 0x88,
        0x11, 0x22, 0x33, 0x44,
        0x55, 0x66, 0x77, 0x88
};

// 检查JNI异常
static bool checkException(JNIEnv *env) {
    if (env->ExceptionCheck()) {
        LOGE("JNI exception occurred");
        env->ExceptionDescribe();
        env->ExceptionClear();
        return true;
    }
    return false;
}


// 创建AES-GCM Cipher
static jobject createCipher(
        JNIEnv *env,
        jbyteArray &nonceArray) {

    // 1. 创建 SecretKeySpec
    jclass keyClass = env->FindClass(
            "javax/crypto/spec/SecretKeySpec"
    );

    jmethodID keyConstructor = env->GetMethodID(
            keyClass,
            "<init>",
            "([BLjava/lang/String;)V"
    );

    jbyteArray keyArray = env->NewByteArray(32);

    env->SetByteArrayRegion(
            keyArray,
            0,
            32,
            reinterpret_cast<const jbyte *>(AES_KEY)
    );

    jstring aesName = env->NewStringUTF("AES");

    jobject secretKey = env->NewObject(
            keyClass,
            keyConstructor,
            keyArray,
            aesName
    );

    if (checkException(env) || !secretKey) {
        return nullptr;
    }

    // 2. 使用固定 AES_IV
    nonceArray = env->NewByteArray(12);

    env->SetByteArrayRegion(
            nonceArray,
            0,
            12,
            reinterpret_cast<const jbyte *>(AES_IV)
    );

    // 3. 创建 GCMParameterSpec
    jclass gcmClass = env->FindClass(
            "javax/crypto/spec/GCMParameterSpec"
    );

    jmethodID gcmConstructor = env->GetMethodID(
            gcmClass,
            "<init>",
            "(I[B)V"
    );

    jobject gcmSpec = env->NewObject(
            gcmClass,
            gcmConstructor,
            128,
            nonceArray
    );

    // 4. 创建 Cipher
    jclass cipherClass = env->FindClass(
            "javax/crypto/Cipher"
    );

    jmethodID getInstance = env->GetStaticMethodID(
            cipherClass,
            "getInstance",
            "(Ljava/lang/String;)Ljavax/crypto/Cipher;"
    );

    jstring transformation = env->NewStringUTF(
            "AES/GCM/NoPadding"
    );

    jobject cipher = env->CallStaticObjectMethod(
            cipherClass,
            getInstance,
            transformation
    );

    if (checkException(env) || !cipher) {
        return nullptr;
    }

    // 5. 初始化加密
    jmethodID initMethod = env->GetMethodID(
            cipherClass,
            "init",
            "(ILjava/security/Key;Ljava/security/spec/AlgorithmParameterSpec;)V"
    );

    env->CallVoidMethod(
            cipher,
            initMethod,
            1,  // ENCRYPT_MODE
            secretKey,
            gcmSpec
    );

    if (checkException(env)) {
        return nullptr;
    }

    LOGI("AES-GCM initialized with fixed IV");

    return cipher;
}

// JNI入口
jboolean enc(
        JNIEnv *env,
        jobject thiz,
        jobject context) {

    LOGI("Start encrypt game.zip");

    if (!context) {
        LOGE("Context is null");
        return JNI_FALSE;
    }

    // 1. 获取AssetManager
    jclass contextClass = env->GetObjectClass(context);

    jmethodID getAssets = env->GetMethodID(
            contextClass,
            "getAssets",
            "()Landroid/content/res/AssetManager;"
    );

    jobject assetManagerObj = env->CallObjectMethod(
            context,
            getAssets
    );

    if (checkException(env) || !assetManagerObj) {
        LOGE("Get AssetManager failed");
        return JNI_FALSE;
    }

    AAssetManager *manager =
            AAssetManager_fromJava(env, assetManagerObj);

    if (!manager) {
        LOGE("AAssetManager_fromJava failed");
        return JNI_FALSE;
    }

    // 2. 打开assets/game.zip
    AAsset *asset = AAssetManager_open(
            manager,
            "game.zip",
            AASSET_MODE_STREAMING
    );

    if (!asset) {
        LOGE("Cannot open assets/game.zip");
        return JNI_FALSE;
    }

    LOGD("33333333333333333333");

    // 3. 获取filesDir 内部私有目录  /data/data/com.example.app/files
//    jmethodID getFilesDir = env->GetMethodID(
//            contextClass,
//            "getFilesDir",
//            "()Ljava/io/File;"
//    );

//	/storage/emulated/0/Android/data/com.example.app/files  外部存储专属区‌，私有，卸载即删，空间较大	较大的非敏感文件（如下载的图片、日志），卸载时也会删除
    jmethodID getExternalFilesDir = env->GetMethodID(
            contextClass,
            "getExternalFilesDir",
            "(Ljava/lang/String;)Ljava/io/File;"
    );


    jobject filesDir = env->CallObjectMethod(
            context,
            getExternalFilesDir,  //getFilesDir,
            nullptr
    );

    LOGD("ssssssssssssss");

    if (checkException(env) || !filesDir) {
        AAsset_close(asset);
        return JNI_FALSE;
    }

    jclass fileClass = env->GetObjectClass(filesDir);

    jmethodID getAbsolutePath = env->GetMethodID(
            fileClass,
            "getAbsolutePath",
            "()Ljava/lang/String;"
    );

    jstring pathString = (jstring) env->CallObjectMethod(
            filesDir,
            getAbsolutePath
    );

    if (checkException(env) || !pathString) {
        AAsset_close(asset);
        return JNI_FALSE;
    }

    const char *filesPath = env->GetStringUTFChars(
            pathString,
            nullptr
    );

    if (!filesPath) {
        AAsset_close(asset);
        return JNI_FALSE;
    }

    std::string outputPath =std::string(filesPath) + "/game.js";

    std::string tempPath = outputPath + ".tmp";

    env->ReleaseStringUTFChars(pathString, filesPath);

    // 4. 创建Cipher
    jbyteArray nonceArray = nullptr;

    jobject cipher = createCipher(
            env,
            nonceArray
    );

    if (!cipher) {
        LOGE("Create Cipher failed");
        AAsset_close(asset);
        return JNI_FALSE;
    }

    // 5. 创建临时输出文件
    std::ofstream output(
            tempPath,
            std::ios::binary | std::ios::out | std::ios::trunc
    );

    if (!output.is_open()) {
        LOGE("Open output file failed");
        AAsset_close(asset);
        return JNI_FALSE;
    }

    // 6. 写入Nonce（12字节）
    jbyte nonce[12];

    env->GetByteArrayRegion(
            nonceArray,
            0,
            12,
            nonce
    );

    if (checkException(env)) {
        output.close();
        AAsset_close(asset);
        std::remove(tempPath.c_str());
        return JNI_FALSE;
    }

    output.write(
            reinterpret_cast<const char *>(nonce),
            12
    );

    // 7. 获取Cipher.update
    jclass cipherClass = env->GetObjectClass(cipher);

    jmethodID updateMethod = env->GetMethodID(
            cipherClass,
            "update",
            "([BII)[B"
    );

    jmethodID doFinalMethod = env->GetMethodID(
            cipherClass,
            "doFinal",
            "()[B"
    );

    if (!updateMethod || !doFinalMethod) {
        output.close();
        AAsset_close(asset);
        std::remove(tempPath.c_str());
        return JNI_FALSE;
    }

    // 8. 分块读取并加密
    const int BUFFER_SIZE = 8192;

    std::vector<unsigned char> buffer(BUFFER_SIZE);

    bool success = true;

    while (true) {

        int readSize = AAsset_read(
                asset,
                buffer.data(),
                BUFFER_SIZE
        );

        if (readSize < 0) {
            LOGE("Read asset failed");
            success = false;
            break;
        }

        if (readSize == 0) {
            break;
        }

        jbyteArray inputArray = env->NewByteArray(readSize);

        env->SetByteArrayRegion(
                inputArray,
                0,
                readSize,
                reinterpret_cast<const jbyte *>(buffer.data())
        );

        if (checkException(env)) {
            success = false;
            break;
        }

        // Cipher.update()
        jbyteArray encryptedArray =
                (jbyteArray) env->CallObjectMethod(
                        cipher,
                        updateMethod,
                        inputArray,
                        0,
                        readSize
                );

        env->DeleteLocalRef(inputArray);

        if (checkException(env)) {
            success = false;
            break;
        }

        if (encryptedArray) {

            jsize encryptedLength =
                    env->GetArrayLength(encryptedArray);

            std::vector<jbyte> encryptedData(encryptedLength);

            env->GetByteArrayRegion(
                    encryptedArray,
                    0,
                    encryptedLength,
                    encryptedData.data()
            );

            if (checkException(env)) {
                env->DeleteLocalRef(encryptedArray);
                success = false;
                break;
            }

            output.write(
                    reinterpret_cast<const char *>(
                            encryptedData.data()
                    ),
                    encryptedLength
            );

            env->DeleteLocalRef(encryptedArray);
        }

        if (!output.good()) {
            success = false;
            break;
        }
    }

    AAsset_close(asset);

    // 9. Cipher.doFinal()
    if (success) {

        jbyteArray finalArray =
                (jbyteArray) env->CallObjectMethod(
                        cipher,
                        doFinalMethod
                );

        if (checkException(env) || !finalArray) {
            success = false;
        } else {

            jsize finalLength = env->GetArrayLength(
                    finalArray
            );

            std::vector<jbyte> finalData(finalLength);

            env->GetByteArrayRegion(
                    finalArray,
                    0,
                    finalLength,
                    finalData.data()
            );

            if (checkException(env)) {
                success = false;
            } else {

                output.write(
                        reinterpret_cast<const char *>(
                                finalData.data()
                        ),
                        finalLength
                );
            }

            env->DeleteLocalRef(finalArray);
        }
    }

    output.flush();

    if (!output.good()) {
        success = false;
    }

    output.close();

    // 10. 成功后重命名临时文件
    if (success) {

        if (std::rename(
                tempPath.c_str(),
                outputPath.c_str()
        ) != 0) {

            LOGE("Rename output file failed");
            success = false;
        }
    }

    if (!success) {
        std::remove(tempPath.c_str());
        LOGE("Game encryption failed");
    } else {
        LOGI("Game encryption success: %s", outputPath.c_str());
    }

    env->DeleteLocalRef(cipherClass);
    env->DeleteLocalRef(cipher);
    env->DeleteLocalRef(nonceArray);
    env->DeleteLocalRef(pathString);
    env->DeleteLocalRef(fileClass);
    env->DeleteLocalRef(filesDir);
    env->DeleteLocalRef(assetManagerObj);
    env->DeleteLocalRef(contextClass);

    return success ? JNI_TRUE : JNI_FALSE;
}