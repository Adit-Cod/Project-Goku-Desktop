#import <AppKit/AppKit.h>
#import <ServiceManagement/ServiceManagement.h>

#include "energy.h"
#include <algorithm>
#include <chrono>
#include <vector>

namespace {
using Model::Pixel;
constexpr CGFloat LabelHeight=26;
constexpr CGFloat Sizes[]={122,164,208};
NSArray<NSString *> *soundNames() {
    return @[@"chime",@"salute",@"boxing",@"meditate",@"charge",@"blast"];
}

Time clockMs(){
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

NSData *loadModel(){
    NSURL *url=[NSBundle.mainBundle URLForResource:@"adult" withExtension:@"mesh"];
    if(!url)return nil;
    NSData *data=[NSData dataWithContentsOfURL:url options:NSDataReadingMappedIfSafe error:nullptr];
    return Model::load(data.bytes,data.length) ? data : nil;
}

// The shared renderer emits premultiplied BGRA with the first row at the top.
CGImageRef makeImage(const std::vector<Pixel>& pixels,int width,int height){
    CFDataRef bytes=CFDataCreate(nullptr,reinterpret_cast<const UInt8 *>(pixels.data()),
                                 pixels.size()*sizeof(Pixel));
    if(!bytes)return nullptr;
    CGDataProviderRef provider=CGDataProviderCreateWithCFData(bytes);
    CGColorSpaceRef space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto format=static_cast<CGBitmapInfo>(kCGImageAlphaPremultipliedFirst|kCGBitmapByteOrder32Little);
    CGImageRef image=CGImageCreate(width,height,8,32,width*sizeof(Pixel),space,format,
                                   provider,nullptr,false,kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(provider);
    CFRelease(bytes);
    return image;
}

NSPanel *overlay(bool clickThrough) {
    NSPanel *panel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,1,1)
       styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel
       backing:NSBackingStoreBuffered defer:NO];
    panel.opaque=NO;
    panel.backgroundColor=NSColor.clearColor;
    panel.hasShadow=NO;
    panel.level=NSFloatingWindowLevel;
    panel.floatingPanel=YES;
    panel.becomesKeyOnlyIfNeeded=YES;
    panel.hidesOnDeactivate=NO;
    panel.movable=NO;
    panel.ignoresMouseEvents=clickThrough;
    panel.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|
        NSWindowCollectionBehaviorStationary|NSWindowCollectionBehaviorIgnoresCycle;
    return panel;
}

bool foregroundFullscreen(NSArray<NSScreen *> *screens) {
    NSRunningApplication *front=NSWorkspace.sharedWorkspace.frontmostApplication;
    if(!front || front.processIdentifier==NSProcessInfo.processInfo.processIdentifier ||
       [front.bundleIdentifier isEqualToString:@"com.apple.finder"] ||
       [front.bundleIdentifier isEqualToString:@"com.apple.dock"]) return false;

    // Window bounds are available without Screen Recording or Accessibility.
    NSArray<NSDictionary *> *windows=CFBridgingRelease(CGWindowListCopyWindowInfo(
        kCGWindowListOptionOnScreenOnly|kCGWindowListExcludeDesktopElements,kCGNullWindowID));
    for(NSDictionary *info in windows) {
        if([info[(__bridge id)kCGWindowOwnerPID] intValue]!=front.processIdentifier ||
           [info[(__bridge id)kCGWindowLayer] intValue]!=0)continue;
        CGRect bounds{};
        if(!CGRectMakeWithDictionaryRepresentation(
               (__bridge CFDictionaryRef)info[(__bridge id)kCGWindowBounds],&bounds))continue;
        for(NSScreen *screen in screens) {
            NSNumber *number=screen.deviceDescription[@"NSScreenNumber"];
            if(!number)continue;
            CGRect display=CGDisplayBounds(number.unsignedIntValue);
            if(!CGRectIsEmpty(display) && CGRectContainsRect(CGRectInset(bounds,-1,-1),display))
                return true;
        }
    }
    return false;
}
} // namespace

@class GokuDelegate;

@interface SpriteView : NSView {
    CGImageRef _image;
}
@property(nonatomic,weak) GokuDelegate *controller;
@property(nonatomic) CGFloat spriteSide;
@property(nonatomic,copy) NSString *caption;
- (void)updateImage:(CGImageRef)image;
@end

@interface GokuDelegate : NSObject <NSApplicationDelegate,NSMenuDelegate>
- (instancetype)initWithModel:(NSData *)data verifyWindows:(BOOL)verifyWindows;
- (void)press;
- (void)finishPress;
- (void)showMenu:(NSEvent *)event fromView:(NSView *)view;
@end

@implementation SpriteView
- (BOOL)isOpaque {return NO;}
- (BOOL)acceptsFirstMouse:(NSEvent *)event {return YES;}
- (void)mouseDown:(NSEvent *)event {[self.controller press];}
- (void)mouseUp:(NSEvent *)event {[self.controller finishPress];}
- (void)rightMouseDown:(NSEvent *)event {[self.controller showMenu:event fromView:self];}
- (void)updateImage:(CGImageRef)image {
    if(_image)CGImageRelease(_image);
    _image=image ? CGImageRetain(image) : nullptr;
    self.needsDisplay=YES;
}
- (void)dealloc {
    if(_image)CGImageRelease(_image);
}
- (void)drawRect:(NSRect)dirtyRect {
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextClearRect(ctx,dirtyRect);
    NSRect bounds=self.bounds;
    if(_image){
        CGFloat side=self.spriteSide;
        NSRect area=side>0 ? NSMakeRect((NSWidth(bounds)-side)/2,0,side,side) : bounds;
        CGContextDrawImage(ctx,area,_image);
    }
    if(self.caption.length){
        NSDictionary *attributes=@{NSFontAttributeName:[NSFont systemFontOfSize:12 weight:NSFontWeightSemibold],
                                   NSForegroundColorAttributeName:NSColor.whiteColor};
        NSSize text=[self.caption sizeWithAttributes:attributes];
        NSRect pill=NSMakeRect((NSWidth(bounds)-text.width-24)/2,self.spriteSide+3,text.width+24,22);
        [[NSColor colorWithSRGBRed:.07 green:.09 blue:.16 alpha:.92] setFill];
        [[NSBezierPath bezierPathWithRoundedRect:pill xRadius:11 yRadius:11] fill];
        [self.caption drawAtPoint:NSMakePoint(NSMinX(pill)+12,NSMidY(pill)-text.height/2)
                   withAttributes:attributes];
    }
}
@end

enum Command {
    PowerUp=1, Focus, SaluteNow, BoxNow, MeditateNow, Pushups,
    Small, Medium, Large, AutoIdle, Sound, Quotes, Reminders,
    MultiDisplay, AtLogin, Pause, Exit
};

@implementation GokuDelegate {
    NSData *_modelData;
    NSPanel *_characterWindow, *_beamWindow;
    SpriteView *_characterView, *_beamView;
    NSStatusItem *_statusItem;
    NSMenu *_menu;
    NSTimer *_timer;
    NSArray<NSScreen *> *_screens;
    NSDictionary<NSString *,NSSound *> *_sounds;
    NSSound *_playing;
    Runner _runner;
    Travel _travel;
    Model::LoopCache _renderer;
    std::vector<Pixel> _character, _beam;
    Frame _current;
    Time _last, _nextFullscreenCheck;
    bool _fullscreen, _paused, _muted, _across, _menuOpen, _beamLeft, _playedCharge;
    NSInteger _size;
    int _side;
    BOOL _verifyWindows;
}

- (instancetype)initWithModel:(NSData *)data verifyWindows:(BOOL)verifyWindows {
    if((self=[super init])){
        _modelData=data;
        _verifyWindows=verifyWindows;
    }
    return self;
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    NSUserDefaults *settings=NSUserDefaults.standardUserDefaults;
    [settings registerDefaults:@{@"Size":@0,@"AcrossDisplays":@YES,@"RandomIdles":@YES}];
    _size=std::clamp<NSInteger>([settings integerForKey:@"Size"],0,2);
    _muted=[settings boolForKey:@"Muted"];
    _across=[settings boolForKey:@"AcrossDisplays"];
    _runner.quotes=[settings boolForKey:@"Quotes"];
    _runner.reminders=[settings boolForKey:@"Reminders"];
    _runner.idleEnabled=[settings boolForKey:@"RandomIdles"];
    _runner.seed=arc4random();

    NSMutableDictionary *sounds=[NSMutableDictionary dictionary];
    for(NSString *name in soundNames()){
        NSURL *url=[NSBundle.mainBundle URLForResource:name withExtension:@"wav"];
        if(!url)continue;
        NSSound *sound=[[NSSound alloc] initWithContentsOfURL:url byReference:NO];
        if(sound)sounds[name]=sound;
    }
    _sounds=[sounds copy];

    _characterWindow=overlay(true);
    _characterView=[SpriteView new];
    _characterView.controller=self;
    _characterWindow.contentView=_characterView;
    _beamWindow=overlay(true);
    _beamView=[SpriteView new];
    _beamWindow.contentView=_beamView;

    _menu=[[NSMenu alloc] initWithTitle:@"Goku 3D"];
    _menu.delegate=self;
    _menu.autoenablesItems=NO;
    [self populate:_menu];
    _statusItem=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    NSImage *bolt=[NSImage imageWithSystemSymbolName:@"bolt.fill" accessibilityDescription:@"Goku 3D"];
    if(bolt)_statusItem.button.image=bolt;
    else _statusItem.button.title=@"Goku";
    _statusItem.button.toolTip=@"Goku 3D controls";
    _statusItem.menu=_menu;
    [self layout];
    _last=clockMs();
    [self schedule:1.0/60];
    if(_verifyWindows){
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,200*NSEC_PER_MSEC),
                       dispatch_get_main_queue(),^{ [self verifyDesktop]; });
    }
}

- (void)applicationWillTerminate:(NSNotification *)notification {
    [_timer invalidate];
    [_playing stop];
    _renderer.release();
}

- (void)applicationDidChangeScreenParameters:(NSNotification *)notification {
    [self interrupt];
    [self layout];
}

- (void)schedule:(NSTimeInterval)interval {
    [_timer invalidate];
    _timer=[NSTimer timerWithTimeInterval:interval target:self selector:@selector(tick:)
                                 userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
}

- (void)layout {
    NSArray<NSScreen *> *all=NSScreen.screens;
    if(!_across && all.count)_screens=@[all[0]];
    else _screens=[all sortedArrayUsingComparator:^NSComparisonResult(NSScreen *a,NSScreen *b){
        CGFloat left=NSMinX(a.frame), right=NSMinX(b.frame);
        if(left!=right)return left<right ? NSOrderedAscending : NSOrderedDescending;
        CGFloat bottom=NSMinY(a.frame), top=NSMinY(b.frame);
        if(bottom!=top)return bottom>top ? NSOrderedAscending : NSOrderedDescending;
        return NSOrderedSame;
    }];
    _travel={};
    _travel.center=_screens.count ? NSWidth(_screens[0].visibleFrame)*.28 : 0;
    _nextFullscreenCheck=0;
}

- (void)play:(NSString *)name {
    if(_muted)return;
    [_playing stop];
    _playing=_sounds[name];
    [_playing play];
}

- (void)interrupt {
    _runner.cancelGesture();
    [_playing stop];
    [_beamWindow orderOut:nil];
}

- (void)press {
    if(_paused || _fullscreen || _menuOpen || !_screens.count)return;
    if(_runner.press(clockMs())){
        _beamLeft=_travel.center>NSWidth(_screens[_travel.screen].visibleFrame)/2;
        _playedCharge=false;
    }
}

- (void)finishPress {
    [self finishPressAt:clockMs()];
}

- (void)finishPressAt:(Time)now {
    switch(_runner.release(now)){
        case Gesture::Tap: [self play:@"chime"]; break;
        case Gesture::Blast: [self play:@"blast"]; break;
        case Gesture::Cancel: [_playing stop]; break;
        case Gesture::None: break;
    }
}

- (NSString *)captionAt:(Time)now {
    if(_current.clip==Gather && _current.phase>=1)return @"Release!";
    if(_current.clip==Pushup)return @"Move with me!";
    if(!_runner.holding && _runner.quotes && _runner.active<_runner.messageEnd)
        return @[@"One more rep!",@"Let's go!",@"Keep pushing!",@"You've got this!"][_runner.quote];
    if(now<_runner.focusEnd){
        unsigned seconds=unsigned((_runner.focusEnd-now+999)/1000);
        return [NSString stringWithFormat:@"FOCUS   %02u:%02u",seconds/60,seconds%60];
    }
    return nil;
}

- (void)drawBeamFrom:(NSRect)sprite workArea:(NSRect)area flipped:(BOOL)flip {
    if(!Energy::beamLevel(_current)){
        [_beamWindow orderOut:nil];
        return;
    }
    CGFloat pixelsPerPoint=_side/NSWidth(sprite);
    auto palm=Energy::origin(_current,_side,flip);
    CGFloat originX=NSMinX(sprite)+palm.x/pixelsPerPoint;
    CGFloat originY=NSMaxY(sprite)-palm.y/pixelsPerPoint;
    int width=int((flip ? originX-NSMinX(area) : NSMaxX(area)-originX)*pixelsPerPoint);
    int height=_side*62/100;
    if(width<=0 || height<=0){
        [_beamWindow orderOut:nil];
        return;
    }
    _beam.assign(size_t(width)*height,{});
    Energy::beam(_beam.data(),width,height,_side,_current,flip);
    CGFloat displayWidth=width/pixelsPerPoint, displayHeight=height/pixelsPerPoint;
    NSRect beamRect=NSMakeRect(flip ? originX-displayWidth : originX,originY-displayHeight/2,
                               displayWidth,displayHeight);
    [_beamWindow setFrame:beamRect display:NO];
    CGImageRef image=makeImage(_beam,width,height);
    [_beamView updateImage:image];
    if(image)CGImageRelease(image);
    if(!_beamWindow.visible)[_beamWindow orderFrontRegardless];
}

- (void)tick:(NSTimer *)timer {
    const Time now=clockMs(), elapsed=std::min<Time>(100,now-_last);
    _last=now;
    if(now>=_nextFullscreenCheck){
        _fullscreen=foregroundFullscreen(NSScreen.screens);
        _nextFullscreenCheck=now+180;
    }
    bool hide=_paused || _fullscreen || !_screens.count;
    NSTimeInterval interval=hide ? .18 : 1.0/60;
    if(timer.timeInterval!=interval)[self schedule:interval];
    if(hide){
        if(_characterWindow.visible){
            [self interrupt];
            [_characterWindow orderOut:nil];
        }
        return;
    }
    if(_menuOpen)return;
    if(_runner.holding && !(NSEvent.pressedMouseButtons&1u))[self finishPressAt:now];
    if(_runner.holding && now-_runner.pressed<130)return;
    if(_runner.holding && !_playedCharge && now-_runner.pressed>=Runner::TapMs){
        _playedCharge=true;
        [self play:@"charge"];
    }

    CGFloat size=Sizes[_size], windowWidth=std::max<CGFloat>(size,164);
    NSRect area=_screens[_travel.screen].visibleFrame;
    _travel.move(_runner.tick(now,elapsed)*size/Sizes[0],int(NSWidth(area)),
                 int(windowWidth/2),int(_screens.count));
    NSScreen *screen=_screens[_travel.screen];
    area=screen.visibleFrame;
    CGFloat margin=std::min(windowWidth,NSWidth(area))/2;
    if(_travel.center<0)_travel.center=NSWidth(area)-margin;
    _travel.center=std::clamp<CGFloat>(_travel.center,margin,NSWidth(area)-margin);
    CGFloat center=NSMinX(area)+_travel.center;

    // The model places the feet at 93.75% of its top-down image.
    CGFloat lower=NSMinY(area)+5-size/16;
    NSRect sprite=NSMakeRect(center-size/2,lower,size,size);
    NSRect panel=NSMakeRect(center-windowWidth/2,lower,windowWidth,size+LabelHeight);
    _side=std::min(Model::MaxSide,int(size*screen.backingScaleFactor));
    if(_side<1)return;
    bool flip=(_runner.holding || _runner.firing) ? _beamLeft : _travel.direction<0;
    NSPoint cursor=NSEvent.mouseLocation;
    if(_runner.pose(now)==Pose::Idle && _runner.idleClip==Look && _runner.active-_runner.idleStart<850){
        float offset=float(cursor.x-center)/(2*size);
        float target=Model::clamp(.5f+(flip?-offset:offset));
        _runner.gaze+=.15f*(target-_runner.gaze);
    }
    Frame next=_runner.frame(now);
    if(next.clip!=_current.clip){
        if(next.clip==Look)[self play:@"salute"];
        if(next.clip==Box)[self play:@"boxing"];
        if(next.clip==Meditate)[self play:@"meditate"];
    }
    _current=next;
    _character.resize(size_t(_side)*_side);
    _renderer.render(_current,_character.data(),_side,_side,flip);
    // Test the sprite before drawing the separate orb and meditation effects.
    bool hit=false;
    if(NSPointInRect(cursor,sprite)){
        int x=int((cursor.x-NSMinX(sprite))*_side/size);
        int y=int((NSMaxY(sprite)-cursor.y)*_side/size);
        if(x>=0 && y>=0 && x<_side && y<_side)hit=_character[y*_side+x].a>180;
    }
    if(_current.clip==Meditate)Energy::particles(_character.data(),_side,_side,_current);
    if(_current.clip==Gather || _current.clip==Fire)
        Energy::ball(_character.data(),_side,_side,_current,flip);

    _characterView.spriteSide=size;
    _characterView.caption=[self captionAt:now];
    [_characterWindow setFrame:panel display:NO];
    CGImageRef image=makeImage(_character,_side,_side);
    [_characterView updateImage:image];
    if(image)CGImageRelease(image);
    // Keep receiving mouse-up during a hold, even when the pointer has left the sprite.
    _characterWindow.ignoresMouseEvents=!hit && !_runner.holding;
    if(!_characterWindow.visible)[_characterWindow orderFrontRegardless];
    [self drawBeamFrom:sprite workArea:area flipped:flip];
}

// Exercise AppKit window creation and the beam on a runner with a WindowServer.
- (void)verifyDesktop {
    if(!_screens.count){
        fputs("AppKit desktop verification requires a display.\n",stderr);
        exit(6);
    }
    if(!_characterWindow.visible ||
       !(_characterWindow.styleMask&NSWindowStyleMaskNonactivatingPanel))
        exit(7);
    const Time now=clockMs();
    _muted=true;
    if(!_runner.press(now-Runner::HoldMs))exit(8);
    [self finishPressAt:now];
    _runner.fired=now-500;
    [self tick:_timer];
    if(!_beamWindow.visible || !_beamWindow.ignoresMouseEvents)exit(9);
    _paused=true;
    [self tick:_timer];
    if(_characterWindow.visible || _beamWindow.visible)exit(10);
    puts("PASS: AppKit overlay, click-through beam and pause");
    exit(0);
}

- (void)save {
    NSUserDefaults *s=NSUserDefaults.standardUserDefaults;
    [s setInteger:_size forKey:@"Size"];
    [s setBool:_muted forKey:@"Muted"];
    [s setBool:_across forKey:@"AcrossDisplays"];
    [s setBool:_runner.quotes forKey:@"Quotes"];
    [s setBool:_runner.reminders forKey:@"Reminders"];
    [s setBool:_runner.idleEnabled forKey:@"RandomIdles"];
}

- (void)toggleLoginItem {
    SMAppService *service=SMAppService.mainAppService;
    NSError *error=nil;
    if(service.status==SMAppServiceStatusEnabled || service.status==SMAppServiceStatusRequiresApproval)
        [service unregisterAndReturnError:&error];
    else
        [service registerAndReturnError:&error];
    if(error){
        NSAlert *alert=[NSAlert alertWithError:error];
        [alert runModal];
    }
}

- (void)execute:(NSMenuItem *)item {
    Time now=clockMs();
    switch(item.tag){
        case PowerUp: _paused=false; _runner.energize(now); [self play:@"chime"]; break;
        case Focus: _paused=false; _runner.focus(now); if(_runner.focusEnd)[self play:@"chime"]; break;
        case SaluteNow: case BoxNow: case MeditateNow:
            _paused=false;
            _runner.startIdle(item.tag==SaluteNow ? Look : item.tag==BoxNow ? Box : Meditate);
            _current.clip=Run;
            break;
        case Pushups: _paused=false; _runner.workout(); break;
        case Small: case Medium: case Large: _size=item.tag-Small; break;
        case AutoIdle: _runner.idleEnabled=!_runner.idleEnabled; break;
        case Sound: _muted=!_muted; if(_muted)[_playing stop]; break;
        case Quotes: _runner.quotes=!_runner.quotes; break;
        case Reminders:
            _runner.reminders=!_runner.reminders;
            _runner.nextBreak=_runner.active+2700000;
            break;
        case MultiDisplay: _across=!_across; [self layout]; break;
        case AtLogin: [self toggleLoginItem]; break;
        case Pause: _paused=!_paused; break;
        case Exit: [NSApp terminate:nil]; return;
    }
    [self save];
}

- (void)populate:(NSMenu *)menu {
    [menu removeAllItems];
    auto add=[&](NSInteger tag,NSString *title,bool checked=false) {
        NSMenuItem *item=[menu addItemWithTitle:title action:@selector(execute:) keyEquivalent:@""];
        item.target=self;
        item.tag=tag;
        item.state=checked ? NSControlStateValueOn : NSControlStateValueOff;
    };
    add(PowerUp,@"Power up!");
    add(Focus,_runner.focusEnd>clockMs() ? @"End focus session" : @"Focus for 25 minutes");
    add(SaluteNow,@"Look and salute");
    add(BoxNow,@"Shadowbox");
    add(MeditateNow,@"Meditate");
    add(Pushups,@"Do push-ups");
    [menu addItem:NSMenuItem.separatorItem];
    add(Small,@"Small",_size==0);
    add(Medium,@"Medium",_size==1);
    add(Large,@"Large",_size==2);
    [menu addItem:NSMenuItem.separatorItem];
    add(AutoIdle,@"Random idles",_runner.idleEnabled);
    add(Sound,@"Sound",!_muted);
    add(Quotes,@"Motivational quotes",_runner.quotes);
    add(Reminders,@"Movement reminders (45 min)",_runner.reminders);
    add(MultiDisplay,@"Run across displays",_across);
    add(AtLogin,@"Open at Login",SMAppService.mainAppService.status==SMAppServiceStatusEnabled);
    [menu addItem:NSMenuItem.separatorItem];
    add(Pause,_paused ? @"Resume" : @"Pause and hide");
    add(Exit,@"Quit Goku 3D");
}

- (void)menuNeedsUpdate:(NSMenu *)menu {[self populate:menu];}
- (void)menuWillOpen:(NSMenu *)menu {_menuOpen=true; [self interrupt];}
- (void)menuDidClose:(NSMenu *)menu {_menuOpen=false; _last=clockMs();}
- (void)showMenu:(NSEvent *)event fromView:(NSView *)view {
    NSMenu *menu=[[NSMenu alloc] initWithTitle:@"Goku 3D"];
    menu.delegate=self;
    menu.autoenablesItems=NO;
    [self populate:menu];
    [NSMenu popUpContextMenu:menu withEvent:event forView:view];
}
@end

int main(int argc,const char *argv[]){
    @autoreleasepool {
        NSData *data=loadModel();
        if(argc==2 && strcmp(argv[1],"--smoke-test")==0){
            if(!data)return 1;
            for(NSString *name in soundNames())
                if(![NSBundle.mainBundle URLForResource:name withExtension:@"wav"])return 2;
            Runner runner;
            if(!runner.press(0) || runner.release(3000)!=Gesture::Blast)return 3;
            Frame f=runner.frame(3500);
            std::vector<Pixel> pixels(122*122);
            Model::draw(f,pixels.data(),122,122,false);
            CGImageRef image=makeImage(pixels,122,122);
            if(!image)return 4;
            CGImageRelease(image);
            return std::any_of(pixels.begin(),pixels.end(),[](Pixel p){return p.a==255;}) ? 0 : 5;
        }
        BOOL verifyWindows=argc==2 && strcmp(argv[1],"--window-test")==0;
        NSApplication *app=NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        if(!data){
            NSAlert *alert=[NSAlert new];
            alert.messageText=@"Goku 3D couldn't load its model";
            alert.informativeText=@"Extract a fresh copy of the app from the release ZIP.";
            [alert runModal];
            return 1;
        }
        // Opening a second copy should bring users back to the existing menu bar item.
        for(NSRunningApplication *running in [NSRunningApplication
             runningApplicationsWithBundleIdentifier:NSBundle.mainBundle.bundleIdentifier]){
            if(running.processIdentifier!=NSProcessInfo.processInfo.processIdentifier)return 0;
        }
        __attribute__((objc_precise_lifetime)) GokuDelegate *controller=[[GokuDelegate alloc] initWithModel:data verifyWindows:verifyWindows];
        app.delegate=controller;
        [app run];
    }
    return 0;
}
