// AppKit owns the menu bar and tracks context menus. Reuse Blood's key path
// for menu commands so modal fields and file operations have one policy.
enum { VB_BROWSE=1, VB_SIDE=2, VB_PEEK=4, VB_HIDDEN=8, VB_SPLIT=16, VB_ITEM=32, VB_EDIT=64 };
enum { VK_CMD=1, VK_SHIFT=2, VK_OPT=4, VK_CTRL=8 };

@interface HarepathMenuTarget : NSObject <NSMenuItemValidation>
@property(nonatomic) NSInteger choice;
@end
@implementation HarepathMenuTarget
- (void)choose:(NSMenuItem *)item { self.choice=item.tag; }
- (BOOL)validateMenuItem:(NSMenuItem *)item {
    if (item.action==@selector(choose:)) return YES;
    NSInteger required=item.tag;
    if (required==VB_SIDE || required==VB_PEEK || required==VB_HIDDEN) {
        item.state=(menuState&required)?NSControlStateValueOn:NSControlStateValueOff;
        required=VB_BROWSE;
    }
    if ([item.representedObject unsignedIntValue]==((VK_CMD<<16)|'w'))
        item.title=(menuState&VB_SPLIT)?@"Close Pane":@"Close Tab";
    return owner.isKeyWindow && (menuState&required)!=0;
}
- (void)invoke:(NSMenuItem *)item {
    if (![self validateMenuItem:item]) return;
    NSEvent *event=NSApp.currentEvent;
    if (event.type==NSEventTypeKeyDown && event.isARepeat) return;
    uint32_t wire=[item.representedObject unsignedIntValue];
    blood_ui_post_event(handle,7,wire>>16,wire&0xffff,0);
}
@end
static HarepathMenuTarget *harepathMenus;

static void shortcut(NSMenuItem *item,unichar key,unsigned mods) {
    NSString *name=[NSString stringWithCharacters:&key length:1];
    item.keyEquivalent=(mods&VK_SHIFT)?name.uppercaseString:name;
    item.keyEquivalentModifierMask=((mods&VK_CMD)?NSEventModifierFlagCommand:0)|
        ((mods&VK_SHIFT)?NSEventModifierFlagShift:0)|((mods&VK_OPT)?NSEventModifierFlagOption:0)|
        ((mods&VK_CTRL)?NSEventModifierFlagControl:0);
}
static NSMenuItem *command(NSString *title,unichar key,unsigned mods,NSInteger enable) {
    NSMenuItem *item=[[NSMenuItem alloc] initWithTitle:title action:@selector(invoke:) keyEquivalent:@""];
    item.target=harepathMenus;
    item.representedObject=@((mods<<16)|key);
    item.tag=enable;
    shortcut(item,key,mods);
    return item;
}

static NSMenu *insertMenu(NSMenu *bar,NSString *name,NSInteger index) {
    NSMenuItem *item=[[NSMenuItem alloc] initWithTitle:name action:NULL keyEquivalent:@""];
    item.submenu=[[NSMenu alloc] initWithTitle:name];
    [bar insertItem:item atIndex:index];
    return item.submenu;
}

static void installMenus(void) {
    NSMenu *bar=NSApp.mainMenu;
    if (harepathMenus || bar.numberOfItems<4) return;
    NSMenu *app=[bar itemAtIndex:0].submenu;
    NSMenu *edit=nil,*view=nil;
    for (NSMenuItem *item in bar.itemArray) {
        if ([item.submenu.title isEqualToString:@"Edit"]) edit=item.submenu;
        if ([item.submenu.title isEqualToString:@"View"]) view=item.submenu;
    }
    if (!app || !edit || !view) return;
    harepathMenus=[HarepathMenuTarget new];
    [app insertItemWithTitle:@"About Harepath" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@"" atIndex:0];
    [app insertItem:NSMenuItem.separatorItem atIndex:1];
    [app insertItem:command(@"Settings…",',',VK_CMD,VB_BROWSE) atIndex:2];
    [app insertItem:NSMenuItem.separatorItem atIndex:3];

    NSMenu *file=insertMenu(bar,@"File",[bar indexOfItemWithSubmenu:edit]);
    [file addItem:command(@"New Tab",'t',VK_CMD,VB_BROWSE)];
    [file addItem:command(@"New Folder…",'n',VK_CMD|VK_SHIFT,VB_BROWSE)];
    [file addItem:command(@"New File…",'n',VK_CMD,VB_BROWSE)];
    [file addItem:NSMenuItem.separatorItem];
    [file addItem:command(@"Open",'o',VK_CMD,VB_ITEM)];
    [file addItem:command(@"Show in Finder",'r',VK_CMD|VK_OPT,VB_ITEM)];
    [file addItem:command(@"Open Terminal Here",'t',VK_CMD|VK_OPT,VB_BROWSE)];
    [file addItem:NSMenuItem.separatorItem];
    [file addItem:command(@"Rename…",NSF2FunctionKey,0,VB_ITEM)];
    [file addItem:command(@"Move to Trash…",NSDeleteCharacter,VK_CMD,VB_ITEM)];
    [file addItem:NSMenuItem.separatorItem];
    [file addItem:command(@"Close Tab",'w',VK_CMD,VB_BROWSE)];
    [file addItem:command(@"Reopen Closed Tab or Pane",'t',VK_CMD|VK_SHIFT,VB_BROWSE)];

    // The Blood host already routes Edit key equivalents directly to the
    // focused text field. Give clicks in that same submenu identical routing.
    [edit removeAllItems];
    [edit addItem:command(@"Undo",'z',VK_CMD,VB_BROWSE|VB_EDIT)];
    [edit addItem:NSMenuItem.separatorItem];
    [edit addItem:command(@"Cut",'x',VK_CMD,VB_ITEM|VB_EDIT)];
    [edit addItem:command(@"Copy",'c',VK_CMD,VB_ITEM|VB_EDIT)];
    [edit addItem:command(@"Copy Path",'c',VK_CMD|VK_OPT,VB_ITEM)];
    [edit addItem:command(@"Paste",'v',VK_CMD,VB_BROWSE|VB_EDIT)];
    [edit addItem:command(@"Move Copied Items Here",'v',VK_CMD|VK_OPT,VB_BROWSE)];
    [edit addItem:command(@"Select All",'a',VK_CMD,VB_BROWSE|VB_EDIT)];
    [edit addItem:NSMenuItem.separatorItem];
    [edit addItem:command(@"Search Subfolders…",'f',VK_CMD,VB_BROWSE)];

    NSInteger i=0;
    for (NSString *name in @[@"Details",@"Tiles",@"List",@"Gallery"]) {
        [view insertItem:command(name,'1'+i,VK_CMD,VB_BROWSE) atIndex:i];
        ++i;
    }
    [view insertItem:NSMenuItem.separatorItem atIndex:i++];
    [view insertItem:command(@"Places Sidebar",'b',VK_CMD,VB_SIDE) atIndex:i++];
    [view insertItem:command(@"Preview Pane",'p',VK_CMD|VK_SHIFT,VB_PEEK) atIndex:i++];
    [view insertItem:command(@"Hidden Items",'.',VK_CMD|VK_SHIFT,VB_HIDDEN) atIndex:i++];
    [view insertItem:NSMenuItem.separatorItem atIndex:i++];
    [view insertItem:command(@"Split Right",'d',VK_CMD,VB_BROWSE) atIndex:i++];
    [view insertItem:command(@"Split Down",'d',VK_CMD|VK_SHIFT,VB_BROWSE) atIndex:i++];
    [view insertItem:NSMenuItem.separatorItem atIndex:i++];
    [view insertItem:command(@"Zoom In",'=',VK_CMD,VB_BROWSE) atIndex:i++];
    [view insertItem:command(@"Zoom Out",'-',VK_CMD,VB_BROWSE) atIndex:i++];
    [view insertItem:command(@"Actual Size",'0',VK_CMD,VB_BROWSE) atIndex:i++];
    [view insertItem:NSMenuItem.separatorItem atIndex:i++];

    NSMenu *go=insertMenu(bar,@"Go",[bar indexOfItemWithSubmenu:view]+1);
    [go addItem:command(@"Back",NSLeftArrowFunctionKey,VK_OPT,VB_BROWSE)];
    [go addItem:command(@"Forward",NSRightArrowFunctionKey,VK_OPT,VB_BROWSE)];
    [go addItem:command(@"Enclosing Folder",NSUpArrowFunctionKey,VK_CMD,VB_BROWSE)];
    [go addItem:command(@"Go to Folder…",'l',VK_CMD,VB_BROWSE)];
    [go addItem:command(@"Switch Folder…",'e',VK_CMD,VB_BROWSE)];
    [go addItem:NSMenuItem.separatorItem];
    [go addItem:command(@"Previous Tab",NSTabCharacter,VK_CTRL|VK_SHIFT,VB_BROWSE)];
    [go addItem:command(@"Next Tab",NSTabCharacter,VK_CTRL,VB_BROWSE)];
    [go addItem:NSMenuItem.separatorItem];
    [go addItem:command(@"Commands…",'p',VK_CMD,VB_BROWSE)];
}

static void contextShortcut(NSMenuItem *item,NSString *keys) {
    if (!keys.length) return;
    if ([keys isEqualToString:@"Del"]) {shortcut(item,NSDeleteCharacter,VK_CMD);return;}
    unsigned mods=0;
    for (NSString *key in [keys componentsSeparatedByString:@" "]) {
        if ([key isEqualToString:@"Ctrl"]) mods|=VK_CMD;
        else if ([key isEqualToString:@"Alt"]) mods|=VK_OPT;
        else if ([key isEqualToString:@"Shift"]) mods|=VK_SHIFT;
        else if ([key isEqualToString:@"Enter"]) shortcut(item,NSCarriageReturnCharacter,mods);
        else if (key.length==1) shortcut(item,[key.lowercaseString characterAtIndex:0],mods);
        else if ([key hasPrefix:@"F"]) {
            NSInteger index=[key substringFromIndex:1].integerValue;
            if (index>0 && index<13) shortcut(item,NSF1FunctionKey+index-1,mods);
        }
    }
}

// Each tag indexes the original immutable set of Blood choices, including
// actions that depend on the precise location under the mouse.
static NSMenu *contextMenu(const uint8_t *labels,size_t length) {
    NSDictionary *symbols=@{@"right":@"arrow.right",@"add":@"plus",@"folder":@"folder",
        @"document":@"doc",@"copy":@"doc.on.doc",@"cut":@"scissors",@"paste":@"doc.on.clipboard",
        @"split":@"rectangle.split.2x1",@"pin":@"pin",@"terminal":@"terminal",@"rename":@"pencil",
        @"trash":@"trash",@"refresh":@"arrow.clockwise",@"grid":@"square.grid.2x2",
        @"selection":@"selection.pin.in.out",@"more":@"magnifyingglass"};
    NSMenu *menu=[NSMenu new];
    menu.autoenablesItems=NO;
    NSInteger tag=32768;
    size_t start=0;
    for (size_t i=0;i<=length;i++) {
        if (i<length && labels[i]) continue;
        NSString *row=[[NSString alloc] initWithBytes:labels+start length:i-start encoding:NSUTF8StringEncoding];
        NSArray<NSString *> *parts=[row componentsSeparatedByString:@"\t"];
        if (parts.count!=3 || !parts[0].length) return nil;
        NSString *title=parts[0];
        if ([title hasPrefix:@"-"]) {
            if (menu.numberOfItems) [menu addItem:NSMenuItem.separatorItem];
            title=[title substringFromIndex:1];
        }
        NSMenuItem *item=[menu addItemWithTitle:title action:@selector(choose:) keyEquivalent:@""];
        item.target=harepathMenus;
        item.tag=tag++;
        contextShortcut(item,parts[1]);
        NSString *symbol=symbols[parts[2]];
        if (symbol) item.image=[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:nil];
        start=i+1;
    }
    return menu;
}

uint64_t harepath_context(const uint8_t *s,size_t n,const uint8_t *labels,size_t length,
                      uint32_t flags,int32_t x,int32_t y) {
    (void)s;(void)n;(void)flags;
    @autoreleasepool {
        NSView *view=owner.contentView;
        if (!view || !harepathMenus || !length) return (uint64_t)ENOTSUP<<32;
        NSMenu *menu=contextMenu(labels,length);
        if (!menu) return (uint64_t)EINVAL<<32;
        NSPoint point=NSMakePoint(x*uiZoom/16,y*uiZoom/16);
        if (!view.isFlipped) point.y=NSHeight(view.bounds)-point.y;
        harepathMenus.choice=0;
        [menu popUpMenuPositioningItem:nil atLocation:point inView:view];
        return (uint64_t)harepathMenus.choice;
    }
}
