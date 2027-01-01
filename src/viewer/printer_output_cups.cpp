// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
// The printers of Linux and macOS. The program loads the CUPS library while it
// runs, thus it also operates on a computer without CUPS.
#include <dlfcn.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <string_view>
#include <type_traits>

#include "solidvnc/base/disk_stream.h"
#include "solidvnc/base/files.h"
#include "viewer/page_pdf.h"
#include "viewer/printer_output.h"

namespace solidvnc::viewer {
namespace {

// From the public interface of CUPS 2.
constexpr unsigned long kColorPrinter = 0x0008;
constexpr unsigned long kTwoSidePrinter = 0x0010;
constexpr unsigned kDefaultMedia = 0;
struct Connection;
struct Details;
struct Option {
    char* name;
    char* value;
};
struct Destination {
    char* name;
    char* instance;
    int isDefault;
    int optionCount;
    Option* options;
};
/** The lengths are in 0.01 mm. */
struct Paper {
    char name[128];
    int width, length, bottom, left, right, top;
};

/** The functions of CUPS. */
struct Cups {
    Destination* (*getDestination)(Connection*, const char*, const char*);
    void (*freeDestinations)(int, Destination*);
    Details* (*copyDetails)(Connection*, Destination*);
    void (*freeDetails)(Details*);
    int (*getDefaultPaper)(Connection*, Destination*, Details*, unsigned, Paper*);
    const char* (*getOption)(const char*, int, Option*);
    int (*addOption)(const char*, const char*, int, Option**);
    void (*freeOptions)(int, Option*);
    int (*printFile)(Connection*, const char*, const char*, const char*, int, Option*);
    const char* (*lastError)();
};

/** Load CUPS one time, and keep it. The result is null if the computer does not have it. */
const Cups* loadCups() {
    static const Cups* const loaded = []() -> const Cups* {
#ifdef __APPLE__
        void* const library = dlopen("/usr/lib/libcups.2.dylib", RTLD_NOW | RTLD_LOCAL);
#else
        void* const library = dlopen("libcups.so.2", RTLD_NOW | RTLD_LOCAL);
#endif
        if (library == nullptr) return nullptr;
        static Cups cups{};
        const auto load = [library](auto& function, const char* name) {
            function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(dlsym(library, name));
            return function != nullptr;
        };
        const bool complete =
            load(cups.getDestination, "cupsGetNamedDest") && load(cups.freeDestinations, "cupsFreeDests") &&
            load(cups.copyDetails, "cupsCopyDestInfo") && load(cups.freeDetails, "cupsFreeDestInfo") &&
            load(cups.getDefaultPaper, "cupsGetDestMediaDefault") && load(cups.getOption, "cupsGetOption") &&
            load(cups.addOption, "cupsAddOption") && load(cups.freeOptions, "cupsFreeOptions") &&
            load(cups.printFile, "cupsPrintFile2") && load(cups.lastError, "cupsLastErrorString");
        return complete ? &cups : nullptr;
    }();
    return loaded;
}

/** The usual printer of the user. */
class CupsPrinter {
public:
    /**
     * Find the printer.
     * @param cups  The functions of CUPS.
     */
    explicit CupsPrinter(const Cups& cups) : cups_(cups), printer_(cups.getDestination(nullptr, nullptr, nullptr)) {
        // CUPS makes the queue of a printer in the network only when a program asks for its properties.
        if (printer_ != nullptr) details_ = cups.copyDetails(nullptr, printer_);
    }
    ~CupsPrinter() {
        if (details_ != nullptr) cups_.freeDetails(details_);
        if (printer_ != nullptr) cups_.freeDestinations(1, printer_);
    }
    CupsPrinter(const CupsPrinter&) = delete;
    CupsPrinter& operator=(const CupsPrinter&) = delete;

    /** Get the properties. */
    Printer describe() const {
        Printer result;
        if (printer_ == nullptr) return result;
        result.name = std::string_view(printer_->name).substr(0, kMaxPrinterName);
        result.pdf = true;  // The filters of CUPS read the file, with a different account than that of the user.
        if (const char* const type = option("printer-type")) {
            const unsigned long flags = std::strtoul(type, nullptr, 10);
            result.color = (flags & kColorPrinter) != 0;
            result.twoSides = (flags & kTwoSidePrinter) != 0;
        }
        Paper paper{};
        if (details_ != nullptr &&
            cups_.getDefaultPaper(nullptr, printer_, details_, kDefaultMedia, &paper) != 0 && paper.width > 0 &&
            paper.length > 0) {
            result.paperWidth = paper.width / 10;
            result.paperHeight = paper.length / 10;
        }
        return result;
    }

    /**
     * Print a PDF file. Refer to PrinterOutput::print().
     */
    void print(const std::string& path, const PrintJob& job) const {
        if (printer_ == nullptr) throw std::runtime_error("This computer has no usual printer.");
        Option* options = nullptr;
        int count = 0;
        const auto add = [&](const char* name, const char* value) {
            count = cups_.addOption(name, value, count, &options);
        };
        // The settings of the user for this printer come first.
        for (int i = 0; i < printer_->optionCount; ++i) add(printer_->options[i].name, printer_->options[i].value);
        constexpr std::array kSides{"one-sided", "two-sided-long-edge", "two-sided-short-edge"};
        add("sides", kSides[static_cast<std::size_t>(job.sides)]);
        add("copies", std::to_string(job.copies).c_str());
        add("print-scaling", "auto-fit");  // Make a page smaller if the paper is too small.
        if (!job.color) add("print-color-mode", "monochrome");
        const int number = cups_.printFile(nullptr, printer_->name, path.c_str(), job.title.c_str(), count, options);
        const std::string message = number == 0 ? cups_.lastError() : "";
        cups_.freeOptions(count, options);
        if (number == 0) throw std::runtime_error(message);
    }

private:
    /**
     * Get a property of the printer.
     * @param name  The name of the property.
     * @return The value, or null.
     */
    const char* option(const char* name) const {
        return cups_.getOption(name, printer_->optionCount, printer_->options);
    }

    const Cups& cups_;
    Destination* printer_;
    Details* details_ = nullptr;
};

/** Prints with CUPS. */
class CupsOutput final : public PrinterOutput {
public:
    /**
     * Keep the functions.
     * @param cups  The functions of CUPS.
     */
    explicit CupsOutput(const Cups& cups) : cups_(cups) {}

    Printer describe() override { return CupsPrinter(cups_).describe(); }

    void print(const std::string& path, const PrintJob& job) override {
        const CupsPrinter printer(cups_);
        if (job.format == PrintFormat::Pdf) {
            examine(path);
            printer.print(path, job);
            return;
        }
        if (job.format != PrintFormat::PageImages) throw std::runtime_error("The program cannot print this format.");
        const std::string pdf = path + ".pdf";
        try {
            int pages = 0;
            {
                const auto in = openDiskStream(path);
                const auto out = createDiskStream(pdf);
                pages = convertToPdf(*in, *out);
            }
            if (pages > 0) printer.print(pdf, job);
        } catch (...) {
            removeFile(pdf);
            throw;
        }
        removeFile(pdf);
    }

private:
    /**
     * Examine the start of a PDF file. CUPS finds the type of a file from its
     * contents, and the server must not use a type that it did not tell.
     * @param path  The path.
     * @throws std::runtime_error  This is not a PDF file.
     */
    static void examine(const std::string& path) {
        constexpr std::string_view kStart = "%PDF-";
        std::array<std::uint8_t, 5> start{};
        const std::size_t count = openDiskStream(path)->readSome(start);
        if (std::string_view(reinterpret_cast<const char*>(start.data()), count) != kStart) {
            throw std::runtime_error("The document is not a PDF file.");
        }
    }

    const Cups& cups_;
};

}  // namespace

std::unique_ptr<PrinterOutput> makePrinterOutput() {
    const Cups* const cups = loadCups();
    if (cups == nullptr) return nullptr;
    return std::make_unique<CupsOutput>(*cups);
}

}  // namespace solidvnc::viewer
