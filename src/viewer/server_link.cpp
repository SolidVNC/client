// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/server_link.h"

#include <algorithm>
#include <charconv>
#include <stdexcept>

#include "viewer/unicode.h"

namespace solidvnc::viewer {
namespace {

/** The maximum length of the name of a computer in DNS. */
constexpr std::size_t kMaxHost = 253;

/** Stop because the link is not correct. */
[[noreturn]] void refuse() {
    throw std::invalid_argument("The link is not correct. Ask its author for the address of the computer.");
}

/**
 * Tell if all characters of a text are in a list.
 * @param text  The text.
 * @param list  The permitted characters.
 */
bool hasOnly(std::string_view text, std::string_view list) {
    return !text.empty() && text.find_first_not_of(list) == std::string_view::npos;
}

/**
 * Find the computer in the form that Microsoft uses for links:
 * "full%20address=s:office-pc:3389&audiomode=i:2".
 * @param text  The link without "rdp://".
 * @return The text of the computer, or nothing if the link does not have this form.
 */
std::optional<std::string_view> findFullAddress(std::string_view text) {
    constexpr std::string_view kName = "full%20address=s:";
    while (!text.empty()) {
        const std::string_view part = text.substr(0, text.find('&'));
        if (foldCase(part.substr(0, kName.size())) == kName) return part.substr(kName.size());
        text.remove_prefix(std::min(part.size() + 1, text.size()));
    }
    return std::nullopt;
}

/**
 * Divide "host:port" into its parts, and examine them.
 * @param text  The text. An IPv6 address is in brackets.
 * @param port  The port if the text has none.
 */
Endpoint readEndpoint(std::string_view text, std::uint16_t port) {
    constexpr std::string_view kHost = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_";
    const bool brackets = text.starts_with('[');
    const std::size_t end = brackets ? text.find(']') : std::min(text.find(':'), text.size());
    if (end == std::string_view::npos) refuse();
    const std::string_view host = brackets ? text.substr(1, end - 1) : text.substr(0, end);
    if (!hasOnly(host, brackets ? "0123456789abcdefABCDEF:." : kHost)) refuse();
    if (host.size() > kMaxHost || host.front() == '-') refuse();

    std::string_view rest = text.substr(brackets ? end + 1 : end);
    if (!rest.empty() && rest.front() != ':') refuse();
    if (rest.size() > 1) {
        rest.remove_prefix(1);
        const auto [stop, error] = std::from_chars(rest.data(), rest.data() + rest.size(), port);
        if (error != std::errc{} || stop != rest.data() + rest.size() || port == 0) refuse();
    }
    return {std::string(host), port};
}

}  // namespace

ServerAddress parseLink(std::string_view link) {
    const std::size_t start = link.find("://");
    if (start == std::string_view::npos) refuse();
    // The program knows these protocols. A wrong one gives a message.
    ServerAddress result = parseServerAddress(std::string(link.substr(0, start + 3)) + "localhost");
    std::string_view rest = link.substr(start + 3);

    std::optional<std::string_view> computer;
    if (result.protocol == Protocol::Rdp) computer = findFullAddress(rest);
    if (!computer) {
        computer = rest.substr(0, rest.find_first_of("/?#"));
        // Remove a user name and a password.
        const std::size_t at = computer->rfind('@');
        if (at != std::string_view::npos) computer->remove_prefix(at + 1);
    }
    result.endpoint = readEndpoint(*computer, result.endpoint.port);
    return result;
}

std::optional<std::string> linkFromArguments(const std::vector<std::string>& arguments) {
    if (arguments.empty() || arguments.front() != kLinkArgument) return std::nullopt;
    if (arguments.size() != 2) refuse();
    return arguments[1];
}

}  // namespace solidvnc::viewer
