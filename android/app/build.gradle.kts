import java.io.File
import java.io.FileInputStream
import java.util.Properties
import org.gradle.api.GradleException

plugins {
    id("com.android.application")
    // The Flutter Gradle Plugin must be applied after the Android and Kotlin Gradle plugins.
    id("dev.flutter.flutter-gradle-plugin")
}

val keystoreProperties = Properties()
val keystorePropertiesFile = rootProject.file("key.properties")
val isReleaseBuildRequested = gradle.startParameter.taskNames.any {
    it.contains("release", ignoreCase = true)
}

if (keystorePropertiesFile.exists()) {
    FileInputStream(keystorePropertiesFile).use { keystoreProperties.load(it) }
} else if (isReleaseBuildRequested) {
    throw GradleException(
        "Missing release signing configuration: expected android/key.properties. " +
            "Create android/key.properties with storePassword, keyPassword, keyAlias, and storeFile."
    )
}

android {
    namespace = "com.lumafix.lumafix"
    compileSdk = flutter.compileSdkVersion
    ndkVersion = flutter.ndkVersion

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    defaultConfig {
        // TODO: Specify your own unique Application ID (https://developer.android.com/studio/build/application-id.html).
        applicationId = "com.lumafix.lumafix"
        // You can update the following values to match your application needs.
        // For more information, see: https://flutter.dev/to/review-gradle-config.
        minSdk = flutter.minSdkVersion
        targetSdk = flutter.targetSdkVersion
        versionCode = flutter.versionCode
        versionName = flutter.versionName

        ndk {
            abiFilters.addAll(listOf("arm64-v8a", "armeabi-v7a", "x86_64"))
        }
    }

    externalNativeBuild {
        cmake {
            path = file("../../native/lumafix_core/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    signingConfigs {
        create("release") {
            if (keystorePropertiesFile.exists()) {
                val storeFilePath = keystoreProperties.getProperty("storeFile")?.trim().orEmpty()
                val storePasswordValue = keystoreProperties.getProperty("storePassword")?.trim().orEmpty()
                val keyAliasValue = keystoreProperties.getProperty("keyAlias")?.trim().orEmpty()
                val keyPasswordValue = keystoreProperties.getProperty("keyPassword")?.trim().orEmpty()

                if (isReleaseBuildRequested) {
                    val missingKeys = buildList {
                        if (storeFilePath.isEmpty()) add("storeFile")
                        if (storePasswordValue.isEmpty()) add("storePassword")
                        if (keyAliasValue.isEmpty()) add("keyAlias")
                        if (keyPasswordValue.isEmpty()) add("keyPassword")
                    }
                    if (missingKeys.isNotEmpty()) {
                        throw GradleException(
                            "Incomplete release signing configuration in android/key.properties: " +
                                "missing ${missingKeys.joinToString(", ")}."
                        )
                    }
                }

                if (storeFilePath.isNotEmpty()) {
                    val userHome = System.getProperty("user.home")
                    val resolvedStoreFile = when {
                        storeFilePath.startsWith("~/") -> File(userHome, storeFilePath.removePrefix("~/"))
                        storeFilePath.startsWith("\$HOME/") -> File(userHome, storeFilePath.removePrefix("\$HOME/"))
                        else -> file(storeFilePath)
                    }
                    if (isReleaseBuildRequested && !resolvedStoreFile.exists()) {
                        throw GradleException(
                            "Release keystore file not found at the path configured in android/key.properties."
                        )
                    }
                    storeFile = resolvedStoreFile
                }
                if (storePasswordValue.isNotEmpty()) {
                    storePassword = storePasswordValue
                }
                if (keyAliasValue.isNotEmpty()) {
                    keyAlias = keyAliasValue
                }
                if (keyPasswordValue.isNotEmpty()) {
                    keyPassword = keyPasswordValue
                }
            }
        }
    }

    buildTypes {
        release {
            signingConfig = signingConfigs.getByName("release")
        }
    }
}

kotlin {
    compilerOptions {
        jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17
    }
}

flutter {
    source = "../.."
}
