// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

#include "gateway.h"
#include "solidvnc/base/text.h"
#include "viewer/gateway.h"

namespace solidvnc::test {

/** A server computer that waits at a gateway. The two are on this computer. */
class GatewayComputer {
public:
    /**
     * Start the gateway, and wait at it.
     * @param accessKey  The key that the gateway asks for.
     */
    explicit GatewayComputer(const std::string& accessKey) : key_(accessKey) {
        gateway_.accessKey = toBase64Url({reinterpret_cast<const std::uint8_t*>(key_.data()), key_.size()});
        p2p::GatewayOptions options = gateway_.options();
        options.accessKey = key_;
        host_ = std::make_unique<p2p::GatewayHost>(std::move(options), p2p::createGatewaySecret(),
                                                   [this](const p2p::GatewayState& state) {
            const std::scoped_lock lock(mutex_);
            state_ = state;
            changed_.notify_all();
        });
        host_->useOneTimeCode(true);
    }

    /** Get the settings for a viewer. */
    viewer::GatewaySettings gateway() const {
        return {"127.0.0.1::" + std::to_string(gateway_.options().gateway.port), key_};
    }

    /** Wait for the one-time code. */
    std::string oneTimeCode() {
        std::unique_lock lock(mutex_);
        changed_.wait(lock, [this] { return !state_.oneTimeCode.empty(); });
        return p2p::formatGatewayCode(state_.oneTimeCode);
    }

    /** Get the permanent code. */
    static std::string permanentCode() { return p2p::formatGatewayCode(Gateway::kPermanentCode); }

    /** Wait for a client. The result is null after stop(). */
    std::unique_ptr<Stream> accept() { return host_->accept().connection; }

    /** End accept(). */
    void stop() { host_->stop(); }

private:
    const std::string key_;
    Gateway gateway_;
    std::mutex mutex_;
    std::condition_variable changed_;
    p2p::GatewayState state_;
    std::unique_ptr<p2p::GatewayHost> host_;  ///< The last member, because its thread uses the others.
};

}  // namespace solidvnc::test
