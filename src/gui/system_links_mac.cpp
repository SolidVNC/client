// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The functions of system_links.h for macOS. Do not
// use MFC here, because its Win32 layer and macOS have functions with the same
// names.
#include "gui/system_links.h"

#include <CoreServices/CoreServices.h>
#if __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ < 1050
#include <ApplicationServices/ApplicationServices.h>  // The Apple events of Mac OS X 10.4.
#endif

#include <chrono>
#include <memory>
#include <string_view>
#include <thread>
#include <utility>

#include "gui/process.h"
#include "viewer/server_link.h"

// Some header files have 32-bit sizes for these two functions, but macOS uses
// 64-bit sizes. Thus declare them here, with the types of the Apple SDK.
extern "C" {
/** Get the number of items in a list. */
OSErr countItems(const AEDescList* list, long* count) __asm("_AECountItems");
/** Copy an item from a list. The first item has the number 1. */
OSErr copyItem(const AEDescList* list, long number, DescType wanted, AEKeyword* keyword, DescType* type, void* data,
               long maximum, long* size) __asm("_AEGetNthPtr");
}

namespace solidvnc::gui {
namespace {

/** The maximum time to wait for the first event. */
constexpr std::chrono::milliseconds kMaxWait(1000);

/** The event for a link. Its class has the same value. */
constexpr AEEventID kGetLink = 'GURL';

/** The space for a link, or for the address of a file. Longer ones are not correct. */
constexpr std::size_t kMaxText = 4096;

/**
 * What macOS told the program at its start. The functions for the events use
 * this variable, because their parameter does not have the same type in all
 * versions of the header file.
 */
struct {
    bool complete = false;  ///< The first event is here.
    std::vector<std::string> arguments;
} start;

/** Releases an object of macOS. */
struct Releaser {
    void operator()(CFTypeRef object) const noexcept { CFRelease(object); }
};

/**
 * Use the arguments for this program if it only started. If not, start a new one.
 * @param arguments  The arguments.
 * @return The error code for macOS.
 */
OSErr use(std::vector<std::string> arguments) {
    if (start.complete) return startProgram(arguments) ? OSErr{noErr} : OSErr{errAEEventFailed};
    start.arguments = std::move(arguments);
    start.complete = true;
    return noErr;
}

/**
 * Get a link from macOS.
 * @param event  Contains the link.
 * @return The error code for macOS.
 */
OSErr onLink(const AppleEvent* event, AppleEvent*, SInt32) {
    char text[kMaxText];
    DescType type = 0;
    Size size = 0;
    const OSErr error =
        AEGetParamPtr(const_cast<AppleEvent*>(event), keyDirectObject, typeUTF8Text, &type, text, sizeof text, &size);
    if (error != noErr) return error;
    if (size > static_cast<Size>(sizeof text)) return errAECoercionFail;
    return use({std::string(viewer::kLinkArgument), std::string(text, static_cast<std::size_t>(size))});
}

/**
 * Get the path of a file from its address, for example "file:///Users/sam/office.svr".
 * @param address  The address as UTF-8 text.
 * @return The path, or an empty text if the address is not correct.
 */
std::string pathOf(std::string_view address) {
    const std::unique_ptr<const __CFURL, Releaser> url(
        CFURLCreateWithBytes(nullptr, reinterpret_cast<const UInt8*>(address.data()),
                             static_cast<CFIndex>(address.size()), kCFStringEncodingUTF8, nullptr));
    UInt8 path[kMaxText];
    if (!url || !CFURLGetFileSystemRepresentation(url.get(), true, path, sizeof path)) return {};
    return reinterpret_cast<const char*>(path);
}

/**
 * Get files from macOS, for example after a double click. Each one has its own program.
 * @param event  Contains the list of the files.
 * @return The error code for macOS.
 */
OSErr onFiles(const AppleEvent* event, AppleEvent*, SInt32) {
    AEDescList files{};
    OSErr error = AEGetParamDesc(const_cast<AppleEvent*>(event), keyDirectObject, typeAEList, &files);
    if (error != noErr) return error;
    long count = 0;
    error = countItems(&files, &count);
    for (long i = 1; i <= count && error == noErr; ++i) {
        char text[kMaxText];
        AEKeyword keyword = 0;
        DescType type = 0;
        long size = 0;
        error = copyItem(&files, i, typeFileURL, &keyword, &type, text, sizeof text, &size);
        if (error == noErr && size > static_cast<long>(sizeof text)) error = errAECoercionFail;
        if (error != noErr) break;
        std::string path = pathOf({text, static_cast<std::size_t>(size)});
        error = path.empty() ? static_cast<OSErr>(errAECoercionFail) : use({std::move(path)});
    }
    AEDisposeDesc(&files);
    return error;
}

/** The protocol of the links. */
const CFStringRef kProtocol = CFSTR("vnc");

/** The quick launcher, which opens the links. packaging/macos/build.sh has the same name. */
const CFStringRef kLauncher = CFSTR("io.github.solidvnc.launcher");

/** Learn that the user started the program without a link or a file. */
OSErr onOpen(const AppleEvent*, AppleEvent*, SInt32) {
    start.complete = true;
    return noErr;
}

}  // namespace

std::vector<std::string> receiveArguments(const std::function<void()>& takeEvents) {
    AEInstallEventHandler(kGetLink, kGetLink, onLink, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenDocuments, onFiles, 0, false);
    AEInstallEventHandler(kCoreEventClass, kAEOpenApplication, onOpen, 0, false);
    const auto end = std::chrono::steady_clock::now() + kMaxWait;
    while (!start.complete && std::chrono::steady_clock::now() < end) {
        takeEvents();
        if (!start.complete) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    start.complete = true;
    return std::move(start.arguments);
}

std::optional<bool> opensLinks() {
    const std::unique_ptr<const __CFString, Releaser> program(LSCopyDefaultHandlerForURLScheme(kProtocol));
    return program && CFStringCompare(program.get(), kLauncher, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
}

bool setOpensLinks(bool on) {
    return LSSetDefaultHandlerForURLScheme(kProtocol, on ? kLauncher : CFSTR("com.apple.ScreenSharing")) == noErr;
}

}  // namespace solidvnc::gui
