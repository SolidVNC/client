// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "viewer/computer_list.h"
#include "viewer/connection_file.h"

namespace solidvnc::viewer {

/**
 * Write one argument in the form that a program for Windows expects in its
 * command line.
 * @param argument  The argument. It can contain spaces and quotation marks.
 */
std::string quoteArgument(std::string_view argument);

/**
 * Reads the command line of a SolidVNC program.
 *
 * This class knows the address and the options of a connection. A program
 * with more options derives a class and overrides readOption().
 */
class CommandLine {
public:
    /**
     * Start with the saved settings.
     * @param defaults   The settings that the command line can change.
     * @param computers  The saved computers, or null. The user can give their names.
     */
    explicit CommandLine(const ViewerOptions& defaults, const ComputerList* computers = nullptr)
        : computers_(computers) {
        connection_.options = defaults;
    }
    virtual ~CommandLine() = default;

    /**
     * Read all of the arguments.
     * @param arguments  The UTF-8 arguments, without the program name.
     * @throws OptionError  An argument is not correct.
     */
    void parse(const std::vector<std::string>& arguments);

    /** Get the connection. The address is empty if the command line has none. */
    const SavedConnection& connection() const noexcept { return connection_; }

    /** Tell if the user asked for the help text. */
    bool helpWanted() const noexcept { return help_; }

    /** Tell if the user asked for the version. */
    bool versionWanted() const noexcept { return version_; }

    /**
     * Make one line of a help text.
     * @param name   The option name without the hyphens.
     * @param value  The text after the name, for example " FILE".
     * @param help   The description.
     */
    static std::string helpLine(std::string_view name, std::string_view value, std::string_view help);

    /** Get the lines of the help text for the connection options. */
    static std::string optionHelp();

protected:
    /** Gives the value of an option to readOption(). */
    class Value {
    public:
        /**
         * Keep the position in the command line.
         * @param name       The name of the option, for messages.
         * @param attached   The text after the = character, if there is one.
         * @param arguments  All of the arguments.
         * @param next       The index of the next argument.
         */
        Value(std::string_view name, std::optional<std::string> attached,
              const std::vector<std::string>& arguments, std::size_t& next)
            : name_(name), attached_(std::move(attached)), arguments_(arguments), next_(next) {}

        /** Get the text after the = character, or nothing. */
        const std::optional<std::string>& attached() const noexcept { return attached_; }

        /**
         * Get the text after the = character, or else the next argument.
         * @throws OptionError  There is no value.
         */
        std::string required();

    private:
        std::string_view name_;
        std::optional<std::string> attached_;
        const std::vector<std::string>& arguments_;
        std::size_t& next_;
    };

    /**
     * Read one option.
     * @param name   The name without the hyphens.
     * @param value  Gives the value.
     * @return False if the option is not known.
     */
    virtual bool readOption(std::string_view name, Value& value);

private:
    /**
     * Use an argument that is not an option.
     * @param argument  The name of a saved computer, an address, or the path of a
     *     connection file or a recording.
     */
    void readTarget(const std::string& argument);

    const ComputerList* computers_;
    SavedConnection connection_;
    std::vector<std::pair<const OptionInfo*, std::string>> overrides_;
    bool wake_ = false;
    bool help_ = false;
    bool version_ = false;
};

}  // namespace solidvnc::viewer
