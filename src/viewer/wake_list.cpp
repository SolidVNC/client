// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/wake_list.h"

#include <algorithm>
#include <map>
#include <string_view>

#include "solidvnc/base/files.h"
#include "viewer/server_trust.h"
#include "viewer/text_lines.h"

namespace solidvnc::viewer {
namespace {

/** The cards of each computer. The key comes from serverName(). */
using Computers = std::map<std::string, std::vector<NetworkCard>, std::less<>>;

/**
 * Read the cards of one computer.
 * @param text  The cards with a comma between them. The function ignores a card that is not correct.
 */
std::vector<NetworkCard> parseCards(std::string_view text) {
    std::vector<NetworkCard> cards;
    while (!text.empty() && cards.size() < kMaxNetworkCards) {
        const std::size_t end = std::min(text.find(','), text.size());
        if (const auto card = parseNetworkCard(trim(text.substr(0, end)))) cards.push_back(*card);
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return cards;
}

/**
 * Read the file. The program can learn the cards again, thus a damaged line is not an error.
 * @param path  The path of the file.
 */
Computers load(const std::string& path) {
    Computers computers;
    const auto text = path.empty() ? std::nullopt : readFile(path);
    if (!text) return computers;
    forEachLine(*text, [&](std::string_view line) {
        const std::size_t equals = line.find('=');
        if (equals == std::string_view::npos) return;
        auto cards = parseCards(line.substr(equals + 1));
        if (!cards.empty()) computers[std::string(trim(line.substr(0, equals)))] = std::move(cards);
    });
    return computers;
}

}  // namespace

std::vector<NetworkCard> WakeList::cards(const Endpoint& server) const {
    const Computers computers = load(path_);
    const auto found = computers.find(serverName(server));
    return found == computers.end() ? std::vector<NetworkCard>{} : found->second;
}

void WakeList::remember(const Endpoint& server, const std::vector<NetworkCard>& cards) const {
    if (path_.empty()) return;
    // A different window can change the file, thus read it each time.
    Computers computers = load(path_);
    const std::string name = serverName(server);
    const auto old = computers.find(name);
    if (old == computers.end() ? cards.empty() : old->second == cards) return;
    if (cards.empty()) computers.erase(old);
    else computers[name] = cards;

    std::string text;
    for (const auto& [computer, list] : computers) {
        text += computer + " = ";
        for (std::size_t i = 0; i < list.size(); ++i) text += (i == 0 ? "" : ", ") + formatNetworkCard(list[i]);
        text += "\n";
    }
    writeFile(path_, text);
}

std::string wakeListPath() { return joinPath(settingsDirectory(), "wake-list.txt"); }

}  // namespace solidvnc::viewer
