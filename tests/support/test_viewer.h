// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <doctest/doctest.h>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <variant>
#include <vector>

#include "viewer/viewer_connection.h"

namespace solidvnc::test {

/** A viewer that waits for events in the thread of the test. */
class TestViewer {
public:
    /**
     * Start to connect.
     * @param address  The address of the server.
     * @param options  The settings.
     * @param downloads  The directory for the received files.
     */
    explicit TestViewer(const std::string& address, const viewer::ViewerOptions& options = {},
                        std::string downloads = ".")
        : TestViewer(viewer::SavedConnection{address, options}, {.downloads = std::move(downloads), .printer = noPrinter}) {}

    /**
     * Start to connect.
     * @param target  The server or the recording.
     * @param parts   The parts of this computer. Without them, there is no printer.
     */
    explicit TestViewer(const viewer::SavedConnection& target, viewer::LocalParts parts = {.downloads = ".", .printer = noPrinter})
        : connection(target, viewer::ServerTrust(kTrustFile), [this] {
              const std::scoped_lock lock(mutex_);
              woken_ = true;
              changed_.notify_all();
          }, viewer::ViewerConnection::kUsualScreen, std::move(parts)) {}

    /** A computer without a printer. A test must not use the real one. */
    static std::unique_ptr<viewer::PrinterOutput> noPrinter() { return nullptr; }

    /** Accept the certificate of a new server. */
    void accept() {
        next<viewer::event::TrustNeeded>();
        connection.answerTrust(true);
    }

    ~TestViewer() { std::remove(kTrustFile); }

    /** Wait for the next event of a type. The other events before it go away. */
    template <class T>
    T next() {
        while (true) {
            for (; position_ < events_.size(); ++position_) {
                if (const auto* found = std::get_if<T>(&events_[position_])) {
                    ++position_;
                    return *found;
                }
            }
            sleep();
            events_ = connection.takeEvents();
            position_ = 0;
        }
    }

    /** Wait for damage in the picture. */
    std::vector<Rect> nextDamage() {
        while (true) {
            auto damage = connection.picture().takeDamage();
            if (!damage.empty()) return damage;
            sleep();
        }
    }

private:
    /** Receives the certificates that a test accepts. */
    static constexpr const char* kTrustFile = "known-servers-of-the-test.txt";

    /** Wait for the wake function. */
    void sleep() {
        std::unique_lock lock(mutex_);
        REQUIRE(changed_.wait_for(lock, std::chrono::seconds(20), [this] { return woken_; }));
        woken_ = false;
    }

    std::mutex mutex_;
    std::condition_variable changed_;
    bool woken_ = false;
    std::vector<viewer::Event> events_;
    std::size_t position_ = 0;

public:
    viewer::ViewerConnection connection;  ///< The last member, because its threads use the others.
};

}  // namespace solidvnc::test
