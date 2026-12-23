#include "doa.h"
#include <jni.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <algorithm>
#include <random>
#include <sys/stat.h>
#include <unistd.h>
#include "log.h"



static const char MAGIC[4] = {'C', 'Z', 'P', '1'};

static const size_t BUFFER_SIZE = 64 * 1024;


static const std::string GAME_KEY = "MyGame_Custom_Key_2026";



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


static std::string getAndroidPath(
        JNIEnv* env,
        jobject context,
        const char* methodName) {

    jclass contextClass = env->GetObjectClass(context);

    jmethodID method = env->GetMethodID(
            contextClass,
            methodName,
            "()Ljava/io/File;"
    );

    if (!method) {
        env->DeleteLocalRef(contextClass);
        return "";
    }

    jobject fileObject = env->CallObjectMethod(context, method);

    if (env->ExceptionCheck() || !fileObject) {
        env->ExceptionClear();
        env->DeleteLocalRef(contextClass);
        return "";
    }

    jclass fileClass = env->GetObjectClass(fileObject);

    jmethodID getPath = env->GetMethodID(
            fileClass,
            "getAbsolutePath",
            "()Ljava/lang/String;"
    );

    jstring pathString = (jstring) env->CallObjectMethod(
            fileObject,
            getPath
    );

    std::string result;

    if (pathString && !env->ExceptionCheck()) {
        const char* chars = env->GetStringUTFChars(
                pathString, nullptr
        );

        if (chars) {
            result = chars;
            env->ReleaseStringUTFChars(pathString, chars);
        }
    }

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }

    if (pathString) env->DeleteLocalRef(pathString);
    env->DeleteLocalRef(fileClass);
    env->DeleteLocalRef(fileObject);
    env->DeleteLocalRef(contextClass);

    return result;
}



static bool createDirectory(const std::string& path) {

    if (path.empty()) return false;

    struct stat info{};

    if (stat(path.c_str(), &info) == 0) {
        return S_ISDIR(info.st_mode);
    }

    if (mkdir(path.c_str(), 0700) == 0) {
        return true;
    }

    return errno == EEXIST;
}



static bool generateNonce(uint8_t nonce[8]) {

    try {
        std::random_device rd;

        for (int i = 0; i < 8; i++) {
            nonce[i] = static_cast<uint8_t>(rd());
        }

        return true;

    } catch (...) {
        return false;
    }
}



static uint32_t makeSeed(
        const std::string& key,
        const uint8_t nonce[8]) {

    uint32_t hash = 2166136261u;

    for (unsigned char c : key) {
        hash ^= c;
        hash *= 16777619u;
    }

    for (int i = 0; i < 8; i++) {
        hash ^= nonce[i];
        hash *= 16777619u;
    }

    return hash ? hash : 0x12345678u;
}



static uint32_t nextState(uint32_t& state) {

    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;

    return state;
}

// =====================================================
// 加密 / 解密核心
// =====================================================

static void processData(
        uint8_t* data,
        size_t length,
        uint32_t& state) {

    for (size_t i = 0; i < length; i++) {

        uint32_t value = nextState(state);

        uint8_t keyByte = static_cast<uint8_t>(
                value >> 24
        );

        data[i] ^= keyByte;
    }
}

// =====================================================
// 写入 uint64
// =====================================================

static bool writeU64(
        std::ofstream& out,
        uint64_t value) {

    uint8_t bytes[8];

    for (int i = 0; i < 8; i++) {
        bytes[i] = static_cast<uint8_t>(
                (value >> (i * 8)) & 0xFF
        );
    }

    out.write(
            reinterpret_cast<const char*>(bytes),
            8
    );

    return out.good();
}

// =====================================================
// 读取 uint64
// =====================================================

static bool readU64(
        std::ifstream& in,
        uint64_t& value) {

    uint8_t bytes[8];

    in.read(
            reinterpret_cast<char*>(bytes),
            8
    );

    if (!in.good()) return false;

    value = 0;

    for (int i = 0; i < 8; i++) {
        value |= static_cast<uint64_t>(bytes[i]) << (i * 8);
    }

    return true;
}



static bool jma(
        JNIEnv* env,
        jobject context) {

    if (!context) {
        LOGD("Context is null");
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
        LOGD("Get AssetManager failed");
        return JNI_FALSE;
    }

    AAssetManager* assetManager =
            AAssetManager_fromJava(env, assetManagerObj);

    if (!assetManager) {
        return false;
    }

    // 读取 assets/game.zip
    AAsset* asset = AAssetManager_open(
            assetManager,
            "game.zip",
            AASSET_MODE_STREAMING
    );

    if (!asset) {
        return false;
    }

    off64_t fileSize = AAsset_getLength64(asset);

    if (fileSize < 0) {
        AAsset_close(asset);
        return false;
    }


    //------------------------------------------------//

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

    // 释放 Java 字符串指针
    env->ReleaseStringUTFChars(pathString, filesPath);

// 释放 JNI 局部引用
    env->DeleteLocalRef(pathString);
    env->DeleteLocalRef(fileClass);
    env->DeleteLocalRef(filesDir);
    env->DeleteLocalRef(contextClass);


    std::ofstream out(outputPath, std::ios::binary);

    if (!out.is_open()) {
        AAsset_close(asset);
        return false;
    }

    // 生成 Nonce
    uint8_t nonce[8];

    if (!generateNonce(nonce)) {
        AAsset_close(asset);
        out.close();
        unlink(outputPath.c_str());
        return false;
    }

    // 写入文件头
    out.write(MAGIC, 4);

    out.write(
            reinterpret_cast<const char*>(nonce),
            8
    );

    if (!writeU64(out, static_cast<uint64_t>(fileSize))) {
        AAsset_close(asset);
        out.close();
        unlink(outputPath.c_str());
        return false;
    }

    uint32_t state = makeSeed(GAME_KEY, nonce);

    uint8_t buffer[BUFFER_SIZE];

    uint64_t remaining = static_cast<uint64_t>(fileSize);

    while (remaining > 0) {

        size_t count = static_cast<size_t>(
                std::min<uint64_t>(
                        remaining,
                        BUFFER_SIZE
                )
        );

        int readCount = AAsset_read(
                asset,
                buffer,
                count
        );

        if (readCount != static_cast<int>(count)) {
            AAsset_close(asset);
            out.close();
            unlink(outputPath.c_str());
            return false;
        }

        processData(
                buffer,
                count,
                state
        );

        out.write(
                reinterpret_cast<const char*>(buffer),
                count
        );

        if (!out.good()) {
            AAsset_close(asset);
            out.close();
            unlink(outputPath.c_str());
            return false;
        }

        remaining -= count;
    }

    AAsset_close(asset);

    out.flush();

    bool success = out.good();

    out.close();

    if (!success) {
        unlink(outputPath.c_str());
    }

    return success;
}

// =====================================================
// 解密 game.js
// 输出 getFilesDir()/game/game.zip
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


static bool djm(
        JNIEnv* env,
        jobject context) {

    // 1. 获取 AssetManager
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

    env->DeleteLocalRef(contextClass);

    if (env->ExceptionCheck() || !assetManagerObj) {
        env->ExceptionClear();
        return false;
    }

    AAssetManager* assetManager =
            AAssetManager_fromJava(env, assetManagerObj);

    env->DeleteLocalRef(assetManagerObj);

    if (!assetManager) {
        return false;
    }

    // 2. 打开 assets/game.js
    AAsset* asset = AAssetManager_open(
            assetManager,
            "game.js",
            AASSET_MODE_STREAMING
    );

    if (!asset) {
        return false;
    }

    // 3. 获取加密文件大小
    off64_t encryptedSize = AAsset_getLength64(asset);

    if (encryptedSize < 20) {
        AAsset_close(asset);
        return false;
    }

    // 4. 读取文件头
    uint8_t header[20];

    int readCount = AAsset_read(
            asset,
            header,
            sizeof(header)
    );

    if (readCount != sizeof(header)) {
        AAsset_close(asset);
        return false;
    }

    // 5. 验证 Magic
    if (memcmp(header, MAGIC, 4) != 0) {
        AAsset_close(asset);
        return false;
    }

    // 6. 读取 Nonce
    uint8_t nonce[8];

    memcpy(nonce, header + 4, 8);

    // 7. 读取原始文件长度
    uint64_t fileSize = 0;

    for (int i = 0; i < 8; i++) {
        fileSize |= static_cast<uint64_t>(
                header[12 + i]
        ) << (i * 8);
    }

    // 8. 检查文件长度
    if (static_cast<uint64_t>(encryptedSize - 20) != fileSize) {
        AAsset_close(asset);
        return false;
    }

    // 9. 获取 getFilesDir()
    std::string gameDir = getPrivateDir(env,context);

    if (!createDirectory(gameDir)) {
        AAsset_close(asset);
        return false;
    }

    // 11. 创建解密文件
    std::string outputPath = gameDir + "/game.zip";

    std::ofstream out(outputPath, std::ios::binary);

    if (!out.is_open()) {
        AAsset_close(asset);
        return false;
    }

    // 12. 初始化密钥（与加密方法一致）
    uint32_t state = makeSeed(GAME_KEY, nonce);

    // 13. 分块解密
    uint8_t buffer[BUFFER_SIZE];

    uint64_t remaining = fileSize;

    while (remaining > 0) {

        size_t count = static_cast<size_t>(
                std::min<uint64_t>(
                        remaining,
                        BUFFER_SIZE
                )
        );

        int readBytes = AAsset_read(
                asset,
                buffer,
                count
        );

        if (readBytes != static_cast<int>(count)) {
            out.close();
            AAsset_close(asset);
            unlink(outputPath.c_str());
            return false;
        }

        // XOR 解密
        processData(buffer, count, state);

        out.write(
                reinterpret_cast<const char*>(buffer),
                count
        );

        if (!out.good()) {
            out.close();
            AAsset_close(asset);
            unlink(outputPath.c_str());
            return false;
        }

        remaining -= count;
    }

    // 14. 关闭文件
    out.flush();

    bool success = out.good();

    out.close();
    AAsset_close(asset);


    if (!success) {
        unlink(outputPath.c_str());
        return false;
    }

    LOGD("xxxxxxxxxxxxxxxxxxx  jmcg %s",outputPath.c_str());


    return true;
}




//---------------------djm---------------
jboolean  aa(
        JNIEnv* env,
        jobject thiz,
        jobject context) {

    try {
        return jma(env, context)
               ? JNI_TRUE
               : JNI_FALSE;

    } catch (...) {
        return JNI_FALSE;
    }
}

// =====================================================
// JNI  jjjmmm
// =====================================================

jboolean bb(
        JNIEnv* env,
        jobject thiz,
        jobject context) {

    try {
        return djm(env, context)
               ? JNI_TRUE
               : JNI_FALSE;

    } catch (...) {
        return JNI_FALSE;
    }
}
