// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#include "viewer/print_queue.h"

#include <atomic>
#include <condition_variable>
#include <deque>
#include <exception>
#include <mutex>
#include <thread>
#include <utility>

#include "solidvnc/base/disk_file.h"
#include "solidvnc/base/files.h"
#include "viewer/unicode.h"
#ifdef _WIN32
#include <process.h>

#include "viewer/system_text.h"
#else
#include <unistd.h>
#endif

namespace solidvnc::viewer {
namespace {

/** A directory for the print jobs of one connection. It goes away with its files. */
class PrintDirectory {
public:
    /** Make the directory in the directory of the settings, which only the user can read. */
    PrintDirectory() {
        // Each connection of each process has its own directory.
        static std::atomic<unsigned> count{0};
#ifdef _WIN32
        const int process = _getpid();
#else
        const long process = static_cast<long>(::getpid());
#endif
        parent_ = joinPath(settingsDirectory(), "print");
        path_ = joinPath(parent_, std::to_string(process) + "-" + std::to_string(++count));
        makeDirectory(parent_);
        makeDirectory(path_);
        clear();  // An earlier process with the same number did not remove its files.
    }
    ~PrintDirectory() {
        clear();
        remove(path_);
        remove(parent_);  // This fails while a different connection uses it.
    }
    PrintDirectory(const PrintDirectory&) = delete;
    PrintDirectory& operator=(const PrintDirectory&) = delete;

    /** Get the path. */
    const std::string& path() const noexcept { return path_; }

private:
    /** Delete the files. */
    void clear() {
        for (const DiskEntry& entry : listDirectory(path_)) removeFile(joinPath(path_, entry.name));
    }

    /**
     * Delete a directory if it is empty.
     * @param path  The path.
     */
    static void remove(const std::string& path) {
#ifdef _WIN32
        RemoveDirectory(systemText(path).c_str());
#else
        ::rmdir(path.c_str());
#endif
    }

    std::string parent_;
    std::string path_;
};

}  // namespace

/** The part of a queue that its thread uses. The thread shares the ownership. */
class PrintQueue::Worker {
public:
    /** Refer to PrintQueue::PrintQueue(). */
    Worker(PrinterFactory printer, Events events) : printer_(std::move(printer)), events_(std::move(events)) {}

    /**
     * Start the thread.
     * @param self  This object.
     */
    void start(const std::shared_ptr<Worker>& self) {
        thread_ = std::thread([self] { self->run(); });
    }

    /** Refer to PrintQueue::~PrintQueue(). */
    void finish() {
        bool searching = false;
        {
            const std::scoped_lock lock(mutex_);
            ends_ = true;
            searching = searching_;
            changed_.notify_all();
        }
        // The search for a printer in the network can take many seconds, and there are no jobs.
        // The thread then ends by itself.
        if (searching) thread_.detach();
        else thread_.join();
    }

    /** Refer to PrintQueue::add(). */
    void add(std::string path, PrintJob job) {
        job.title = printable(job.title);
        const std::scoped_lock lock(mutex_);
        jobs_.push_back({std::move(path), std::move(job)});
        changed_.notify_all();
    }

    /** Refer to PrintQueue::directory(). */
    const std::string& directory() const noexcept { return directory_.path(); }

private:
    struct Item {
        std::string path;
        PrintJob job;
    };

    /** Operate the queue. */
    void run() {
        std::unique_ptr<PrinterOutput> output;
        Printer printer;
        try {
            output = printer_();
            if (output) printer = output->describe();
        } catch (const std::exception&) {
            // The server then knows that there is no printer.
        }
        std::unique_lock lock(mutex_);
        searching_ = false;
        if (ends_) return;
        lock.unlock();
        events_.ready(printer);
        lock.lock();
        while (true) {
            changed_.wait(lock, [this] { return ends_ || !jobs_.empty(); });
            if (jobs_.empty()) return;
            const Item item = std::move(jobs_.front());
            jobs_.pop_front();
            lock.unlock();
            print(output.get(), item);
            lock.lock();
        }
    }

    /**
     * Print one job, and tell the result.
     * @param output  The printer, or null.
     * @param item    The job.
     */
    void print(PrinterOutput* output, const Item& item) {
        std::string message;
        try {
            if (output == nullptr) throw std::runtime_error("This computer cannot print.");
            output->print(item.path, item.job);
        } catch (const std::exception& error) {
            message = *error.what() != '\0' ? error.what() : "The printer did not accept the document.";
        }
        removeFile(item.path);
        events_.printed(item.job.title, message);
    }

    const PrinterFactory printer_;
    const Events events_;
    const PrintDirectory directory_;
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<Item> jobs_;
    bool searching_ = true;
    bool ends_ = false;
};

PrintQueue::PrintQueue(PrinterFactory printer, Events events)
    : worker_(std::make_shared<Worker>(std::move(printer), std::move(events))) {
    worker_->start(worker_);
}

PrintQueue::~PrintQueue() { worker_->finish(); }

const std::string& PrintQueue::directory() const noexcept { return worker_->directory(); }

void PrintQueue::add(std::string path, PrintJob job) { worker_->add(std::move(path), std::move(job)); }

}  // namespace solidvnc::viewer
