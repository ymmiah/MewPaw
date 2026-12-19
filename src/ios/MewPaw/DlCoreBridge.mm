#import "DlCoreBridge.h"
#include "../../../core/downloader/mewpaw_dl_core.h"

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
