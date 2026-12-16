#import <AppKit/NSEvent.h>

// Raylib reports modifier keys separately. Some macOS input methods send
// Command only as a flag on the key event, with no modifier transition.
static bool commandPressed;

void init_shortcuts(void) {
    [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
                                          handler:^NSEvent *(NSEvent *event) {
                                            if (event.modifierFlags & NSEventModifierFlagCommand)
                                                commandPressed = true;
                                            return event;
                                          }];
}

bool take_command_flag(void) {
    bool flag = commandPressed;
    commandPressed = false;
    return flag;
}
