// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The functions of system_links.h for macOS. Do not
// use MFC here, because its Win32 layer and macOS have functions with the same
// names.
#include "gui/system_links.h"

#include <CoreServices/CoreServices.h>

#include <chrono>
#include <memory>
#include <thread>

#include "gui/process.h"
#include "viewer/server_link.h"

namespace solidvnc::gui {
namespace {

/** The maximum time to wait for the first event. */
constexpr std::chrono::milliseconds kMaxWait(1000);

/** The event for a link. Its class has the same value. */
constexpr AEEventID kGetLink = 'GURL';

/**
 * What macOS told the program at its start. The functions for the events use
 * this variable, because their parameter does not have the same type in all
 * versions of the header file.
 */
struct {
    bool complete = false;  ///< The first event is here.
    std::optional<std::string> link;
} start;

/**
 * Get a link from macOS. It is the link of this program if the program only
 * started. If not, a new program opens it.
 * @param event  Contains the link.
 * @return The error code for macOS.
 */
OSErr onLink(const AppleEvent* event, AppleEvent*, SInt32) {
    // A longer link is not a correct link.
    char text[2048];
    DescType type = 0;
    Size size = 0;
    const OSErr error =
        AEGetParamPtr(const_cast<AppleEvent*>(event), keyDirectObject, typeUTF8Text, &type, text, sizeof text, &size);
    if (error != noErr) return error;
    if (size > static_cast<Size>(sizeof text)) return errAECoercionFail;
    const std::string link(text, static_cast<std::size_t>(size));
    if (start.complete) {
        if (startProgram({std::string(viewer::kLinkArgument), link})) return noErr;
        return errAEEventFailed;
    }
    start.link = link;
    start.complete = true;
    return noErr;
}

/** The protocol of the links. */
const CFStringRef kProtocol = CFSTR("vnc");

/** The quick launcher, which opens the links. packaging/macos/build.sh has the same name. */
const CFStringRef kLauncher = CFSTR("io.github.solidvnc.launcher");

/** Learn that the user started the program without a link. */
OSErr onOpen(const AppleEvent*, AppleEvent*, SInt32) {
    start.complete = true;
    return noErr;
}

}  // namespace

std::optional<std::string> receiveLink(const std::function<void()>& takeEvents) {
    AEInstallEventHandler(kGetLink, kGetLink, onLink, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, onOpen, 0, false);
    const auto end = std::chrono::steady_clock::now() + kMaxWait;
    while (!start.complete && std::chrono::steady_clock::now() < end) {
        takeEvents();
        if (!start.complete) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    start.complete = true;
    return start.link;
}

std::optional<bool> opensLinks() {
    const std::unique_ptr<const __CFString, decltype(&CFRelease)> program(
        LSCopyDefaultHandlerForURLScheme(kProtocol), &CFRelease);
    return program && CFStringCompare(program.get(), kLauncher, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
}

bool setOpensLinks(bool on) {
    return LSSetDefaultHandlerForURLScheme(kProtocol, on ? kLauncher : CFSTR("com.apple.ScreenSharing")) == noErr;
}

}  // namespace solidvnc::gui
