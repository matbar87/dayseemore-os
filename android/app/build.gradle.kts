import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

// Klucz wydań jest poza repozytorium: ścieżka i hasła w zmiennych środowiska.
val keyFile: String? = System.getenv("DAYSEEMORE_KEYSTORE")

android {
    namespace = "io.github.matbar87.dayseemore"
    compileSdk = 36

    defaultConfig {
        applicationId = "io.github.matbar87.dayseemore"
        minSdk = 26
        targetSdk = 36
        versionCode = 1
        versionName = "0.1.0"
    }

    // basic: instaluje się prosto z pliku. full: dodatkowo powiadomienia z telefonu (przez adb albo Google Play).
    flavorDimensions += "variant"
    productFlavors {
        create("basic") { dimension = "variant"; isDefault = true }
        create("full") { dimension = "variant" }
    }

    signingConfigs {
        if (keyFile != null) create("release") {
            storeFile = file(keyFile)
            storePassword = System.getenv("DAYSEEMORE_KEYSTORE_PASSWORD")
            keyAlias = System.getenv("DAYSEEMORE_KEY_ALIAS") ?: "dayseemore"
            keyPassword = System.getenv("DAYSEEMORE_KEY_PASSWORD") ?: storePassword
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"))
            signingConfig = signingConfigs.findByName("release")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    packaging { resources.excludes += setOf("META-INF/**", "kotlin/**", "DebugProbesKt.bin") }
    dependenciesInfo { includeInApk = false; includeInBundle = false }
    lint { warningsAsErrors = false; abortOnError = true }
}

kotlin { compilerOptions { jvmTarget = JvmTarget.JVM_17 } }

dependencies {
    testImplementation("junit:junit:4.13.2")
    testImplementation("org.json:json:20240303")
}
