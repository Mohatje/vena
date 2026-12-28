// Linked into a disposable copy by build_probe.py. The main window is the only
// capture target. getCurrentProcessShareableContent never requests desktop
// recording access and never enumerates other applications.
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <stdio.h>

static void checkWindow(BOOL ok,NSString *message) {
    if (!ok) {
        fprintf(stderr,"AppKit test failed: %s\n",message.UTF8String);
        exit(12);
    }
}

static void sendCommand(NSString *key,unsigned short code) {
    NSEvent *event=[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint
        modifierFlags:NSEventModifierFlagCommand timestamp:NSProcessInfo.processInfo.systemUptime
        windowNumber:owner.windowNumber context:nil characters:key charactersIgnoringModifiers:key
        isARepeat:NO keyCode:code];
    [NSApp postEvent:event atStart:NO];
}

static void captureStage(int index);

// Exercise the real native file payload, worker and undo path using only a
// private pasteboard and the project created by macos_window.py.
static void checkTransfer(int step,int retries) {
    NSString *root=NSProcessInfo.processInfo.environment[@"HAREPATH_MAC_PROJECT"];
    NSString *source=[root stringByAppendingPathComponent:@"Originals/Move test.txt"];
    NSString *copy=[root stringByAppendingPathComponent:@"Move test.txt"];
    NSFileManager *fm=NSFileManager.defaultManager;
    BOOL original=[fm fileExistsAtPath:source],pasted=[fm fileExistsAtPath:copy];
    BOOL ready=(menuState&VB_BROWSE) && original==(step!=1) && pasted==(step==1 || step==3);
    if (!ready) {
        checkWindow(retries>0,[NSString stringWithFormat:@"File transfer stalled at step %d (state %u, original %d, pasted %d, title %@)",
                    step,menuState,original,pasted,owner.title]);
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,100*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
            checkTransfer(step,retries-1);
        });
        return;
    }
    if (step==3) {
        fprintf(stderr,"File move, undo and regular paste passed on a private pasteboard.\n");
        [probeBoard releaseGlobally];
        blood_ui_post_event(handle,10,0,0,0);
        return;
    }
    if (step!=1) {
        [probeBoard clearContents];
        checkWindow([probeBoard writeObjects:@[[NSURL fileURLWithPath:source]]],@"Could not set test file");
    }
    NSMenu *edit=nil;
    for (NSMenuItem *item in NSApp.mainMenu.itemArray)
        if ([item.submenu.title isEqualToString:@"Edit"]) edit=item.submenu;
    NSString *action=@[@"Move Copied Items Here",@"Undo",@"Paste"][step];
    NSInteger index=[edit indexOfItemWithTitle:action];
    checkWindow(edit && index>=0,action);
    [edit update]; // Refresh validation as AppKit would when opening Edit.
    checkWindow([edit itemAtIndex:index].enabled,[@"Disabled menu command: " stringByAppendingString:action]);
    [edit performActionForItemAtIndex:index];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,450*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        checkTransfer(step+1,25);
    });
}

static id trackingObserver;
static NSUInteger folderChecks;
static void openZoomedFolder(void) {
    // At 110% this falls on the first file if the adapter forgets to
    // translate the pointer to logical points. Pick the third folder.
    NSView *view=owner.contentView;
    NSPoint location=NSMakePoint(240*uiZoom,MAX(30*uiZoom,(CGFloat)(uint32_t)lights)+104*uiZoom);
    if (!view.isFlipped) location.y=NSHeight(view.bounds)-location.y;
    trackingObserver=[NSNotificationCenter.defaultCenter addObserverForName:NSMenuDidBeginTrackingNotification
        object:nil queue:nil usingBlock:^(NSNotification *notification) {
        NSMenu *menu=notification.object;
        if (menu.itemArray.firstObject.target!=harepathMenus || menu.itemArray.firstObject.tag<32768) return;
        NSInteger open=[menu indexOfItemWithTitle:@"Open in new tab"];
        checkWindow(open>=0,@"Expected folder commands at the zoomed pointer");
        [NSRunLoop.currentRunLoop performInModes:@[NSEventTrackingRunLoopMode,NSDefaultRunLoopMode] block:^{
            [menu performActionForItemAtIndex:open];
            [menu cancelTracking];
        }];
    }];
    // Give the same window-bound event to the actual local monitor handler.
    // Re-posting an artificial system mouse event changes the window number
    // on headless runners and can target the system menu bar.
    NSEvent *click=[NSEvent mouseEventWithType:NSEventTypeRightMouseDown
        location:[view convertPoint:location toView:nil] modifierFlags:0
        timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:owner.windowNumber
        context:nil eventNumber:1 clickCount:1 pressure:1];
    checkWindow(click.window==owner && !handlePointer(click),@"Harepath did not handle its own context click");
}

static void nextStage(int index) {
    // Change the real window between captures. No mock titlebar or display.
    switch (index) {
        case 0: sendCommand(@"b",11);break;
        case 1:
            for (int i=0;i<3;i++) sendCommand(@"-",27);
            break;
        case 2:
            sendCommand(@"0",29);sendCommand(@"b",11);
            [owner setContentSize:NSMakeSize(600,384)];break;
        case 3:
            [owner setContentSize:NSMakeSize(960,590)];
            sendCommand(@"=",24);break;
        case 4: {
            NSMenu *app=[NSApp.mainMenu itemAtIndex:0].submenu;
            NSInteger index=[app indexOfItemWithTitle:@"Settings…"];
            checkWindow(index>=0,@"Harepath > Settings missing");
            [app performActionForItemAtIndex:index];
            break;
        }
        case 5: openZoomedFolder();break;
        case 6:
            [NSNotificationCenter.defaultCenter removeObserver:trackingObserver];
            sendCommand(@"w",13);
            sendCommand(@"l",37);
            break;
        default:
            blood_ui_post_event(handle,7,0,27,0);
            checkTransfer(0,25);
            return;
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,500*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        captureStage(index+1);
    });
}

static void captureStage(int index) {
    checkWindow(owner && owner.isVisible && lights,@"No visible window with standard buttons");
    // The menu tracks in a nested run loop. Wait for navigation to commit
    // and for the window title to reflect the new folder on a busy runner.
    if (index==6 && ![owner.title hasPrefix:@"Recent "] && folderChecks++<25) {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,100*NSEC_PER_MSEC),dispatch_get_main_queue(),^{captureStage(index);});
        return;
    }
    NSString *name=@[@"normal",@"collapsed",@"small",@"narrow",@"large",@"settings",@"folder",@"path"][index];
    uint32_t expectedZoom[]={100,100,75,100,110,110,110,110};
    fprintf(stderr,"AppKit stage %s, zoom %.2f, state %u, frame %s\n",name.UTF8String,uiZoom,
            menuState,NSStringFromRect(owner.frame).UTF8String);
    checkWindow(fabs(uiZoom*100-expectedZoom[index])<0.01,@"Zoom command did not reach Harepath");
    NSSize minimum=owner.contentMinSize;
    checkWindow(fabs(minimum.width-590*uiZoom)<1 && fabs(minimum.height-360*uiZoom)<1,
                [@"Window minimum does not follow zoom: " stringByAppendingString:NSStringFromSize(minimum)]);
    checkWindow(((menuState&2)!=0)==(index!=1 && index!=2),@"Unexpected sidebar state");
    if (index!=6) checkWindow(((menuState&1)!=0)==(index!=5 && index!=7),@"Unexpected mode");
    checkWindow(harepathMenus!=nil,@"Native menus not installed");
    if (index==7) {
        checkWindow([owner.title hasPrefix:@"Photos "] && (menuState&VB_EDIT),@"Expected original tab in path mode");
        checkWindow(![harepathMenus validateMenuItem:command(@"Trash",NSDeleteCharacter,VK_CMD,VB_ITEM)],
                    @"File commands must be disabled when editing text");
        checkWindow([harepathMenus validateMenuItem:command(@"Copy",'c',VK_CMD,VB_ITEM|VB_EDIT)],
                    @"Copy must remain available when editing text");
    }
    NSView *view=owner.contentView;
    NSMutableArray *rects=[NSMutableArray array];
    for (NSWindowButton i=NSWindowCloseButton;i<=NSWindowZoomButton;++i) {
        NSButton *btn=[owner standardWindowButton:i];
        checkWindow(btn.window==owner && !btn.isHiddenOrHasHiddenAncestor,@"Hidden traffic light");
        NSRect rect=[view convertRect:btn.bounds fromView:btn];
        if (!view.isFlipped) rect.origin.y=NSHeight(view.bounds)-NSMaxY(rect);
        [rects addObject:@[@(NSMinX(rect)),@(NSMinY(rect)),@(NSMaxX(rect)),@(NSMaxY(rect))]];
    }
    NSUInteger width=lround(NSWidth(owner.frame)),height=lround(NSHeight(owner.frame));
    CGFloat scale=owner.backingScaleFactor;
    CGWindowID target=(CGWindowID)owner.windowNumber;
    NSString *base=[NSProcessInfo.processInfo.environment[@"HAREPATH_MAC_FRAMES"] stringByAppendingPathComponent:name];
    NSDictionary *meta=@{@"width":@(width),@"height":@(height),@"buttons":rects,@"zoom":@(uiZoom),
                         @"reserved":@[@(lights>>32),@((uint32_t)lights)]};
    NSData *data=[NSJSONSerialization dataWithJSONObject:meta options:0 error:nil];
    checkWindow([data writeToFile:[base stringByAppendingPathExtension:@"json"] atomically:YES],@"Frame metadata");
    [SCShareableContent getCurrentProcessShareableContentWithCompletionHandler:^(SCShareableContent *content,NSError *error) {
        SCWindow *window=nil;
        for (SCWindow *w in content.windows) if (w.windowID==target) {window=w;break;}
        checkWindow(window!=nil,error.localizedDescription?:@"Cannot find Harepath window");
        SCContentFilter *filter=[[SCContentFilter alloc] initWithDesktopIndependentWindow:window];
        SCStreamConfiguration *config=[SCStreamConfiguration new];
        config.width=lround(width*scale);
        config.height=lround(height*scale);
        config.ignoreShadowsSingleWindow=YES;
        config.showsCursor=NO;
        [SCScreenshotManager captureImageWithFilter:filter configuration:config
                completionHandler:^(CGImageRef image,NSError *err) {
            checkWindow(image!=NULL,err.localizedDescription?:@"Empty window capture");
            NSURL *url=[NSURL fileURLWithPath:[base stringByAppendingPathExtension:@"png"]];
            CGImageDestinationRef dest=CGImageDestinationCreateWithURL((__bridge CFURLRef)url,CFSTR("public.png"),1,NULL);
            checkWindow(dest!=NULL,@"Cannot open frame for writing");
            CGImageDestinationAddImage(dest,image,NULL);
            checkWindow(CGImageDestinationFinalize(dest),@"Cannot save frame");
            CFRelease(dest);
            dispatch_async(dispatch_get_main_queue(),^{
                if (index==6) checkWindow([owner.title hasPrefix:@"Recent "],@"Context command missed the third folder");
                nextStage(index);
            });
        }];
    }];
}

static void startWindowTest(void) {
    // Ask Launch Services which app handles this link. Never open Settings
    // or change permissions on a developer's Mac.
    NSURL *handler=[NSWorkspace.sharedWorkspace URLForApplicationToOpenURL:diskSettingsURL()];
    checkWindow(handler!=nil,@"System Settings link has no handler");
    fprintf(stderr,"Full Disk Access URL opens with %s\n",handler.lastPathComponent.UTF8String);
    probeBoard=[NSPasteboard pasteboardWithUniqueName];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,1200*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        captureStage(0);
    });
}
