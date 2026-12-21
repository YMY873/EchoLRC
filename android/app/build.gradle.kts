plugins {
    id("com.android.application")
}

android {
    namespace = "com.lymemm.echolrc"
    compileSdk = 37
    buildToolsVersion = "36.0.0"

    defaultConfig {
        applicationId = "com.lymemm.echolrc"
        minSdk = 26
        targetSdk = 36
        versionCode = 4
        versionName = "0.4.0"
        ndk {
            abiFilters += listOf("arm64-v8a")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            // 未提供正式签名配置时使用 debug 密钥签名，便于直接侧载安装
            signingConfig = signingConfigs.getByName("debug")
        }
    }

    // 直接使用 CMake 构建好的 JNI 库和预编译 FFmpeg（见 docs/ANDROID_BUILD.md）
    sourceSets {
        getByName("main") {
            jniLibs.srcDirs("src/main/jniLibs")
        }
    }

    packaging {
        jniLibs {
            useLegacyPackaging = true
            pickFirsts += listOf("lib/**/libc++_shared.so")
        }
    }

    androidResources {
        // 音频与模型通过 SAF 选择，应用不申请网络权限
        noCompress += listOf("bin")
    }
}

dependencies {
    implementation("androidx.appcompat:appcompat:1.8.0")
    implementation("com.google.android.material:material:1.14.0")
    implementation("androidx.core:core:1.19.1")
    implementation("androidx.activity:activity:1.12.4")
    implementation("androidx.documentfile:documentfile:1.0.1")
}
