// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "solidvnc_server.h"

#include <algorithm>
#include <chrono>
#include <span>
#include <utility>
#include <vector>

#include "screens.h"
#include "solidvnc/files/local_files.h"

namespace solidvnc::test {

SolidVncServer::SolidVncServer(Size size, Feature features, std::string directory, SignInRules rules)
    : screen_(size, "test computer"), features_(features), rules_(std::move(rules)),
      credentials_(tls::Credentials::generate("test")), listener_({"127.0.0.1", 0}),
      files_(std::make_unique<LocalFiles>(std::move(directory)), *this), thread_([this] {
          for (int i = 0; i < rules_.connections; ++i) {
              std::unique_ptr<Stream> stream;
              if (rules_.accept) stream = rules_.accept();
              else stream = listener_.accept();
              if (stream) serve(std::move(stream));
          }
          const std::scoped_lock lock(mutex_);
          ended_ = true;
          changed_.notify_all();
      }) {
    const Rect all[] = {{0, 0, size.width, size.height}};
    screen_.update(blockScreen(size, 5, 1), all);
}

void SolidVncServer::serve(std::unique_ptr<Stream> stream) {
    rfb::ServerOptions options;
    options.features = features_;
    options.acceptUserName = rules_.password;
    options.acceptNoPassword = !rules_.decide;
    options.tokens = rules_.tokens;
    options.video = rules_.video;
    {
        const std::scoped_lock lock(mutex_);
        session_ = std::make_unique<rfb::ServerSession>(std::move(stream), screen_, credentials_, *this, options);
        joinFiles(files_, session_->files(), "the client", true);
        session_->setNetworkCards(rules_.cards);
        changed_.notify_all();
    }
    session_->run();
    leaveFiles();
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

void SolidVncServer::print(const std::string& path, PrintJob job) {
    if (session() != nullptr) files_.send(filePeer(), {.path = path, .name = {}, .print = std::move(job)});
}

Printer SolidVncServer::waitForPrinter() {
    std::unique_lock lock(mutex_);
    changed_.wait_for(lock, std::chrono::seconds(20), [&] { return !printer_.name.empty(); });
    return printer_;
}

void SolidVncServer::onPrinterChanged(const Printer& printer) {
    FileExchangeEvents::onPrinterChanged(printer);
    const std::scoped_lock lock(mutex_);
    printer_ = printer;
    changed_.notify_all();
}

bool SolidVncServer::sendSound(const SoundFormat& format, std::span<const std::int16_t> samples) {
    rfb::ServerSession* const target = session();
    return target != nullptr && target->sendSound(format, samples);
}

void SolidVncServer::permit(Feature features) {
    if (rfb::ServerSession* const target = session()) target->permit(features);
}

void SolidVncServer::fill(Pixel color) {
    const Size size = screen_.layout().size;
    const std::vector<Pixel> pixels(static_cast<std::size_t>(size.width) * static_cast<std::size_t>(size.height), color);
    const Rect all[] = {{0, 0, size.width, size.height}};
    screen_.update(pixels.data(), size.width, all);
}

void SolidVncServer::playVideo(const Framebuffer& picture, int count) {
    const Size size = picture.size();
    const Rect center{size.width / 4, size.height / 4, size.width / 2, size.height / 2};
    Framebuffer frame = picture;
    for (int i = 0; i < count; ++i) {
        for (int y = center.y; y < center.y + center.height; ++y) {
            std::copy_n(picture.row(y) + i * 2 % center.width, center.width, frame.row(y) + center.x);
        }
        screen_.update(frame, std::span(&center, 1));
        std::this_thread::sleep_for(std::chrono::milliseconds(33));
    }
    const Rect all[] = {{0, 0, size.width, size.height}};
    screen_.update(picture, all);
}

void SolidVncServer::announceRecording(bool on) {
    if (rfb::ServerSession* const target = session()) target->announceRecording(on);
}

bool SolidVncServer::waitForRecording(bool on) {
    std::unique_lock lock(mutex_);
    return changed_.wait_for(lock, std::chrono::seconds(20), [&] { return clientRecords_ == on; });
}

void SolidVncServer::onRecordingChanged(bool on) {
    const std::scoped_lock lock(mutex_);
    clientRecords_ = on;
    changed_.notify_all();
}

void SolidVncServer::wait() {
    std::unique_lock lock(mutex_);
    changed_.wait(lock, [this] { return ended_; });
}

void SolidVncServer::onChat(const std::string& text, const std::string&) { session_->sendChat("Answer: " + text); }

}  // namespace solidvnc::test
