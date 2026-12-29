#import <AppKit/AppKit.h>
#import <AVFoundation/AVFoundation.h>
#import <ImageIO/ImageIO.h>
#include <sys/mount.h>
#include "posix.h"
#include <math.h>

extern uint64_t blood_ui_post_event(uint64_t,uint64_t,uint64_t,int64_t,int64_t);
static NSData *incoming,*loaded;
static BOOL moving;
static NSInteger cutSequence=-1;
static __weak NSWindow *owner;
static uint64_t handle;
static id monitor;
static NSEvent *lastDown;
static CGFloat uiZoom=1;
static uint32_t menuState;
static uint64_t lights;
#include "menu_mac.h"

// NSWindow's buttons live outside the content view. Measure their actual
// frames instead of assuming a particular OS version or display scale.
static void measureButtons(void) {
    NSView *view=owner.contentView;
    if (!view || (owner.styleMask&NSWindowStyleMaskFullScreen)) return;
    CGFloat right=0,bottom=0;
    for (NSWindowButton i=NSWindowCloseButton;i<=NSWindowZoomButton;++i) {
        NSButton *button=[owner standardWindowButton:i];
        if (!button || button.window!=owner || button.isHiddenOrHasHiddenAncestor) return;
        NSRect rect=[view convertRect:button.bounds fromView:button];
        right=MAX(right,NSMaxX(rect));
        bottom=MAX(bottom,view.isFlipped?NSMaxY(rect):NSHeight(view.bounds)-NSMinY(rect));
    }
    if (right>0 && bottom>0 && bottom<96)
        lights=((uint64_t)ceil(right+9)<<32)|(uint32_t)ceil(bottom+5);
}
uint64_t harepath_mac_bar(uint32_t state,uint32_t zoom) {
    menuState=state;
    uiZoom=zoom?zoom/100.0:1;
    if (!lights) measureButtons();
    return lights?lights:((uint64_t)80<<32)|28;
}

static NSURL *diskSettingsURL(void) {
    return [NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_AllFiles"];
}
uint32_t harepath_disk_settings(void) {
    // macOS owns both the choice and its authentication. Never probe a
    // protected file, claim authorization or try to change a TCC grant.
    @autoreleasepool {
        return [NSWorkspace.sharedWorkspace openURL:diskSettingsURL()]?0:ENOTSUP;
    }
}

static NSURL *url_for(const uint8_t *s,size_t n) {
    if (!n || *s!='/' || memchr(s,0,n)) return nil;
    NSString *path=[[NSString alloc] initWithBytes:s length:n encoding:NSUTF8StringEncoding];
    return path?[NSURL fileURLWithPath:path]:nil;
}

// Apple provides the video frame decoder. Bound the returned CGImage and
// apply the display transform so portrait camera recordings remain upright.
void harepath_close_media(void) {}
uint32_t harepath_poster(const uint8_t *s,size_t n,uint32_t edge,uint32_t still,uint8_t *out,size_t cap,HarepathFileInfo *meta) {
    if (!out || !meta || !edge || edge>768 || cap<edge*edge*4) return 0;
    @autoreleasepool {
        NSURL *url=url_for(s,n);
        if (!url) return 0;
        struct stat st;
        struct statfs fs;
        const char *path=url.fileSystemRepresentation;
        if (!path || lstat(path,&st) || !S_ISREG(st.st_mode) || statfs(path,&fs) ||
            !(fs.f_flags&MNT_LOCAL)) return 0;
        CGImageRef frame=NULL;
        if (still) {
            CGImageSourceRef source=CGImageSourceCreateWithURL((__bridge CFURLRef)url,NULL);
            if (!source) return 0;
            NSDictionary *params=@{(__bridge NSString *)kCGImageSourceThumbnailMaxPixelSize:@(edge),
                (__bridge NSString *)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
                (__bridge NSString *)kCGImageSourceCreateThumbnailWithTransform:@YES};
            frame=CGImageSourceCreateThumbnailAtIndex(source,0,(__bridge CFDictionaryRef)params);
            CFRelease(source);
        } else {
            NSDictionary *options=@{AVURLAssetReferenceRestrictionsKey:@(AVAssetReferenceRestrictionForbidAll),
                                    AVURLAssetPreferPreciseDurationAndTimingKey:@NO};
            AVURLAsset *asset=[[AVURLAsset alloc] initWithURL:url options:options];
            AVAssetImageGenerator *generator=[[AVAssetImageGenerator alloc] initWithAsset:asset];
            generator.maximumSize=CGSizeMake(edge,edge);
            generator.appliesPreferredTrackTransform=YES;
            // Decoding runs on a worker. Keep the image on its originating thread.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
            frame=[generator copyCGImageAtTime:kCMTimeZero actualTime:NULL error:NULL];
#pragma clang diagnostic pop
        }
        if (!frame) return 0;
        size_t w=CGImageGetWidth(frame),h=CGImageGetHeight(frame);
        uint32_t ok=0;
        if (w && h && w<=edge && h<=edge) {
            CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            CGContextRef dc=space?CGBitmapContextCreate(out,w,h,8,w*4,space,
               kCGBitmapByteOrder32Big|kCGImageAlphaPremultipliedLast):NULL;
            if (dc) {
                CGContextDrawImage(dc,CGRectMake(0,0,w,h),frame);
                CGContextRelease(dc);
                meta->bytes=w;meta->stamp=h;ok=1;
            }
            if (space) CGColorSpaceRelease(space);
        }
        CGImageRelease(frame);
        return ok;
    }
}

static NSArray<NSURL *> *urls(const uint8_t *s,size_t n) {
    NSMutableArray *result=[NSMutableArray array];
    size_t start=0;
    for (size_t i=0;i<=n;++i) {
        if (i<n && s[i]) continue;
        NSURL *url=url_for(s+start,i-start);
        if (!url) return nil;
        [result addObject:url];start=i+1;
    }
    return result;
}
static NSData *payload(NSPasteboard *pasteboard) {
    NSArray *items=[pasteboard readObjectsForClasses:@[[NSURL class]]
        options:[NSDictionary dictionaryWithObject:@YES forKey:NSPasteboardURLReadingFileURLsOnlyKey]];
    NSMutableData *data=[NSMutableData data];
    for (NSURL *url in items) {
        NSData *bytes=[url.path dataUsingEncoding:NSUTF8StringEncoding];
        if (!bytes.length) continue;
        if (data.length) [data appendBytes:"" length:1];
        [data appendData:bytes];
        if (data.length>(64u<<20)) return nil;
    }
    return data;
}
uint32_t harepath_dark(void) {
    @autoreleasepool {
        NSAppearance *appearance=NSApp.effectiveAppearance?:NSAppearance.currentDrawingAppearance;
        NSAppearanceName name=[appearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]];
        return [name isEqualToString:NSAppearanceNameDarkAqua];
    }
}
uint32_t harepath_terminal(const uint8_t *s,size_t n) {
    @autoreleasepool {
        NSURL *url=url_for(s,n);
        BOOL folder=NO;
        if (!url) return EINVAL;
        if (![[NSFileManager defaultManager] fileExistsAtPath:url.path isDirectory:&folder]) return ENOENT;
        if (!folder) return ENOTDIR;
        NSWorkspace *workspace=NSWorkspace.sharedWorkspace;
        NSURL *app=[workspace URLForApplicationWithBundleIdentifier:@"com.apple.Terminal"];
        if (!app) return ENOENT;
        [workspace openURLs:@[url] withApplicationAtURL:app
            configuration:[NSWorkspaceOpenConfiguration configuration] completionHandler:nil];
        return 0;
    }
}
uint32_t harepath_launch(const uint8_t *s,size_t n) {
    @autoreleasepool {
        NSURL *url=url_for(s,n);
        return url && [[NSWorkspace sharedWorkspace] openURL:url]?0:EIO;
    }
}
uint64_t harepath_trash(const uint8_t *s,size_t n,uint8_t *out,size_t cap,HarepathFileInfo *meta) {
    @autoreleasepool {
        NSURL *url=url_for(s,n),*recycled=nil;
        NSError *error=nil;
        if (!url || n<2 || ![[NSFileManager defaultManager] trashItemAtURL:url resultingItemURL:&recycled error:&error]) {
            meta->error=[error.domain isEqualToString:NSPOSIXErrorDomain]?(uint32_t)error.code:EACCES;
            return 0;
        }
        return emit_string(recycled.path.UTF8String,out,cap);
    }
}
uint32_t harepath_restore(const uint8_t *s,size_t n,const uint8_t *token,size_t size) {
    char *to=posix_path(s,n),*from=posix_path(token,size);
    uint32_t result=from&&to?rename_exclusive(from,to):EINVAL;
    free(from);free(to);return result;
}
uint64_t harepath_clip_set(const uint8_t *s,size_t n,uint32_t cut) {
    @autoreleasepool {
        NSArray *items=urls(s,n);
        if (!items.count) return 0;
        NSPasteboard *p=[NSPasteboard generalPasteboard];
        [p clearContents];
        if (![p writeObjects:items]) return 0;
        cutSequence=cut?p.changeCount:-1;
        return p.changeCount;
    }
}
uint64_t harepath_payload(uint32_t dropped,HarepathFileInfo *meta) {
    @autoreleasepool {
        NSPasteboard *p=[NSPasteboard generalPasteboard];
        loaded=dropped?incoming:payload(p);
        if (dropped) {meta->flags=moving;incoming=nil;}
        else {meta->flags=p.changeCount==cutSequence;meta->stamp=p.changeCount;}
        return loaded.length;
    }
}
uint64_t harepath_take(uint32_t dropped,uint8_t *out,size_t cap) {
    (void)dropped;
    size_t used=loaded.length;
    if (used>cap) used=0;
    if (used) memcpy(out,loaded.bytes,used);
    loaded=nil;return used;
}
void harepath_clip_finish(uint64_t seq) {
    NSPasteboard *p=[NSPasteboard generalPasteboard];
    if (seq && p.changeCount==(NSInteger)seq && p.changeCount==cutSequence) [p clearContents];
    cutSequence=-1;
}
static void emit(int kind,NSPoint windowPoint,BOOL move) {
    NSView *view=owner.contentView;
    NSPoint pt=[view convertPoint:windowPoint fromView:nil];
    if (!view.isFlipped) pt.y=view.bounds.size.height-pt.y;
    blood_ui_post_event(handle,kind,move,llround(pt.x*16/uiZoom),llround(pt.y*16/uiZoom));
}
@interface HarepathDrops : NSView <NSDraggingSource,NSDraggingDestination>
@end
@implementation HarepathDrops
- (void)layout {
    [super layout];
    measureButtons();
}
- (NSView*)hitTest:(NSPoint)pt { (void)pt;return nil; }
- (NSDragOperation)draggingSession:(NSDraggingSession*)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    (void)session;(void)context;return NSDragOperationCopy|NSDragOperationMove;
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {return [self draggingUpdated:sender];}
- (NSDragOperation)draggingUpdated:(id<NSDraggingInfo>)sender {
    if (!(sender.draggingSourceOperationMask&NSDragOperationCopy)) return NSDragOperationNone;
    BOOL move=([NSEvent modifierFlags]&NSEventModifierFlagShift) && (sender.draggingSourceOperationMask&NSDragOperationMove);
    emit(207,sender.draggingLocation,move);
    return move?NSDragOperationMove:NSDragOperationCopy;
}
- (void)draggingExited:(id<NSDraggingInfo>)sender { (void)sender;emit(208,NSZeroPoint,NO); }
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    incoming=payload(sender.draggingPasteboard);
    moving=([NSEvent modifierFlags]&NSEventModifierFlagShift) && (sender.draggingSourceOperationMask&NSDragOperationMove);
    if (incoming.length) emit(206,sender.draggingLocation,moving);
    emit(208,NSZeroPoint,NO);
    return incoming.length>0;
}
@end
static HarepathDrops *drops;
static NSEvent *handlePointer(NSEvent *e) {
    if (e.window!=owner) return e;
    if (e.type==NSEventTypeSwipe && e.deltaX!=0 && fabs(e.deltaX)>fabs(e.deltaY)) {
        emit(e.deltaX>0?204:205,e.locationInWindow,NO);
        return nil;
    }
    if (e.type==NSEventTypeRightMouseDown ||
            (e.type==NSEventTypeLeftMouseDown && (e.modifierFlags&NSEventModifierFlagControl))) {
        NSPoint pt=[owner.contentView convertPoint:e.locationInWindow fromView:nil];
        if (!owner.contentView.isFlipped) pt.y=NSHeight(owner.contentView.bounds)-pt.y;
        if (pt.x<(lights>>32) && pt.y<(uint32_t)lights) return e;
        emit(202,e.locationInWindow,NO);
        return nil;
    }
    if (e.type==NSEventTypeLeftMouseDown || e.type==NSEventTypeLeftMouseDragged) {lastDown=e;return e;}
    if (e.type==NSEventTypeOtherMouseUp && e.buttonNumber>=2 && e.buttonNumber<=4)
        emit(e.buttonNumber==2?203:e.buttonNumber==3?204:205,e.locationInWindow,NO);
    return e;
}
uint32_t harepath_attach(uint64_t host) {
    @autoreleasepool {
        handle=host;
        for (NSWindow *w in NSApp.windows) if ([w.title isEqualToString:@"Harepath"]) {owner=w;break;}
        if (!owner) owner=NSApp.keyWindow?:NSApp.mainWindow;
        NSView *view=owner.contentView;
        if (!view) return ENODEV;
        measureButtons();
        installMenus();
        drops=[[HarepathDrops alloc] initWithFrame:view.bounds];
        drops.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
        [drops registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
        [view addSubview:drops];
        NSEventMask mask=NSEventMaskRightMouseDown|NSEventMaskOtherMouseUp|NSEventMaskLeftMouseDown|NSEventMaskLeftMouseDragged|NSEventMaskSwipe;
        monitor=[NSEvent addLocalMonitorForEventsMatchingMask:mask handler:^NSEvent*(NSEvent *e) {
            return handlePointer(e);
        }];
        return 0;
    }
}
void harepath_detach(void) {
    if (monitor) [NSEvent removeMonitor:monitor];
    monitor=nil;lastDown=nil;
    [drops unregisterDraggedTypes];[drops removeFromSuperview];drops=nil;
    incoming=nil;loaded=nil;handle=0;owner=nil;lights=0;uiZoom=1;menuState=0;
}
uint32_t harepath_drag(const uint8_t *s,size_t n) {
    @autoreleasepool {
        if (!lastDown || !drops || !([NSEvent pressedMouseButtons]&1)) return ECANCELED;
        NSMutableArray *items=[NSMutableArray array];
        NSPoint pt=[drops convertPoint:lastDown.locationInWindow fromView:nil];
        for (NSURL *url in urls(s,n)) {
            NSDraggingItem *item=[[NSDraggingItem alloc] initWithPasteboardWriter:url];
            NSImage *icon=[[NSWorkspace sharedWorkspace] iconForFile:url.path];
            [item setDraggingFrame:NSMakeRect(pt.x-8,pt.y-8,24,24) contents:icon];
            [items addObject:item];
        }
        if (!items.count) return EINVAL;
        [drops beginDraggingSessionWithItems:items event:lastDown source:drops];
        return 0;
    }
}
uint32_t harepath_menu(const uint8_t *s,size_t n) {
    @autoreleasepool {
        NSArray *items=urls(s,n);
        if (!items.count) return EINVAL;
        [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:items];
        return 0;
    }
}
