// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
// The printers of Windows. All versions from Windows 95 have these functions.
#include <windows.h>
#include <winspool.h>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "solidvnc/base/disk_stream.h"
#include "solidvnc/print/page_images.h"
#include "viewer/printer_output.h"
#include "viewer/system_text.h"

namespace solidvnc::viewer {
namespace {

/** The largest resolution for page images. More dots make the job large, but the paper looks the same. */
constexpr int kMaxDpi = 600;

/** Some old drivers cannot use a longer title. */
constexpr std::size_t kMaxTitle = 100;

/** The maximum size of the picture that the printer gets in one call. Old drivers cannot use a full page. */
constexpr std::size_t kBandBytes = 1 << 20;

/** The usual printer of the user, with its settings. */
class WindowsPrinter {
public:
    /** Find the printer. */
    WindowsPrinter() {
        // All versions of Windows keep "name,driver,port" here.
        TCHAR device[512];
        const DWORD length = GetProfileString(TEXT("windows"), TEXT("device"), TEXT(""), device, 512);
        SystemText text(device, length);
        const std::size_t port = text.rfind(TEXT(','));
        const std::size_t driver = port == SystemText::npos || port == 0 ? port : text.rfind(TEXT(','), port - 1);
        if (driver == SystemText::npos) return;
        port_ = text.substr(port + 1);
        name_ = text.substr(0, driver);
        if (!OpenPrinter(name_.data(), &handle_, nullptr)) {
            handle_ = nullptr;
            return;
        }
        const LONG size = DocumentProperties(nullptr, handle_, name_.data(), nullptr, nullptr, 0);
        if (size < static_cast<LONG>(sizeof(DEVMODE))) return;
        // The driver keeps its private data after the structure.
        settings_.resize((static_cast<std::size_t>(size) + sizeof(DWORD) - 1) / sizeof(DWORD));
        if (DocumentProperties(nullptr, handle_, name_.data(), mode(), nullptr, DM_OUT_BUFFER) != IDOK) {
            settings_.clear();
        }
    }
    ~WindowsPrinter() {
        if (handle_ != nullptr) ClosePrinter(handle_);
    }
    WindowsPrinter(const WindowsPrinter&) = delete;
    WindowsPrinter& operator=(const WindowsPrinter&) = delete;

    /** Tell if there is a printer. */
    bool found() const noexcept { return !settings_.empty(); }

    /** Get the UTF-8 name. */
    std::string name() const { return fromSystemText(name_); }

    /** Get the settings. */
    DEVMODE* mode() noexcept { return reinterpret_cast<DEVMODE*>(settings_.data()); }

    /** Tell if the printer can use the two sides of the paper. */
    bool hasTwoSides() const {
        return DeviceCapabilities(name_.c_str(), port_.c_str(), DC_DUPLEX, nullptr, nullptr) == 1;
    }

    /**
     * Change the settings to those of a job.
     * @param job  The job.
     */
    void use(const PrintJob& job) {
        DEVMODE* const settings = mode();
        if ((settings->dmFields & DM_DUPLEX) != 0) {
            settings->dmDuplex = job.sides == PrintSides::One           ? DMDUP_SIMPLEX
                                 : job.sides == PrintSides::TwoLongEdge ? DMDUP_VERTICAL
                                                                        : DMDUP_HORIZONTAL;
        }
        if (!job.color && (settings->dmFields & DM_COLOR) != 0) settings->dmColor = DMCOLOR_MONOCHROME;
        // PageWriter makes the copies, because not all drivers can do this.
        if ((settings->dmFields & DM_COPIES) != 0) settings->dmCopies = 1;
        // The driver examines the changes.
        DocumentProperties(nullptr, handle_, name_.data(), settings, settings, DM_IN_BUFFER | DM_OUT_BUFFER);
    }

    /** Open the printer to draw on it. */
    HDC open() { return CreateDC(TEXT("WINSPOOL"), name_.c_str(), nullptr, mode()); }

private:
    SystemText name_;
    SystemText port_;
    HANDLE handle_ = nullptr;
    std::vector<DWORD> settings_;  ///< A DEVMODE and the data of the driver.
};

/** Closes a device context. */
struct DeviceCloser {
    void operator()(HDC device) const noexcept { DeleteDC(device); }
};
using Device = std::unique_ptr<std::remove_pointer_t<HDC>, DeviceCloser>;

/**
 * Examine the result of a print function.
 * @param good  False after a failure.
 * @throws std::runtime_error  The function failed.
 */
void require(bool good) {
    if (!good) throw std::runtime_error("The printer did not accept the document.");
}

/** Draws page images on a printer. */
class PageWriter {
public:
    /**
     * Keep the printer.
     * @param printer  The printer, with the settings of the job.
     */
    explicit PageWriter(WindowsPrinter& printer) : printer_(printer), device_(printer.open()) {
        require(device_ != nullptr);
    }

    /**
     * Print a full document.
     * @param path  The path of the page images.
     * @param job   The settings.
     */
    void print(const std::string& path, const PrintJob& job) {
        const SystemText title = systemText(job.title).substr(0, kMaxTitle);
        DOCINFO document{};
        document.cbSize = sizeof document;
        document.lpszDocName = title.c_str();
        require(StartDoc(device_.get(), &document) > 0);
        try {
            for (int copy = 0; copy < job.copies; ++copy) {
                const int pages = printPages(path);
                // The next copy must start on new paper.
                const bool openSheet = job.sides != PrintSides::One && pages % 2 != 0 && copy + 1 < job.copies;
                if (openSheet) require(StartPage(device_.get()) > 0 && EndPage(device_.get()) > 0);
            }
        } catch (...) {
            AbortDoc(device_.get());
            throw;
        }
        require(EndDoc(device_.get()) > 0);
    }

private:
    /**
     * Print all pages one time.
     * @param path  The path of the page images.
     * @return The number of pages.
     */
    int printPages(const std::string& path) {
        const auto file = openDiskStream(path);
        print::PageImageReader reader(*file);
        int count = 0;
        for (; const auto format = reader.nextPage(); ++count) {
            turnPaper(*format);
            require(StartPage(device_.get()) > 0);
            drawPage(reader, *format);
            require(EndPage(device_.get()) > 0);
        }
        return count;
    }

    /**
     * Select the direction of the paper for a page.
     * @param format  The format of the page.
     */
    void turnPaper(const print::PageFormat& format) {
        DEVMODE* const settings = printer_.mode();
        const short direction = format.width > format.height ? DMORIENT_LANDSCAPE : DMORIENT_PORTRAIT;
        if ((settings->dmFields & DM_ORIENTATION) == 0 || settings->dmOrientation == direction) return;
        settings->dmOrientation = direction;
        ResetDC(device_.get(), settings);
    }

    /**
     * Draw one page.
     * @param reader  The source of the rows.
     * @param format  The format of the page.
     */
    void drawPage(print::PageImageReader& reader, const print::PageFormat& format) {
        const HDC device = device_.get();
        // Windows 95 does not know HALFTONE, and keeps the first mode.
        SetStretchBltMode(device, COLORONCOLOR);
        SetStretchBltMode(device, HALFTONE);
        SetBrushOrgEx(device, 0, 0, nullptr);

        // The picture shows the full paper, but the printer starts after its margin.
        double scaleX = static_cast<double>(GetDeviceCaps(device, LOGPIXELSX)) / format.dpi;
        double scaleY = static_cast<double>(GetDeviceCaps(device, LOGPIXELSY)) / format.dpi;
        const int paperWidth = GetDeviceCaps(device, PHYSICALWIDTH);
        const int paperHeight = GetDeviceCaps(device, PHYSICALHEIGHT);
        const double fit =
            std::min({1.0, paperWidth / (scaleX * format.width), paperHeight / (scaleY * format.height)});
        int left = -GetDeviceCaps(device, PHYSICALOFFSETX);
        int top = -GetDeviceCaps(device, PHYSICALOFFSETY);
        // Some pages are one or two dots too large because of the unit of the paper size. Do not change those.
        if (fit < 0.99) {
            scaleX *= fit;
            scaleY *= fit;
            left += static_cast<int>((paperWidth - format.width * scaleX) / 2);
            top += static_cast<int>((paperHeight - format.height * scaleY) / 2);
        }
        const int width = static_cast<int>(format.width * scaleX + 0.5);

        const std::size_t rowBytes = format.rowBytes();
        const std::size_t stride = (rowBytes + 3) / 4 * 4;
        const int bandRows = static_cast<int>(std::clamp<std::size_t>(kBandBytes / stride, 1, 256));
        band_.resize(stride * static_cast<std::size_t>(bandRows));
        for (int first = 0; first < format.height; first += bandRows) {
            const int rows = std::min(bandRows, format.height - first);
            if (!readBand(reader, format, rows, stride)) continue;
            const int start = static_cast<int>(first * scaleY + 0.5);
            const int end = static_cast<int>((first + rows) * scaleY + 0.5);
            const int result = StretchDIBits(device, left, top + start, width, std::max(end - start, 1), 0, 0,
                                             format.width, rows, band_.data(), bitmapOf(format, rows),
                                             DIB_RGB_COLORS, SRCCOPY);
            require(result != 0 && result != static_cast<int>(GDI_ERROR));
        }
    }

    /**
     * Read some rows, in the sequence of a Windows bitmap: the last row is the first one.
     * @param reader  The source.
     * @param format  The format of the page.
     * @param rows    The number of rows.
     * @param stride  The number of bytes from a row to the next one.
     * @return False if all rows are white. Then it is not necessary to draw them.
     */
    bool readBand(print::PageImageReader& reader, const print::PageFormat& format, int rows, std::size_t stride) {
        bool hasInk = false;
        for (int i = rows - 1; i >= 0; --i) {
            const auto row = std::span(band_).subspan(stride * static_cast<std::size_t>(i), format.rowBytes());
            reader.readRow(row);
            hasInk = hasInk || std::ranges::any_of(row, [](std::uint8_t value) { return value != 0xFF; });
            if (!format.color) continue;
            // Windows needs blue, green and red.
            for (std::size_t x = 0; x < row.size(); x += 3) std::swap(row[x], row[x + 2]);
        }
        return hasInk;
    }

    /**
     * Describe the rows in band_ for Windows.
     * @param format  The format of the page.
     * @param rows    The number of rows.
     */
    const BITMAPINFO* bitmapOf(const print::PageFormat& format, int rows) {
        bitmap_ = {};
        bitmap_.header.biSize = sizeof bitmap_.header;
        bitmap_.header.biWidth = format.width;
        bitmap_.header.biHeight = rows;
        bitmap_.header.biPlanes = 1;
        bitmap_.header.biBitCount = format.color ? 24 : 8;
        bitmap_.header.biCompression = BI_RGB;
        for (int i = 0; i < 256; ++i) {
            const BYTE value = static_cast<BYTE>(i);
            bitmap_.grays[i] = {value, value, value, 0};
        }
        return reinterpret_cast<const BITMAPINFO*>(&bitmap_);
    }

    /** A BITMAPINFO with space for all gray colors. */
    struct Bitmap {
        BITMAPINFOHEADER header;
        RGBQUAD grays[256];
    };

    WindowsPrinter& printer_;
    Device device_;
    Bitmap bitmap_{};
    std::vector<std::uint8_t> band_;
};

/** Prints with the functions of Windows. */
class WindowsOutput final : public PrinterOutput {
public:
    Printer describe() override {
        Printer result;
        WindowsPrinter printer;
        if (!printer.found()) return result;
        const Device device(printer.open());
        if (!device) return result;
        const auto get = [&](int property) { return GetDeviceCaps(device.get(), property); };
        result.name = printer.name();
        result.color = get(BITSPIXEL) * get(PLANES) > 1 && printer.mode()->dmColor != DMCOLOR_MONOCHROME;
        result.twoSides = printer.hasTwoSides();
        const int dpiX = get(LOGPIXELSX);
        const int dpiY = get(LOGPIXELSY);
        if (dpiX <= 0 || dpiY <= 0) return result;
        result.dpi = std::min(dpiX, kMaxDpi);
        // The unit is 0.1 mm.
        result.paperWidth = MulDiv(get(PHYSICALWIDTH), 254, dpiX);
        result.paperHeight = MulDiv(get(PHYSICALHEIGHT), 254, dpiY);
        return result;
    }

    void print(const std::string& path, const PrintJob& job) override {
        if (job.format != PrintFormat::PageImages) throw std::runtime_error("The program cannot print this format.");
        WindowsPrinter printer;
        if (!printer.found()) throw std::runtime_error("This computer has no usual printer.");
        printer.use(job);
        PageWriter(printer).print(path, job);
    }
};

}  // namespace

std::unique_ptr<PrinterOutput> makePrinterOutput() { return std::make_unique<WindowsOutput>(); }

}  // namespace solidvnc::viewer
