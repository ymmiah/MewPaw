// JNI bridge to the shared mewpaw_dl_core (PAW-03). Kotlin owns the
// transport (HttpURLConnection in the foreground service); every
// append/reconcile/safety decision is made by the shared core.
#include <jni.h>
#include "mewpaw_dl_core.h"

using namespace mewpaw::dl;

namespace {
std::string JStr(JNIEnv* env, jstring s) {
  if (!s) return "";
  const char* c = env->GetStringUTFChars(s, nullptr);
  std::string out = c ? c : "";
  if (c) env->ReleaseStringUTFChars(s, c);
  return out;
}
}  // namespace

extern "C" {
// {verdict, promised, resp_total, permanent}
// verdict: 0=append 1=restart-single 2=reject 3=expired 4=complete
JNIEXPORT jlongArray JNICALL
Java_com_mewlith_mewpaw_DlCore_nativeValidateAppendEx(
    JNIEnv* env, jobject, jint status, jstring content_range,
    jlong expected_from, jlong segment_end, jlong saved_total,
    jstring saved_etag, jstring saved_lm, jstring resp_etag,
    jstring resp_lm, jlong content_length, jboolean content_encoded) {
  AppendContext c;
  c.status = status;
  c.content_range = JStr(env, content_range);
  c.expected_from = expected_from;
  c.segment_end = segment_end;
  c.saved_total = saved_total;
  c.saved_etag = JStr(env, saved_etag);
  c.saved_last_modified = JStr(env, saved_lm);
  c.resp_etag = JStr(env, resp_etag);
  c.resp_last_modified = JStr(env, resp_lm);
  c.content_length = content_length;
  c.content_encoded = content_encoded == JNI_TRUE;
  AppendResult r = ValidateAppendEx(c);
  jlongArray out = env->NewLongArray(4);
  if (!out) return nullptr;
  jlong vals[4] = {(jlong)r.verdict, (jlong)r.promised,
                   (jlong)r.resp_total, r.permanent ? 1 : 0};
  env->SetLongArrayRegion(out, 0, 4, vals);
  return out;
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
