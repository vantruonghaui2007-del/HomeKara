#include "ToneEngine.h"
#include <jni.h>
#include <exception>
#include <memory>

using homekara::ToneEngine;
namespace {
ToneEngine* engine(jlong handle) {
    if (!handle) throw std::logic_error("Tone engine is closed");
    return reinterpret_cast<ToneEngine*>(static_cast<intptr_t>(handle));
}
void fail(JNIEnv* env, const std::exception& e) {
    env->ThrowNew(env->FindClass("java/lang/IllegalStateException"), e.what());
}
uint8_t* buffer(JNIEnv* env, jobject value, jint offset, jint size) {
    const auto capacity = env->GetDirectBufferCapacity(value);
    auto* data = static_cast<uint8_t*>(env->GetDirectBufferAddress(value));
    if (!data || offset < 0 || size < 0 || static_cast<jlong>(offset) + size > capacity) {
        throw std::invalid_argument("Invalid direct PCM buffer");
    }
    return data + offset;
}
}

extern "C" JNIEXPORT jlong JNICALL
Java_vn_homekara_box_player_NativeSoundTouch_create(JNIEnv* env, jobject, jint rate, jint channels, jint tone) {
    try { return static_cast<jlong>(reinterpret_cast<intptr_t>(new ToneEngine(rate, channels, tone))); }
    catch (const std::exception& e) { fail(env, e); return 0; }
}
extern "C" JNIEXPORT void JNICALL
Java_vn_homekara_box_player_NativeSoundTouch_destroy(JNIEnv*, jobject, jlong handle) {
    delete reinterpret_cast<ToneEngine*>(static_cast<intptr_t>(handle));
}
extern "C" JNIEXPORT void JNICALL
Java_vn_homekara_box_player_NativeSoundTouch_setTone(JNIEnv* env, jobject, jlong handle, jint tone) {
    try { engine(handle)->setTone(tone); } catch (const std::exception& e) { fail(env, e); }
}
extern "C" JNIEXPORT void JNICALL
Java_vn_homekara_box_player_NativeSoundTouch_put(JNIEnv* env, jobject, jlong handle, jobject input, jint offset, jint size) {
    try { engine(handle)->put(buffer(env, input, offset, size), size); }
    catch (const std::exception& e) { fail(env, e); }
}
extern "C" JNIEXPORT jint JNICALL
Java_vn_homekara_box_player_NativeSoundTouch_available(JNIEnv* env, jobject, jlong handle) {
    try { return static_cast<jint>(engine(handle)->available()); }
    catch (const std::exception& e) { fail(env, e); return 0; }
}
extern "C" JNIEXPORT jint JNICALL
Java_vn_homekara_box_player_NativeSoundTouch_receive(JNIEnv* env, jobject, jlong handle, jobject output, jint frames, jint channels) {
    try {
        if (frames < 0 || frames > 32768 || channels < 1 || channels > 2) {
            throw std::invalid_argument("Invalid output size");
        }
        return static_cast<jint>(engine(handle)->receive(
            reinterpret_cast<int16_t*>(buffer(env, output, 0, frames * channels * 2)), frames));
    } catch (const std::exception& e) { fail(env, e); return 0; }
}
extern "C" JNIEXPORT void JNICALL
Java_vn_homekara_box_player_NativeSoundTouch_finish(JNIEnv* env, jobject, jlong handle) {
    try { engine(handle)->finish(); } catch (const std::exception& e) { fail(env, e); }
}

