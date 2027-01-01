// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
// The sound device of Linux. PipeWire and PulseAudio also supply it to the
// programs that use ALSA. The program loads the library while it runs, thus it
// also operates on a computer without ALSA.
#include <dlfcn.h>

#include "viewer/sound_output.h"

namespace solidvnc::viewer {
namespace {

// From the public interface of ALSA.
constexpr int kPlayback = 0;
constexpr int kNoWait = 1;
constexpr int kSigned16LittleEndian = 2;
constexpr int kInterleaved = 3;
constexpr int kPrepared = 2;
struct Pcm;

/** The functions of ALSA. */
struct Alsa {
    int (*open)(Pcm**, const char*, int, int);
    int (*close)(Pcm*);
    int (*setParameters)(Pcm*, int, int, unsigned, unsigned, int, unsigned);
    long (*write)(Pcm*, const void*, unsigned long);
    int (*delay)(Pcm*, long*);
    int (*recover)(Pcm*, int, int);
    int (*state)(Pcm*);
    int (*start)(Pcm*);
    int (*setErrorHandler)(void (*)(const char*, int, const char*, int, const char*, ...));
};

/** Ignore a message. ALSA usually writes its messages to the terminal. */
void ignoreMessage(const char*, int, const char*, int, const char*, ...) {}

/** Load ALSA one time, and keep it. The result is null if the computer does not have it. */
const Alsa* loadAlsa() {
    static const Alsa* const loaded = []() -> const Alsa* {
        void* const library = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);
        if (library == nullptr) return nullptr;
        static Alsa alsa{};
        const auto load = [library](auto& function, const char* name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(dlsym(library, name));
            return function != nullptr;
        };
        const bool complete =
            load(alsa.open, "snd_pcm_open") && load(alsa.close, "snd_pcm_close") &&
            load(alsa.setParameters, "snd_pcm_set_params") && load(alsa.write, "snd_pcm_writei") &&
            load(alsa.delay, "snd_pcm_delay") && load(alsa.recover, "snd_pcm_recover") &&
            load(alsa.state, "snd_pcm_state") && load(alsa.start, "snd_pcm_start") &&
            load(alsa.setErrorHandler, "snd_lib_error_set_handler");
        if (!complete) return nullptr;
        alsa.setErrorHandler(ignoreMessage);
        return &alsa;
    }();
    return loaded;
}

/** Plays sound with ALSA. */
class AlsaOutput final : public SoundOutput {
public:
    /**
     * Keep the functions.
     * @param alsa  The functions of ALSA.
     */
    explicit AlsaOutput(const Alsa& alsa) : alsa_(alsa) {}
    ~AlsaOutput() override { close(); }

protected:
    bool open(const SoundFormat& format) override {
        channels_ = static_cast<std::size_t>(format.channels);
        if (alsa_.open(&device_, "default", kPlayback, kNoWait) < 0) {
            device_ = nullptr;
            return false;
        }
        constexpr unsigned kBuffer = 2 * kMaxMilliseconds * 1000;  // In microseconds.
        if (alsa_.setParameters(device_, kSigned16LittleEndian, kInterleaved, static_cast<unsigned>(format.channels),
                                static_cast<unsigned>(format.rate), 1, kBuffer) >= 0) {
            return true;
        }
        close();
        return false;
    }

    void close() noexcept override {
        if (device_ != nullptr) alsa_.close(device_);
        device_ = nullptr;
    }

    std::size_t waiting() override {
        long count = 0;
        const int error = alsa_.delay(device_, &count);
        if (error < 0) {
            alsa_.recover(device_, error, 1);  // The device had no more samples, and stopped.
            return 0;
        }
        return count > 0 ? static_cast<std::size_t>(count) : 0;
    }

    void write(std::span<const std::int16_t> samples) override {
        const unsigned long count = samples.size() / channels_;
        const long result = alsa_.write(device_, samples.data(), count);
        if (result < 0 && alsa_.recover(device_, static_cast<int>(result), 1) >= 0) {
            alsa_.write(device_, samples.data(), count);
        }
        // ALSA usually waits until its buffer is full.
        if (alsa_.state(device_) == kPrepared) alsa_.start(device_);
    }

private:
    const Alsa& alsa_;
    Pcm* device_ = nullptr;
    std::size_t channels_ = 1;
};

}  // namespace

std::unique_ptr<SoundOutput> makeSoundOutput() {
    const Alsa* const alsa = loadAlsa();
    if (alsa == nullptr) return nullptr;
    auto output = std::make_unique<AlsaOutput>(*alsa);
    if (!output->test()) return nullptr;
    return output;
}

}  // namespace solidvnc::viewer
