// JNI bridge to the shared mewpaw_dl_core (PAW-03). Kotlin owns the
// transport (HttpURLConnection in the foreground service); every
// append/reconcile/safety decision is made by the shared core.
#include <jni.h>
#include "mewpaw_dl_core.h"

using namespace mewpaw::dl;

extern "C" {
// 0=append 1=restart-single 2=reject 3=expired-link
JNIEXPORT jint JNICALL
Java_com_mewlith_mewpaw_DlCore_nativeValidateAppend(
    JNIEnv* env, jobject, jint status, jstring content_range,
    jlong expected_from, jlong segment_end) {
  const char* cr = content_range
      ? env->GetStringUTFChars(content_range, nullptr) : "";
  auto v = ValidateAppend(status, cr ? cr : "", expected_from, segment_end);
  if (content_range && cr) env->ReleaseStringUTFChars(content_range, cr);
  return (jint)v;
}
JNIEXPORT jlong JNICALL
Java_com_mewlith_mewpaw_DlCore_nativeReconcileDone(
    JNIEnv*, jobject, jlong manifest_done, jlong disk_size,
    jlong segment_length) {
  return ReconcileDone(manifest_done, disk_size, segment_length);
}
JNIEXPORT jint JNICALL
Java_com_mewlith_mewpaw_DlCore_nativeAdaptiveStreams(
    JNIEnv*, jobject, jlong total, jboolean range_ok) {
  return AdaptiveStreamCount(total, range_ok, 0, 0);
}
JNIEXPORT jstring JNICALL
Java_com_mewlith_mewpaw_DlCore_nativeCategoryRoute(
    JNIEnv* env, jobject, jstring name) {
  const char* n = env->GetStringUTFChars(name, nullptr);
  std::string out = CategoryRoute(n ? n : "");
  env->ReleaseStringUTFChars(name, n);
  return env->NewStringUTF(out.c_str());
}
JNIEXPORT jstring JNICALL
Java_com_mewlith_mewpaw_DlCore_nativeMagicFinding(
    JNIEnv* env, jobject, jstring name, jbyteArray head) {
  const char* n = env->GetStringUTFChars(name, nullptr);
  jsize len = env->GetArrayLength(head);
  std::string bytes;
  bytes.resize((size_t)len);
  env->GetByteArrayRegion(head, 0, len, (jbyte*)bytes.data());
  auto v = MagicByteCheck(n ? n : "", bytes);
  env->ReleaseStringUTFChars(name, n);
  return env->NewStringUTF(v.mismatch ? v.finding.c_str() : "");
}
}  // extern "C"
