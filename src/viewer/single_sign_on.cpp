// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/single_sign_on.h"

#include <algorithm>
#include <string_view>

#include "solidvnc/sso/kerberos.h"

namespace solidvnc::viewer {

std::shared_ptr<TokenExchange> SingleSignOn::kerberosTokens(const std::string& host, const SignInBinding& binding) {
    return sso::makeKerberosTokens(host, binding);
}

sso::HttpClient* SingleSignOn::http() {
    std::call_once(once_, [this] { http_ = sso::makeHttpClient(); });
    return http_.get();
}

std::string serviceName(const std::string& issuer) {
    constexpr std::string_view kStart = "https://";
    constexpr std::string_view kPermitted = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-.:";
    if (!issuer.starts_with(kStart)) return {};
    const std::string_view name = std::string_view(issuer).substr(kStart.size());
    const std::string_view host = name.substr(0, name.find('/'));
    // Other characters can hide the real computer, for example "https://bank.example@other.example".
    if (host.find_first_not_of(kPermitted) != std::string_view::npos) return {};
    return std::string(host);
}

}  // namespace solidvnc::viewer
