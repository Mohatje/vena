// Build the same V as scripts/vena.svg using the native macOS bitmap context.
// The iconset and this helper stay in out. Only the ICNS enters the bundle.
#import <AppKit/AppKit.h>

static BOOL render(NSString *file, NSInteger pixels) {
    NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
        pixelsWide:pixels pixelsHigh:pixels bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES
        isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:32];
    if (!bitmap) return NO;
    NSGraphicsContext *context = [NSGraphicsContext graphicsContextWithBitmapImageRep:bitmap];
    if (!context) return NO;
    CGContextRef ctx = context.CGContext;
    CGContextTranslateCTM(ctx, pixels * 0.075, pixels * 0.925);
    CGFloat scale = pixels * 0.85 / 24;
    CGContextScaleCTM(ctx, scale, -scale);
    CGPathRef background = CGPathCreateWithRoundedRect(CGRectMake(.5,.5,23,23),4.75,4.75,NULL);
    CGContextAddPath(ctx,background);
    CGPathRelease(background);
    CGContextSetRGBFillColor(ctx,22./255,22./255,24./255,1);
    CGContextFillPath(ctx);
    const CGPoint strokes[]={{3.3,5},{8.2,5},{12,13.5},{15.8,5},{20.7,5},{13.6,20},{10.4,20}};
    CGContextAddLines(ctx,strokes,sizeof(strokes)/sizeof(strokes[0]));
    CGContextClosePath(ctx);
    CGContextSetRGBFillColor(ctx,1,100./255,92./255,1);
    CGContextFillPath(ctx);
    CGContextSetRGBFillColor(ctx,22./255,22./255,24./255,1);
    CGContextFillRect(ctx,CGRectMake(11.5,10,1,11));
    NSData *png = [bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    return [png writeToFile:file atomically:YES];
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc != 2) return 1;
        NSString *folder = [NSString stringWithUTF8String:argv[1]];
        for (NSNumber *n in @[@16,@32,@128,@256,@512]) {
            for (int scale = 1; scale <= 2; scale++) {
                NSString *name = [NSString stringWithFormat:@"icon_%@x%@%@.png",n,n,scale==2?@"@2x":@""];
                if (!render([folder stringByAppendingPathComponent:name],n.integerValue*scale)) return 2;
            }
        }
        return 0;
    }
}
