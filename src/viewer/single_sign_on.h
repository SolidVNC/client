// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <memory>
#include <mutex>
#include <string>

#include "solidvnc/base/session.h"
#include "solidvnc/sso/http.h"

namespace solidvnc::viewer {

/** Makes the tokens for a sign-in without a password. The tests have a different class. */
class SingleSignOn {
public:
    virtual ~SingleSignOn() = default;

    /**
     * Get a Kerberos ticket of the user of this computer. The function can wait for the network.
     * @param host     The name of the server, as the user typed it.
     * @param binding  CredentialRequest::binding.
     * @return The tokens, or null if there is no ticket.
     */
    virtual std::shared_ptr<TokenExchange> kerberosTokens(const std::string& host, const SignInBinding& binding);

    /** Get the client for web requests, or null if this computer has none. */
    virtual sso::HttpClient* http();

private:
    std::once_flag once_;
    std::unique_ptr<sso::HttpClient> http_;
};

/**
 * Get the name of an account service to show to the user.
 * @param issuer  TokenMethod::issuer.
 * @return The name of the computer, for example "accounts.google.com". It is
 *         empty if the address is not safe or not clear. Then do not use the service.
 */
std::string serviceName(const std::string& issuer);

}  // namespace solidvnc::viewer
