// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

#include "solidvnc/base/session.h"
#include "solidvnc/record/recorder.h"

namespace solidvnc::viewer {

/**
 * Records the session of the viewer to a file.
 *
 * The network thread tells the object about each change of the session, also
 * when there is no recording. Thus a recording can start at any time. All
 * functions are safe in all threads.
 */
class SessionRecording {
public:
    /** Tells that the recording ended because of an error. Refer to record::Recorder. */
    using Failed = std::function<void(const std::string& message)>;

    /**
     * Start to record.
     * @param path     The UTF-8 path of the new file.
     * @param picture  The picture at this time.
     * @param failed   The function for an error.
     * @throws std::runtime_error  The program cannot make the file. The message is for a person.
     */
    void start(const std::string& path, const Framebuffer& picture, Failed failed);

    /**
     * Write the end of the file. The function waits for the disk.
     * @return False if there was no recording.
     */
    bool stop();

    /** Tell if there is a recording. */
    bool active() const;

    /**
     * Add the changes of the picture.
     * @param picture  The full picture.
     * @param damage   The areas that changed.
     */
    void update(const Framebuffer& picture, const std::vector<Rect>& damage);

    /**
     * Change the name of the computer.
     * @param name  The UTF-8 name.
     */
    void setName(const std::string& name);

    /**
     * Change the shape of the mouse pointer.
     * @param cursor  The shape.
     */
    void setCursor(const CursorImage& cursor);

    /**
     * Add sound.
     * @param format   The format.
     * @param samples  The samples.
     */
    void addSound(const SoundFormat& format, std::span<const std::int16_t> samples);

    /**
     * Add a chat message.
     * @param text    The UTF-8 text.
     * @param sender  The UTF-8 name of the person who wrote it.
     */
    void addChat(const std::string& text, const std::string& sender);

private:
    /** The objects of one recording. */
    struct Active {
        rfb::ServerScreen screen;
        std::unique_ptr<record::Recorder> recorder;  ///< The last member, because it uses the screen.

        /**
         * Make the picture of the recording.
         * @param size  The size.
         * @param name  The name of the computer.
         */
        Active(Size size, const std::string& name) : screen(size, name) {}
    };

    /** Give the pointer to the screen of the recording. The caller has the lock. */
    void useCursor();

    mutable std::mutex mutex_;  ///< Protects all of the members.
    std::unique_ptr<Active> active_;
    std::string name_;
    CursorImage cursor_;
};

}  // namespace solidvnc::viewer
