#import "DlCoreBridge.h"
#include "../../core/downloader/mewpaw_dl_core.h"

using namespace mewpaw::dl;

@implementation DlCoreBridge
+ (NSInteger)validateAppendStatus:(NSInteger)status
                     contentRange:(NSString *)contentRange
                     expectedFrom:(long long)expectedFrom
                       segmentEnd:(long long)segmentEnd {
  return (NSInteger)ValidateAppend((int)status,
      contentRange ? std::string([contentRange UTF8String]) : "",
      expectedFrom, segmentEnd);
}
+ (NSDictionary<NSString *, NSNumber *> *)
    validateAppendExStatus:(NSInteger)status
              contentRange:(NSString *)contentRange
              expectedFrom:(long long)expectedFrom
                segmentEnd:(long long)segmentEnd
                savedTotal:(long long)savedTotal
                 savedEtag:(NSString *)savedEtag
           savedLastModified:(NSString *)savedLastModified
                  respEtag:(NSString *)respEtag
            respLastModified:(NSString *)respLastModified
             contentLength:(long long)contentLength
            contentEncoded:(BOOL)contentEncoded {
  AppendContext c;
  c.status = (int)status;
  c.content_range = contentRange ? [contentRange UTF8String] : "";
  c.expected_from = expectedFrom;
  c.segment_end = segmentEnd;
  c.saved_total = savedTotal;
  c.saved_etag = savedEtag ? [savedEtag UTF8String] : "";
  c.saved_last_modified =
      savedLastModified ? [savedLastModified UTF8String] : "";
  c.resp_etag = respEtag ? [respEtag UTF8String] : "";
  c.resp_last_modified = respLastModified ? [respLastModified UTF8String] : "";
  c.content_length = contentLength;
  c.content_encoded = contentEncoded == YES;
  AppendResult r = ValidateAppendEx(c);
  return @{
    @"verdict" : @((NSInteger)r.verdict),
    @"promised" : @((long long)r.promised),
    @"respTotal" : @((long long)r.resp_total),
    @"permanent" : @(r.permanent ? YES : NO),
  };
}
+ (long long)reconcileManifestDone:(long long)manifestDone
                          diskSize:(long long)diskSize
                     segmentLength:(long long)segmentLength {
  return ReconcileDone(manifestDone, diskSize, segmentLength);
}
+ (NSString *)categoryRouteForName:(NSString *)name {
  return [NSString stringWithUTF8String:
      CategoryRoute(name ? [name UTF8String] : "").c_str()];
}
+ (NSString *)magicFindingForName:(NSString *)name head:(NSData *)head {
  std::string bytes((const char *)[head bytes], [head length]);
  auto v = MagicByteCheck(name ? [name UTF8String] : "", bytes);
  return v.mismatch ? [NSString stringWithUTF8String:v.finding.c_str()] : @"";
}
+ (NSInteger)adaptiveStreamsForTotal:(long long)total rangeOK:(BOOL)rangeOK {
  return AdaptiveStreamCount(total, rangeOK, 0, 0);
}
@end
