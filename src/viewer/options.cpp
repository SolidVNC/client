// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/options.h"

#include <algorithm>
#include <array>
#include <utility>

#include "solidvnc/rfb/encodings.h"

namespace solidvnc::viewer {
namespace {

/** A list of names and their values. */
template <class T, std::size_t N>
using Names = std::array<std::pair<const char*, T>, N>;

constexpr Names<bool, 2> kSwitch{{{"yes", true}, {"no", false}}};

constexpr Names<ScaleMode, 3> kScaling{
    {{"fit", ScaleMode::Fit}, {"actual", ScaleMode::Actual}, {"resize", ScaleMode::Resize}}};

constexpr const char* kAutomatic = "auto";
constexpr Names<std::int32_t, 8> kEncodings{{{"zstd", rfb::encoding::kZstd},
                                             {"tight", rfb::encoding::kTight},
                                             {"zrle", rfb::encoding::kZrle},
                                             {"trle", rfb::encoding::kTrle},
                                             {"zlib", rfb::encoding::kZlib},
                                             {"hextile", rfb::encoding::kHextile},
                                             {"rre", rfb::encoding::kRre},
                                             {"raw", rfb::encoding::kRaw}}};

/**
 * Find a value by its name.
 * @param names  The list.
 * @param name   The name.
 * @throws OptionError  The list does not have the name.
 */
template <class T, std::size_t N>
T valueOf(const Names<T, N>& names, std::string_view name) {
    const auto found = std::find_if(names.begin(), names.end(),
                                    [&](const auto& entry) { return name == entry.first; });
    if (found != names.end()) return found->second;
    std::string message = "\"" + std::string(name) + "\" is not correct. Use";
    const char* separator = " ";
    for (const auto& entry : names) {
        message.append(separator).append(entry.first);
        separator = ", ";
    }
    throw OptionError(message + ".");
}

/**
 * Find a name by its value.
 * @param names  The list. It must have the value.
 * @param value  The value.
 */
template <class T, std::size_t N>
const char* nameOf(const Names<T, N>& names, T value) {
    return std::find_if(names.begin(), names.end(),
                        [&](const auto& entry) { return entry.second == value; })
        ->first;
}

/**
 * Get all of the names of a list.
 * @param names  The list.
 */
template <class T, std::size_t N>
std::vector<std::string> allNames(const Names<T, N>& names) {
    std::vector<std::string> result;
    for (const auto& entry : names) result.emplace_back(entry.first);
    return result;
}

/** Joins functions to one visitor for std::visit(). */
template <class... Functions>
struct Overloaded : Functions... {
    using Functions::operator()...;
};
template <class... Functions>
Overloaded(Functions...) -> Overloaded<Functions...>;

}  // namespace

const std::vector<OptionInfo>& optionTable() {
    static const std::vector<OptionInfo> table{
        {"view-only", &ViewerOptions::viewOnly, "Show the screen, but send no keys and no mouse"},
        {"shared", &ViewerOptions::shared, "Let other viewers stay connected"},
        {"full-screen", &ViewerOptions::fullScreen, "Start in full screen"},
        {"clipboard", &ViewerOptions::clipboard, "Share the clipboard text"},
        {"sound", &ViewerOptions::sound, "Play the sound of the other computer here"},
        {"video", &ViewerOptions::video, "Receive moving pictures of a SolidVNC server as H.264 video"},
        {"chat", &ViewerOptions::chat, "Permit messages to and from the person at a SolidVNC server"},
        {"files", &ViewerOptions::files, "Send files to a SolidVNC server, and receive files that you accept"},
        {"printing", &ViewerOptions::printing, "Let a SolidVNC server print on the usual printer of this computer"},
        {"single-sign-on", &ViewerOptions::singleSignOn,
         "Use the account of this computer if a SolidVNC server accepts it"},
        {"require-256-bit", &ViewerOptions::require256Bit,
         "Refuse a server without a certificate and 256-bit encryption"},
        {"preview", &ViewerOptions::preview, "Keep a small picture of the screen of a saved computer"},
        {"scaling", &ViewerOptions::scaling, "fit, actual, or resize (change the remote screen)"},
        {"encoding", &ViewerOptions::encoding,
         "auto, zstd (only SolidVNC servers), tight, zrle, trle, zlib, hextile, rre or raw"},
    };
    return table;
}

const OptionInfo* findOption(std::string_view name) {
    const auto& table = optionTable();
    const auto found = std::find_if(table.begin(), table.end(),
                                    [&](const OptionInfo& info) { return name == info.name; });
    return found == table.end() ? nullptr : &*found;
}

void setOption(ViewerOptions& options, const OptionInfo& info, std::string_view value) {
    try {
        std::visit(Overloaded{
                       [&](bool ViewerOptions::*member) { options.*member = valueOf(kSwitch, value); },
                       [&](ScaleMode ViewerOptions::*member) {
                           options.*member = valueOf(kScaling, value);
                       },
                       [&](std::string ViewerOptions::*member) {
                           encodingList(value);  // This call examines the name.
                           options.*member = value;
                       },
                   },
                   info.member);
    } catch (const OptionError& error) {
        throw OptionError("The option " + std::string(info.name) + ": " + error.what());
    }
}

std::string getOption(const ViewerOptions& options, const OptionInfo& info) {
    return std::visit(
        Overloaded{
            [&](bool ViewerOptions::*member) -> std::string {
                return nameOf(kSwitch, options.*member);
            },
            [&](ScaleMode ViewerOptions::*member) -> std::string {
                return nameOf(kScaling, options.*member);
            },
            [&](std::string ViewerOptions::*member) { return options.*member; },
        },
        info.member);
}

std::vector<std::string> optionValues(const OptionInfo& info) {
    return std::visit(Overloaded{
                          [](bool ViewerOptions::*) { return allNames(kSwitch); },
                          [](ScaleMode ViewerOptions::*) { return allNames(kScaling); },
                          [](std::string ViewerOptions::*) {
                              auto names = allNames(kEncodings);
                              names.insert(names.begin(), kAutomatic);
                              return names;
                          },
                      },
                      info.member);
}

std::vector<std::int32_t> encodingList(std::string_view name) {
    if (name == kAutomatic) return {};
    const std::int32_t number = valueOf(kEncodings, name);
    // CopyRect moves an area and has no pixels, thus it is always good to have.
    return {rfb::encoding::kCopyRect, number};
}

}  // namespace solidvnc::viewer
