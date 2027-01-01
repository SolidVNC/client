// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "viewer/command_line.h"

namespace solidvnc::viewer {

class ConsoleViewer;

/** One step that the command-line viewer does after it connects. */
class Action {
public:
    virtual ~Action() = default;

    /**
     * Do the step.
     * @param viewer  The viewer with a connection.
     */
    virtual void run(ConsoleViewer& viewer) const = 0;
};

/** The command line of the command-line viewer. */
class ConsoleCommandLine final : public CommandLine {
public:
    using CommandLine::CommandLine;

    /** Get the steps in the sequence of the command line. */
    const std::vector<std::unique_ptr<Action>>& actions() const noexcept { return actions_; }

    /** Get the maximum time to connect, or to wait for a stable picture. */
    std::chrono::milliseconds timeout() const noexcept { return timeout_; }

    /** Tell if the program accepts a new server without a question. */
    bool acceptNew() const noexcept { return acceptNew_; }

    /** Get the directory for the files of the Group Policy editor. Empty: do not make them. */
    const std::string& policyFiles() const noexcept { return policyFiles_; }

    /** Get the directory for files from the other computer. Empty: refuse them. */
    const std::string& saveFiles() const noexcept { return saveFiles_; }

    /**
     * Get the gateway for a computer with a code.
     * @param saved  The gateway in the settings. Its access key does not go to a different gateway.
     */
    GatewaySettings gateway(const GatewaySettings& saved) const;

    /** Get the help text for the options of this class. */
    static std::string actionHelp();

protected:
    bool readOption(std::string_view name, Value& value) override;

private:
    std::vector<std::unique_ptr<Action>> actions_;
    bool acceptNew_ = false;
    std::string saveFiles_;
    std::string policyFiles_;
    std::string gateway_;
    std::chrono::milliseconds timeout_ = std::chrono::seconds(30);
};

}  // namespace solidvnc::viewer
