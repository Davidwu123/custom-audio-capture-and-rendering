#import <Foundation/Foundation.h>

/// Objective-C bridge exposing the cadl sample engine to Swift.
@interface CadlSampleBridge : NSObject

- (BOOL)startLoopback:(NSString *)dumpDir;
- (void)stopLoopback;
- (BOOL)isLoopbackActive;

- (BOOL)startTone;
- (void)stopTone;
- (BOOL)isToneActive;

- (void)setDumpEnabled:(BOOL)enabled;
- (float)currentLevel;
- (NSString *)status;

@end
