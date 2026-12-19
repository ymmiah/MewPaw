// PAW-03: bridge to the shared mewpaw_dl_core static code so iOS
// makes the same append/reconcile/safety decisions as desktop/Android.
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN
@interface DlCoreBridge : NSObject
/// 0=append 1=restart-single 2=reject 3=expired-link
+ (NSInteger)validateAppendStatus:(NSInteger)status
                     contentRange:(NSString *)contentRange
                     expectedFrom:(long long)expectedFrom
                       segmentEnd:(long long)segmentEnd;
+ (long long)reconcileManifestDone:(long long)manifestDone
                          diskSize:(long long)diskSize
                     segmentLength:(long long)segmentLength;
+ (NSString *)categoryRouteForName:(NSString *)name;
+ (NSString *)magicFindingForName:(NSString *)name head:(NSData *)head;
+ (NSInteger)adaptiveStreamsForTotal:(long long)total rangeOK:(BOOL)rangeOK;
@end
NS_ASSUME_NONNULL_END
