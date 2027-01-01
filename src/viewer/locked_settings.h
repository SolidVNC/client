// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The settings that the administrator of an organization locks.
#pragma once

#include <map>
#include <string>
#include <string_view>

#include "solidvnc/policy/policy.h"
#include "solidvnc/policy/template.h"
#include "viewer/gateway.h"
#include "viewer/options.h"

namespace solidvnc::viewer {

/**
 * The settings that the user cannot change.
 *
 * These can be all options of optionTable(), and "gateway". They win over the
 * saved settings, the command line, the saved computers and the files.
 */
class LockedSettings {
public:
    /** The name of the policy for the address of the gateway. */
    static constexpr std::string_view kGateway = "gateway";

    /**
     * Use a policy.
     * @param policy  The policy. An empty one locks nothing.
     * @throws policy::PolicyError  The policy has an unknown name or a wrong value.
     */
    explicit LockedSettings(const policy::Policy& policy = {});

    /**
     * Get the settings that the administrator locked on this computer.
     * @throws policy::PolicyError  The policy is not correct. Do not continue without it.
     */
    static LockedSettings ofThisComputer();

    /**
     * Tell if the administrator locked a setting.
     * @param name  The name of an option, or kGateway.
     */
    bool has(std::string_view name) const;

    /**
     * Put the locked values in the settings of a connection.
     * @param options  The settings.
     */
    void apply(ViewerOptions& options) const;

    /**
     * Put the locked address in the settings of the gateway. If this changes
     * the address, the access key goes away, because it is for a different gateway.
     * @param gateway  The settings.
     */
    void apply(GatewaySettings& gateway) const;

private:
    std::map<const OptionInfo*, std::string> options_;
    std::string gateway_;  ///< Empty if the user can select it.
};

/** Make the files that the Group Policy editor of Windows needs for these settings. */
policy::Template makePolicyTemplate();

}  // namespace solidvnc::viewer
