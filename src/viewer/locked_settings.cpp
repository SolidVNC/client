// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/locked_settings.h"

#include <stdexcept>
#include <variant>
#include <vector>

namespace solidvnc::viewer {
namespace {

/**
 * Tell if an option is on or off.
 * @param info  The option.
 */
bool isSwitch(const OptionInfo& info) { return std::holds_alternative<bool ViewerOptions::*>(info.member); }

/**
 * Get the value of a policy as the options write it. A policy can have "on" and "off".
 * @param info   The option.
 * @param value  The value of the policy.
 */
std::string optionValue(const OptionInfo& info, const std::string& value) {
    if (isSwitch(info) && value == "on") return "yes";
    if (isSwitch(info) && value == "off") return "no";
    return value;
}

}  // namespace

LockedSettings::LockedSettings(const policy::Policy& policy) {
    for (const auto& [name, value] : policy.values()) {
        try {
            if (name == kGateway) {
                parseGatewayAddress(value);
                gateway_ = value;
                continue;
            }
            const OptionInfo* const info = findOption(name);
            if (info == nullptr) throw policy::PolicyError("The policy \"" + name + "\" is not known.");
            std::string text = optionValue(*info, value);
            ViewerOptions test;
            setOption(test, *info, text);
            options_.emplace(info, std::move(text));
        } catch (const std::invalid_argument& error) {
            throw policy::PolicyError("The policy \"" + name + "\" is not correct. " + error.what());
        }
    }
}

LockedSettings LockedSettings::ofThisComputer() {
    try {
        return LockedSettings(policy::systemPolicy(policy::Program::Client));
    } catch (const policy::PolicyError& error) {
        throw policy::PolicyError("SolidVNC cannot use the settings of your administrator. " + std::string(error.what()));
    }
}

bool LockedSettings::has(std::string_view name) const {
    return name == kGateway ? !gateway_.empty() : options_.contains(findOption(name));
}

void LockedSettings::apply(ViewerOptions& options) const {
    for (const auto& [info, value] : options_) setOption(options, *info, value);
}

void LockedSettings::apply(GatewaySettings& gateway) const {
    if (!gateway_.empty() && gateway.address != gateway_) gateway = {gateway_};
}

policy::Template makePolicyTemplate() {
    std::vector<policy::Setting> settings;
    for (const OptionInfo& info : optionTable()) {
        policy::Setting& setting = settings.emplace_back();
        setting.name = info.name;
        setting.help = info.help;
        setting.type = isSwitch(info) ? policy::ValueType::Switch : policy::ValueType::Choice;
        if (!isSwitch(info)) setting.choices = optionValues(info);
    }
    policy::Setting& gateway = settings.emplace_back();
    gateway.name = LockedSettings::kGateway;
    gateway.help = "The address of the gateway that finds a computer with a code";
    return policy::makeTemplate(policy::Program::Client, settings);
}

}  // namespace solidvnc::viewer
