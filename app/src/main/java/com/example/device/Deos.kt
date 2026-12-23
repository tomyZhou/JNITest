package com.example.device

import android.annotation.SuppressLint
import android.content.Context

object Deos {

    init {
        System.loadLibrary("deos")
    }

    /**
     * 1. 两种加载方式的区别,系统推荐loadLibrary的方式。
     * 对比        	          loadLibrary	    load
     * 加载方式        	      库名称	            绝对路径
     * 是否支持私有目录任意路径	  不直接支持	        支持
     * 常规 JNI 项目	          推荐	            通常不需要
     * 运行时解密后加载	      不直接适用	        可以
     */
    @SuppressLint("UnsafeDynamicallyLoadedCode")
//    fun load(context: Context) {
//        val soFile = File(context.filesDir, "deos.so")
//
//        if (!soFile.exists()) {
//            context.assets.open("deos.enc").use { input ->
//                soFile.outputStream().use { output ->
//                    decrypt(input, output)
//                }
//            }
//        }
//        //系统推荐loadLibrary，load
//        System.load(soFile.absolutePath)
//    }
//    private fun decrypt(input: InputStream, output: OutputStream) {
//        // 在这里实现经过认证的解密逻辑
//        input.copyTo(output)
//    }


    external fun getOps(context: Context): Boolean


}