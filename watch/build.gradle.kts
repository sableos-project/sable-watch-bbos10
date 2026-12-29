plugins {
    id("com.android.application") version "8.7.3"
    id("org.jetbrains.kotlin.android") version "2.0.21"
    id("org.jetbrains.kotlin.plugin.compose") version "2.0.21"
    id("org.jetbrains.kotlinx.kover") version "0.9.11"
}

android {
    namespace = "io.github.aimindseye.sablewatch.wear"
    compileSdk = 35

    defaultConfig {
        applicationId = "io.github.aimindseye.sablewatch.wear"
        minSdk = 30 // Wear OS 3.0+ (Galaxy Watch 4/5/6/7)
        targetSdk = 35
        versionCode = 4
        versionName = "1.0.1"
    }

    buildFeatures {
        compose = true
    }

    // Set by scripts/release-local.sh. Without them the release APK is unsigned.
    val releaseKeystore = providers.environmentVariable("WATCH_KEYSTORE").orNull
    signingConfigs {
        if (releaseKeystore != null) {
            create("release") {
                storeFile = file(releaseKeystore)
                storePassword = providers.environmentVariable("WATCH_STOREPASS").get()
                keyAlias = "sablewatch"
                keyPassword = storePassword
            }
        }
    }

    buildTypes {
        release {
            // Not minified, so it is the same code as the debug build that is tested.
            isMinifyEnabled = false
            signingConfig = signingConfigs.findByName("release")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    kotlinOptions {
        jvmTarget = "17"
    }
}

dependencies {
    implementation("androidx.core:core-ktx:1.15.0")
    implementation("androidx.activity:activity-compose:1.9.3")
    implementation("androidx.lifecycle:lifecycle-service:2.8.7")
    implementation("androidx.lifecycle:lifecycle-runtime-compose:2.8.7")
    implementation("org.jetbrains.kotlinx:kotlinx-coroutines-android:1.9.0")

    // Wear OS Compose
    implementation("androidx.wear.compose:compose-material3:1.0.0-alpha29")
    implementation("androidx.wear.compose:compose-foundation:1.4.0")

    // Wear OS Health Services
    implementation("androidx.health:health-services-client:1.1.0-alpha05")

    // Return type of its calls, which it does not export.
    implementation("com.google.guava:guava:33.3.1-android")

    testImplementation("junit:junit:4.13.2")
    // The real thing: android.jar only has stubs of org.json.
    testImplementation("org.json:json:20240303")
}

tasks.withType<Test>().configureEach {
    // Frames the BlackBerry engine's tests use too, so both ends stay in step.
    val vectors = file("../test/vectors/frames.txt")
    inputs.file(vectors)
    systemProperty("sable.vectors", vectors.path)
}
