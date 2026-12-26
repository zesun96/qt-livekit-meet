#import <AVFoundation/AVFoundation.h>
#import <UserNotifications/UserNotifications.h>

namespace {
NSString *const identifier = @"io.livekitcpp.meet.current";
}

// Called on the Qt GUI thread. Only a connected room can own a background audio session.
void updateMeetingBackground(bool connected, bool background) {
    static bool active = false;
    static bool notified = false;
    if (!active && !connected) return;

    UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
    AVAudioSession *audio = [AVAudioSession sharedInstance];
    if (connected && !active) {
        active = true;
        [audio setCategory:AVAudioSessionCategoryPlayAndRecord
                      mode:AVAudioSessionModeVoiceChat
                   options:AVAudioSessionCategoryOptionAllowBluetooth |
                           AVAudioSessionCategoryOptionDefaultToSpeaker
                     error:nil];
        [audio setActive:YES error:nil];
        [center requestAuthorizationWithOptions:UNAuthorizationOptionAlert
                             completionHandler:^(BOOL, NSError *) {}];
    }
    if (connected && background && !notified) {
        notified = true;
        UNMutableNotificationContent *content = [[UNMutableNotificationContent alloc] init];
        content.title = @"Meeting in progress";
        content.body = @"Tap to return to the meeting";
        UNNotificationRequest *request = [UNNotificationRequest requestWithIdentifier:identifier
                                                                              content:content
                                                                              trigger:nil];
        [center addNotificationRequest:request withCompletionHandler:nil];
    }
    if (notified && (!background || !connected)) {
        notified = false;
        [center removePendingNotificationRequestsWithIdentifiers:@[identifier]];
        [center removeDeliveredNotificationsWithIdentifiers:@[identifier]];
    }
    if (!connected && active) {
        active = false;
        [audio setActive:NO withOptions:AVAudioSessionSetActiveOptionNotifyOthersOnDeactivation error:nil];
    }
}
