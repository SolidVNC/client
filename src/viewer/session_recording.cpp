// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/session_recording.h"

#include <stdexcept>
#include <utility>

#include "solidvnc/record/recording_file.h"

namespace solidvnc::viewer {
namespace {

/**
 * Get the area of a full picture.
 * @param size  The size of the picture.
 */
Rect fullArea(Size size) { return {0, 0, size.width, size.height}; }

}  // namespace

void SessionRecording::start(const std::string& path, const Framebuffer& picture, Failed failed) {
    const Size size = picture.size();
    if (size.width <= 0 || size.height <= 0) throw std::runtime_error("There is no picture to record.");
    const std::scoped_lock lock(mutex_);
    auto next = std::make_unique<Active>(size, name_);
    const Rect all[] = {fullArea(size)};
    next->screen.update(picture, all);
    next->recorder =
        std::make_unique<record::Recorder>(next->screen, record::createRecording(path), std::move(failed));
    active_ = std::move(next);
    useCursor();
}

bool SessionRecording::stop() {
    std::unique_ptr<Active> last;
    {
        const std::scoped_lock lock(mutex_);
        last = std::move(active_);
    }
    // The network thread must not wait for the disk, thus there is no lock here.
    if (last) last->recorder->stop();
    return last != nullptr;
}

bool SessionRecording::active() const {
    const std::scoped_lock lock(mutex_);
    return active_ != nullptr;
}

void SessionRecording::update(const Framebuffer& picture, const std::vector<Rect>& damage) {
    const std::scoped_lock lock(mutex_);
    if (!active_) return;
    const Size size = picture.size();
    if (active_->screen.layout().size == size) {
        active_->screen.update(picture, damage);
        return;
    }
    const Rect all[] = {fullArea(size)};
    active_->screen.resize(size);
    active_->screen.update(picture, all);
}

void SessionRecording::setName(const std::string& name) {
    const std::scoped_lock lock(mutex_);
    name_ = name;
    if (active_) active_->screen.setName(name);
}

void SessionRecording::setCursor(const CursorImage& cursor) {
    const std::scoped_lock lock(mutex_);
    cursor_ = cursor;
    if (active_) useCursor();
}

void SessionRecording::useCursor() {
    try {
        active_->screen.setCursor(cursor_);
    } catch (const std::invalid_argument&) {
        // A very large pointer is not in the recording.
    }
}

void SessionRecording::addSound(const SoundFormat& format, std::span<const std::int16_t> samples) {
    const std::scoped_lock lock(mutex_);
    if (active_) active_->recorder->addSound(format, samples);
}

void SessionRecording::addChat(const std::string& text, const std::string& sender) {
    const std::scoped_lock lock(mutex_);
    if (active_) active_->recorder->addChat(text, sender);
}

}  // namespace solidvnc::viewer
