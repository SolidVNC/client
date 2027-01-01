// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#pragma once

#include <functional>
#include <memory>
#include <string>

#include "viewer/printer_output.h"

namespace solidvnc::viewer {

/**
 * Prints the jobs of a server, one after the other.
 *
 * The object has its own thread, because a printer can be slow. Its files are
 * in a directory that goes away with the object.
 */
class PrintQueue {
public:
    /** The functions that the queue calls from its thread. There are no calls after the destructor. */
    struct Events {
        /** Tells about the printer, one time. The name is empty if there is none. */
        std::function<void(const Printer&)> ready;
        /** Tells that a job is at the printer. The parameters are its title and the error, or an empty text. */
        std::function<void(const std::string&, const std::string&)> printed;
    };

    /**
     * Start to search for the printer.
     * @param printer  Makes the printer.
     * @param events   The functions.
     */
    PrintQueue(PrinterFactory printer, Events events);

    /**
     * Wait until the printer has all jobs. The server thinks that they are
     * complete, thus the queue cannot ignore them.
     */
    ~PrintQueue();
    PrintQueue(const PrintQueue&) = delete;
    PrintQueue& operator=(const PrintQueue&) = delete;

    /** Get the path of the directory for the files of the jobs. Only this user can read it. */
    const std::string& directory() const noexcept;

    /**
     * Add a job. The function returns immediately.
     * @param path  The path of the file. The queue deletes the file.
     * @param job   The settings.
     */
    void add(std::string path, PrintJob job);

private:
    class Worker;
    std::shared_ptr<Worker> worker_;
};

}  // namespace solidvnc::viewer
