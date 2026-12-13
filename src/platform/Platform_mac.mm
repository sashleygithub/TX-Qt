// Platform.h for the Mac. A .mm file is Objective-C++: Objective-C and C++ in one
// file, so Mac-only features (AppKit) can be reached here when TX needs them.

#include "platform/Platform.h"

#import <AppKit/AppKit.h>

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
                        removeWritingTools(menu);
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
                        removeWritingTools(menu);
                    });
                }];
    if (NSMenu *bar = NSApp.mainMenu)
        removeWritingTools(bar);
}

Qt::KeyboardModifiers commandControl()
{
    // On the Mac, Qt calls the Command key "Control" and the Control key "Meta", so
    // that Ctrl+S in TX's code means Command-S on the Mac and Ctrl+S elsewhere.
    return Qt::ControlModifier | Qt::MetaModifier;
}

}  // namespace Platform
