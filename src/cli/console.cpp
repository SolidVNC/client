// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "cli/console.h"

#include <cstdio>

#include "viewer/unicode.h"

#ifdef __MSDOS__
#include <conio.h>

#include "solidvnc/tls/random.h"
#endif
#ifdef _WIN32
#include <windows.h>

#include <io.h>
#ifdef UNICODE
#include <shellapi.h>
#endif
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace solidvnc::viewer {
namespace {

/** Hides the typed text during the life of the object. */
class HiddenInput {
public:
#ifdef _WIN32
    HiddenInput() : input_(GetStdHandle(STD_INPUT_HANDLE)) {
        GetConsoleMode(input_, &mode_);
        SetConsoleMode(input_, mode_ & ~static_cast<DWORD>(ENABLE_ECHO_INPUT));
    }
    ~HiddenInput() { SetConsoleMode(input_, mode_); }

private:
    HANDLE input_;
    DWORD mode_ = 0;
#else
    HiddenInput() {
        tcgetattr(STDIN_FILENO, &mode_);
        termios hidden = mode_;
        hidden.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &hidden);
    }
    ~HiddenInput() { tcsetattr(STDIN_FILENO, TCSAFLUSH, &mode_); }

private:
    termios mode_{};
#endif
public:
    HiddenInput(const HiddenInput&) = delete;
    HiddenInput& operator=(const HiddenInput&) = delete;
};

/** Read one line from the standard input. */
std::string readLine() {
    std::string line;
    for (int c = std::getchar(); c != EOF && c != '\n'; c = std::getchar()) {
        if (c != '\r') line.push_back(static_cast<char>(c));
    }
    return line;
}

}  // namespace

std::vector<std::string> consoleArguments(int count, char** values) {
    std::vector<std::string> result;
#if defined(_WIN32) && defined(UNICODE)
    // The arguments of main() have lost the characters that the code page does not have.
    static_cast<void>(values);
    LPWSTR* wide = CommandLineToArgvW(GetCommandLineW(), &count);
    for (int i = 1; i < count; ++i) result.push_back(wideToUtf8(wide[i]));
    LocalFree(wide);
#else
    for (int i = 1; i < count; ++i) result.emplace_back(values[i]);
#endif
    return result;
}

std::string printable(std::string_view text) {
    std::wstring wide = utf8ToWide(text);
    for (wchar_t& c : wide) {
        const bool control = c < 0x20 || (c >= 0x7F && c < 0xA0);
        if (control && c != L'\t' && c != L'\n') c = L'?';
    }
    return wideToUtf8(wide);
}

bool consoleIsInteractive() {
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(STDIN_FILENO) != 0;
#endif
}

std::string askConsole(const std::string& prompt, bool secret) {
    std::fputs(prompt.c_str(), stderr);
    std::fflush(stderr);
    if (!secret) return readLine();
    const HiddenInput hidden;
    std::string text = readLine();
    std::fputs("\n", stderr);
    return text;
}

void prepareRandomNumbers() {
#ifdef __MSDOS__
    if (tls::randomReady() || !consoleIsInteractive()) return;
    std::fputs("The encryption needs random numbers. This is necessary only one time.\n"
               "Push many different keys until the program continues.\n", stderr);
    while (!tls::randomReady()) {
        const double part = tls::addRandomEvent(static_cast<std::uint32_t>(getch()));
        std::fprintf(stderr, "\r%3d%%", static_cast<int>(part * 100));
    }
    std::fputs("\n", stderr);
#endif
}

}  // namespace solidvnc::viewer
