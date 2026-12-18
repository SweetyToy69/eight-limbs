plugins {
    id("com.android.application")
}

android {
    namespace = "com.eightlimbs.muaythai"
    compileSdk = 37

    defaultConfig {
        applicationId = "com.eightlimbs.muaythai"
        minSdk = 26
        targetSdk = 37
        versionCode = 14
        versionName = "1.4"
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            // Signed with the debug key so the release APK installs directly.
            // Replace with your own keystore before uploading to Google Play.
            signingConfig = signingConfigs.getByName("debug")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}
