// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "solidvnc_server.h"

#include <utility>

#include "screens.h"
#include "solidvnc/files/local_files.h"

namespace solidvnc::test {

SolidVncServer::SolidVncServer(Size size, Feature features, std::string directory)
    : screen_(size, "test computer"), features_(features), credentials_(tls::Credentials::generate("test")),
      listener_({"127.0.0.1", 0}), files_(std::make_unique<LocalFiles>(std::move(directory)), *this),
      thread_([this] {
          auto stream = listener_.accept();
          if (stream) {
              rfb::ServerOptions options;
              options.features = features_;
              options.acceptUserName = false;
              options.acceptNoPassword = true;
              {
                  const std::scoped_lock lock(mutex_);
                  session_ = std::make_unique<rfb::ServerSession>(std::move(stream), screen_, credentials_, *this,
                                                                  options);
                  joinFiles(files_, session_->files(), "the client", true);
                  changed_.notify_all();
              }
              session_->run();
              leaveFiles();
          }
          const std::scoped_lock lock(mutex_);
          ended_ = true;
          changed_.notify_all();
      }) {
    const Rect all[] = {{0, 0, size.width, size.height}};
    screen_.update(blockScreen(size, 5, 1), all);
}

SolidVncServer::~SolidVncServer() {
    listener_.stop();
    {
        const std::scoped_lock lock(mutex_);
        if (session_) session_->stop();
    }
    thread_.join();
}

rfb::ServerSession* SolidVncServer::session() {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] { return session_ != nullptr || ended_; });
    return session_.get();
}

bool SolidVncServer::sendChat(const std::string& text, const std::string& sender) {
    rfb::ServerSession* const target = session();
    return target != nullptr && target->sendChat(text, sender);
}

void SolidVncServer::sendFiles(const std::string& path) {
    if (session() == nullptr) return;
    for (const FileToSend& file : filesToSend(path)) files_.send(filePeer(), file);
}

bool SolidVncServer::sendSound(const SoundFormat& format, std::span<const std::int16_t> samples) {
    rfb::ServerSession* const target = session();
    return target != nullptr && target->sendSound(format, samples);
}

void SolidVncServer::permit(Feature features) {
    if (rfb::ServerSession* const target = session()) target->permit(features);
}

void SolidVncServer::wait() {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] { return ended_; });
}

void SolidVncServer::onChat(const std::string& text, const std::string&) { session_->sendChat("Answer: " + text); }

}  // namespace solidvnc::test
