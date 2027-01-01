// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/page_pdf.h"

#include <zlib.h>

#include <cstdio>
#include <new>
#include <string>
#include <string_view>
#include <vector>

#include "solidvnc/print/page_images.h"

namespace solidvnc::viewer {
namespace {

/** Writes the objects of a PDF file, and remembers their positions. */
class PdfFile {
public:
    /**
     * Start the file.
     * @param out  The destination.
     */
    explicit PdfFile(OutputStream& out) : out_(out) { write("%PDF-1.4\n%\xE2\xE3\xCF\xD3\n"); }

    /** Get the number for a new object. The object can come later. */
    int reserve() {
        positions_.push_back(0);
        return static_cast<int>(positions_.size());
    }

    /**
     * Start an object.
     * @param number  A number of reserve().
     */
    void begin(int number) {
        positions_[static_cast<std::size_t>(number) - 1] = position_;
        write(std::to_string(number) + " 0 obj\n");
    }

    /**
     * Write a full object.
     * @param number    A number of reserve().
     * @param contents  The contents.
     */
    void add(int number, std::string_view contents) {
        begin(number);
        write(contents);
        write("\nendobj\n");
    }

    /**
     * Write data.
     * @param data  The bytes.
     */
    void write(std::span<const std::uint8_t> data) {
        out_.write(data);
        position_ += data.size();
    }

    /**
     * Write text.
     * @param text  The text.
     */
    void write(std::string_view text) { write({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()}); }

    /** Get the number of bytes up to now. */
    std::uint64_t position() const noexcept { return position_; }

    /**
     * Write the table of the objects, and end the file.
     * @param catalog  The number of the first object to read.
     */
    void finish(int catalog) {
        const std::uint64_t start = position_;
        const std::string count = std::to_string(positions_.size() + 1);
        write("xref\n0 " + count + "\n0000000000 65535 f \n");
        for (const std::uint64_t position : positions_) {
            char line[32];  // Each line must have 20 bytes.
            std::snprintf(line, sizeof line, "%010llu 00000 n \n", static_cast<unsigned long long>(position));
            write(line);
        }
        write("trailer\n<< /Size " + count + " /Root " + std::to_string(catalog) + " 0 R >>\nstartxref\n" +
              std::to_string(start) + "\n%%EOF\n");
    }

private:
    OutputStream& out_;
    std::uint64_t position_ = 0;
    std::vector<std::uint64_t> positions_;  ///< Of the objects 1, 2, and so on.
};

/** Compresses data for a PdfFile. */
class Deflater {
public:
    /**
     * Start the compression. Level 1 is sufficient for a file that stays on this computer.
     * @param file  The destination.
     */
    explicit Deflater(PdfFile& file) : file_(file), buffer_(1 << 16) {
        if (deflateInit(&state_, 1) != Z_OK) throw std::bad_alloc();
    }
    ~Deflater() { deflateEnd(&state_); }
    Deflater(const Deflater&) = delete;
    Deflater& operator=(const Deflater&) = delete;

    /**
     * Compress data.
     * @param data  The bytes.
     * @param end   True for the last call.
     */
    void write(std::span<std::uint8_t> data, bool end) {
        state_.next_in = data.data();
        state_.avail_in = static_cast<uInt>(data.size());
        do {
            state_.next_out = buffer_.data();
            state_.avail_out = static_cast<uInt>(buffer_.size());
            deflate(&state_, end ? Z_FINISH : Z_NO_FLUSH);
            file_.write(std::span(buffer_).first(buffer_.size() - state_.avail_out));
        } while (state_.avail_out == 0);
    }

private:
    PdfFile& file_;
    z_stream state_{};
    std::vector<std::uint8_t> buffer_;
};

/**
 * Get a reference to an object.
 * @param number  The number of the object.
 */
std::string reference(int number) { return std::to_string(number) + " 0 R"; }

/**
 * Get a length in the unit of PDF, 1/72 of 25.4 mm.
 * @param pixels  The length.
 * @param dpi     The pixels in 25.4 mm.
 */
std::string points(int pixels, int dpi) {
    // Do not use printf for a fraction, because its decimal point depends on the language.
    const long long hundredths = pixels * 7200LL / dpi;
    const int fraction = static_cast<int>(hundredths % 100);
    return std::to_string(hundredths / 100) + (fraction < 10 ? ".0" : ".") + std::to_string(fraction);
}

/**
 * Write one page.
 * @param file    The PDF file.
 * @param reader  The source of the rows.
 * @param format  The format of the page.
 * @param pages   The number of the object that has the list of the pages.
 * @return The number of the page object.
 */
int addPage(PdfFile& file, print::PageImageReader& reader, const print::PageFormat& format, int pages) {
    const int image = file.reserve();
    const int length = file.reserve();
    const int contents = file.reserve();
    const int page = file.reserve();

    file.begin(image);
    file.write("<< /Type /XObject /Subtype /Image /Width " + std::to_string(format.width) + " /Height " +
               std::to_string(format.height) + " /BitsPerComponent 8 /ColorSpace " +
               (format.color ? "/DeviceRGB" : "/DeviceGray") + " /Filter /FlateDecode /Length " + reference(length) +
               " >>\nstream\n");
    const std::uint64_t start = file.position();
    {
        Deflater deflater(file);
        std::vector<std::uint8_t> row(format.rowBytes());
        while (reader.readRow(row)) deflater.write(row, false);
        deflater.write({}, true);
    }
    const std::uint64_t size = file.position() - start;
    file.write("\nendstream\nendobj\n");
    file.add(length, std::to_string(size));

    const std::string width = points(format.width, format.dpi);
    const std::string height = points(format.height, format.dpi);
    const std::string drawing = "q " + width + " 0 0 " + height + " 0 0 cm /Page Do Q";
    file.add(contents, "<< /Length " + std::to_string(drawing.size()) + " >>\nstream\n" + drawing + "\nendstream");
    file.add(page, "<< /Type /Page /Parent " + reference(pages) + " /MediaBox [0 0 " + width + " " + height +
                       "] /Contents " + reference(contents) + " /Resources << /XObject << /Page " + reference(image) +
                       " >> >> >>");
    return page;
}

}  // namespace

int convertToPdf(InputStream& in, OutputStream& out) {
    print::PageImageReader reader(in);
    PdfFile file(out);
    const int catalog = file.reserve();
    const int pages = file.reserve();
    std::string list;
    int count = 0;
    while (const auto format = reader.nextPage()) {
        list += reference(addPage(file, reader, *format, pages)) + " ";
        ++count;
    }
    file.add(pages, "<< /Type /Pages /Count " + std::to_string(count) + " /Kids [ " + list + "] >>");
    file.add(catalog, "<< /Type /Catalog /Pages " + reference(pages) + " >>");
    file.finish(catalog);
    return count;
}

}  // namespace solidvnc::viewer
