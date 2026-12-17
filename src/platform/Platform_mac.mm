// Platform.h for the Mac. A .mm file is Objective-C++: Objective-C and C++ in one
// file, so Mac-only features (AppKit) can be reached here when TX needs them.

#include "platform/Platform.h"

#import <AppKit/AppKit.h>

#include <QString>
#include <QWidget>

// The math light in the title bar: a view that paints a disc and calls a C++ function
// when clicked. A plain view, not an NSButton, because AppKit grays a button's image
// in the title bar of a window that isn't in front, and the light must keep its color.
// (An Objective-C object may hold a C++ object, here a std::function, as an instance
// variable in an .mm file.)
@interface TXTitleBarLight : NSView {
@public
    std::function<void()> clicked;
    NSColor *color;                 // retained
    CGFloat diameter;
}
@end

@implementation TXTitleBarLight
- (void)dealloc
{
    [color release];
    [super dealloc];
}
- (void)drawRect:(NSRect)dirty
{
    const NSRect b = self.bounds;
    const NSRect disc = NSMakeRect(NSMidX(b) - diameter / 2, NSMidY(b) - diameter / 2, diameter, diameter);
    [color setFill];
    [[NSBezierPath bezierPathWithOvalInRect:disc] fill];
}
- (BOOL)acceptsFirstMouse:(NSEvent *)event
{
    return YES;                     // one click works even when the window isn't in front
}
- (BOOL)mouseDownCanMoveWindow
{
    return NO;                      // a click on the light isn't the start of a window drag
}
- (void)mouseUp:(NSEvent *)event
{
    if (NSPointInRect([self convertPoint:event.locationInWindow fromView:nil], self.bounds) && clicked)
        clicked();
}
- (void)mouseDown:(NSEvent *)event
{
    // Taken, so the title bar doesn't start moving the window; the click acts on mouse up.
}
// For VoiceOver and other accessibility clients: a button that can be pressed.
- (BOOL)isAccessibilityElement { return YES; }
- (NSAccessibilityRole)accessibilityRole { return NSAccessibilityButtonRole; }
- (BOOL)accessibilityPerformPress
{
    if (clicked)
        clicked();
    return YES;
}
@end

namespace {

// Writing Tools is an item (with a submenu) that macOS 15 adds by itself to an app's
// Edit menu and to text menus. AppKit has no switch to turn it off for the menus
// (only per NSTextView), so TX takes the item out whenever macOS puts it in.
bool isWritingToolsAction(SEL action)
{
    return action != nil &&
           [NSStringFromSelector(action) rangeOfString:@"WritingTools"].location != NSNotFound;
}

// The item itself (its action is showWritingTools:), or an item whose submenu starts
// with a Writing Tools command (Proofread, Rewrite, ...).
bool isWritingTools(NSMenuItem *item)
{
    if (isWritingToolsAction(item.action))
        return true;
    if (item.submenu == nil)
        return false;
    for (NSMenuItem *sub in item.submenu.itemArray) {    // "for ... in": like NSEnumerator
        if (!sub.separatorItem)
            return isWritingToolsAction(sub.action) && sub.submenu == nil;
    }
    return false;
}

// Removes Writing Tools from menu (and its submenus), with the separator it leaves
// doubled or at an end of the menu.
void removeWritingTools(NSMenu *menu)
{
    bool removed = false;
    for (NSInteger i = menu.numberOfItems - 1; i >= 0; --i) {
        NSMenuItem *item = [menu itemAtIndex:i];
        if (isWritingTools(item)) {
            [menu removeItemAtIndex:i];
            removed = true;
        } else if (item.submenu != nil) {
            removeWritingTools(item.submenu);
        }
    }
    if (!removed)
        return;
    for (NSInteger i = menu.numberOfItems - 1; i >= 0; --i) {
        const bool atEnd = i == 0 || i == menu.numberOfItems - 1;
        if ([menu itemAtIndex:i].separatorItem &&
            (atEnd || [menu itemAtIndex:i - 1].separatorItem))
            [menu removeItemAtIndex:i];
    }
}

// The window's NSWindow: a QWidget's winId() is its NSView on the Mac.
NSWindow *nsWindow(QWidget *window)
{
    NSView *view = (__bridge NSView *)reinterpret_cast<void *>(window->winId());
    return view.window;
}

// The light in a window's title bar, if it has one.
TXTitleBarLight *titleBarLight(QWidget *window)
{
    NSButton *close = [nsWindow(window) standardWindowButton:NSWindowCloseButton];
    for (NSView *view in close.superview.subviews) {
        if ([view isKindOfClass:[TXTitleBarLight class]])
            return (TXTitleBarLight *)view;
    }
    return nil;
}

// Removes the Services item from a menu (AppKit puts it in the app menu by itself),
// with the separator it leaves doubled. Services act on the selection an app's view
// offers AppKit (NSServicesMenuRequestor); TX's page is drawn by Qt and offers none,
// so the item is no use in TX.
void removeServices(NSMenu *menu)
{
    NSMenu *services = NSApp.servicesMenu;
    for (NSInteger i = menu.numberOfItems - 1; i >= 0; --i) {
        NSMenuItem *item = [menu itemAtIndex:i];
        if (item.submenu == nil || (item.submenu != services && ![item.title isEqualToString:@"Services"]))
            continue;
        [menu removeItemAtIndex:i];
        // The separator before it, if that leaves two in a row.
        if (i > 0 && i < menu.numberOfItems && [menu itemAtIndex:i - 1].separatorItem
            && [menu itemAtIndex:i].separatorItem)
            [menu removeItemAtIndex:i];
    }
}

// What TX takes out of a menu whenever macOS adds to it.
void tidy(NSMenu *menu)
{
    removeWritingTools(menu);
    removeServices(menu);
    for (NSMenuItem *item in menu.itemArray) {
        if (item.submenu != nil && item.submenu != NSApp.servicesMenu)
            removeServices(item.submenu);    // the app menu is a submenu of the menu bar
    }
}

}  // namespace

namespace Platform {

bool keepsRunningWithNoWindows()
{
    return true;
}

Qt::KeyboardModifiers optionKey()
{
    return Qt::AltModifier;
}

void prepareApplication()
{
    // Whenever an item is added to any menu (Qt rebuilds the menu bar as windows
    // change; macOS adds its items then or when a menu opens), check that menu
    // afterwards. dispatch_async runs the block on the main thread once AppKit has
    // finished adding, as performSelector:afterDelay:0 would; the main queue also runs
    // while a menu is open, so an open Edit menu loses the item at once.
    [[NSNotificationCenter defaultCenter]
        addObserverForName:NSMenuDidAddItemNotification
                    object:nil
                     queue:nil
                usingBlock:^(NSNotification *note) {
                    NSMenu *menu = note.object;
                    // The block below keeps menu alive until it runs (a block retains
                    // the objects it uses).
                    dispatch_async(dispatch_get_main_queue(), ^{
                        tidy(menu);
                    });
                }];
    // And when a menu opens, in case macOS filled it in some other way.
    [[NSNotificationCenter defaultCenter]
        addObserverForName:NSMenuDidBeginTrackingNotification
                    object:nil
                     queue:nil
                usingBlock:^(NSNotification *note) {
                    NSMenu *menu = note.object;
                    dispatch_async(dispatch_get_main_queue(), ^{
                        tidy(menu);
                    });
                }];
    if (NSMenu *bar = NSApp.mainMenu)
        tidy(bar);
}

bool addTitleBarLight(QWidget *window, std::function<void()> clicked)
{
    NSWindow *w = nsWindow(window);
    NSButton *close = [w standardWindowButton:NSWindowCloseButton];
    if (close == nil || close.superview == nil)
        return false;
    // At the right end of the title bar, as far from the right edge as the red button
    // is from the left, level with it and its size. (The title, with its document
    // icon, may begin just after the green button, so the light can't go there.)
    const NSRect closeFrame = close.frame;
    const CGFloat width = close.superview.bounds.size.width;
    const NSRect frame = NSMakeRect(width - closeFrame.origin.x - closeFrame.size.width, closeFrame.origin.y,
                                    closeFrame.size.width, closeFrame.size.height);
    TXTitleBarLight *light = [[TXTitleBarLight alloc] initWithFrame:frame];
    light->clicked = std::move(clicked);
    // The same size as the window buttons' discs, which fill their frames' width.
    light->diameter = std::min(frame.size.width, frame.size.height);
    light->color = [[NSColor clearColor] retain];
    light.autoresizingMask = NSViewMinXMargin | (close.autoresizingMask & (NSViewMinYMargin | NSViewMaxYMargin));
                                                         // keeps to the right edge as the window resizes
    [close.superview addSubview:light];
    [light release];                                     // the title bar keeps it (no ARC here)
    return true;
}

void setTitleBarLight(QWidget *window, const QColor &color, const QString &toolTip)
{
    TXTitleBarLight *light = titleBarLight(window);
    if (light == nil)
        return;
    [light->color release];
    light->color = [[NSColor colorWithSRGBRed:color.redF() green:color.greenF() blue:color.blueF() alpha:1] retain];
    light.toolTip = toolTip.toNSString();
    light.accessibilityLabel = toolTip.toNSString();
    light.needsDisplay = YES;
}

Qt::KeyboardModifiers commandControl()
{
    // On the Mac, Qt calls the Command key "Control" and the Control key "Meta", so
    // that Ctrl+S in TX's code means Command-S on the Mac and Ctrl+S elsewhere.
    return Qt::ControlModifier | Qt::MetaModifier;
}

// Window tabs. Each document window is an NSWindow of its own; AppKit groups those
// with the same tabbingIdentifier as tabs of one window, and with tabbingMode
// "preferred" a new one opens as a tab whatever the user's Dock setting says.
bool hasWindowTabs()
{
    return true;
}

void prepareTabs(QWidget *window)
{
    NSWindow *w = nsWindow(window);
    w.tabbingIdentifier = @"TXDocument";
    w.tabbingMode = NSWindowTabbingModePreferred;
}

void addAsTab(QWidget *window, QWidget *front)
{
    NSWindow *w = nsWindow(window), *f = front ? nsWindow(front) : nil;
    if (!w || !f || w == f || [f.tabbedWindows containsObject:w])
        return;
    [f addTabbedWindow:w ordered:NSWindowAbove];
    [w makeKeyAndOrderFront:nil];
}

void tabCommand(QWidget *window, TabCommand command)
{
    NSWindow *w = nsWindow(window);
    switch (command) {
    case TabCommand::ToggleTabBar: [w toggleTabBar:nil]; break;
    case TabCommand::ShowAllTabs:  [w toggleTabOverview:nil]; break;
    }
}

bool tabBarShown(QWidget *window)
{
    return nsWindow(window).tabGroup.isTabBarVisible;
}

}  // namespace Platform

// MARK: - Spelling (NSSpellChecker: the language and the learned words of System
// Settings > Keyboard > Text Input, shared with every Mac program)

namespace Platform {

bool canCheckSpelling()
{
    return true;
}

bool isSpelledRight(const QString &word)
{
    // @autoreleasepool: the strings AppKit makes here are freed at its end, as each
    // pass of the event loop frees them.
    @autoreleasepool {
        const NSRange bad = [[NSSpellChecker sharedSpellChecker] checkSpellingOfString:word.toNSString() startingAt:0];
        return bad.location == NSNotFound;
    }
}

QStringList spellingGuesses(const QString &word)
{
    QStringList list;
    @autoreleasepool {
        NSString *s = word.toNSString();
        NSArray<NSString *> *guesses = [[NSSpellChecker sharedSpellChecker] guessesForWordRange:NSMakeRange(0, s.length)
                                                                                      inString:s
                                                                                      language:nil
                                                                        inSpellDocumentWithTag:0];
        for (NSString *guess in guesses)
            list.append(QString::fromNSString(guess));
    }
    return list;
}

void learnSpelling(const QString &word)
{
    @autoreleasepool {
        [[NSSpellChecker sharedSpellChecker] learnWord:word.toNSString()];
    }
}

}  // namespace Platform
