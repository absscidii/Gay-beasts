// Gang Beasts mod menu - native side (LGL Android-Mod-Menu compatible layout).
#include <jni.h>
#include <pthread.h>
#include <unistd.h>
#include <string.h>

#include "Includes/Obfuscate.h"
#include "Includes/Utils.h"
#include "gb_core.h"

void *hack_thread(void *) {
    do { sleep(1); } while (!isLibraryLoaded("libil2cpp.so"));
    gb::run();            // blocks forever, does all the work
    return nullptr;
}

extern "C" {

// Feature list. Format: Type_Name[_min_max]. Index in this array == featNum.
JNIEXPORT jobjectArray JNICALL
Java_com_android_support_Menu_GetFeatureList(JNIEnv *env, jclass clazz) {
    const char *features[] = {
        OBFUSCATE("Category_Gang Beasts  (Local / offline only)"),
        OBFUSCATE("Toggle_Enable Mods"),
        OBFUSCATE("Toggle_God Mode"),
        OBFUSCATE("SeekBar_Punch Force %_10_1000"),
        OBFUSCATE("SeekBar_Punch Strength %_10_1000"),
        OBFUSCATE("SeekBar_Grab Strength %_10_1000"),
        OBFUSCATE("SeekBar_Throw Strength %_10_1000"),
        OBFUSCATE("SeekBar_Size %_10_500"),
        OBFUSCATE("SeekBar_Jump Force %_10_1000"),
        OBFUSCATE("SeekBar_Move Speed %_10_500"),
        OBFUSCATE("SeekBar_Gravity %_10_300"),
        OBFUSCATE("Button_Reset Everything"),
    };
    const int count = sizeof(features) / sizeof(features[0]);

    jobjectArray ret = env->NewObjectArray(count, env->FindClass("java/lang/String"), nullptr);
    for (int i = 0; i < count; i++)
        env->SetObjectArrayElement(ret, i, env->NewStringUTF(features[i]));
    return ret;
}

JNIEXPORT void JNICALL
Java_com_android_support_Menu_Changes(JNIEnv *env, jclass clazz, jobject obj,
                                      jint featNum, jstring featName, jint value,
                                      jboolean boolean, jstring str) {
    if (!featName) return;
    const char *name = env->GetStringUTFChars(featName, nullptr);
    gb::onFeature(name, (int) value, (bool) boolean);
    env->ReleaseStringUTFChars(featName, name);
}

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved) {
    static bool started = false;
    if (!started) {
        started = true;
        pthread_t ptid;
        pthread_create(&ptid, nullptr, hack_thread, nullptr);
        pthread_detach(ptid);
    }
    return JNI_VERSION_1_6;
}

} // extern "C"
