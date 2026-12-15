#pragma once

#include "shared/error_log.h"
#define GDB_LOGGING


#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include <sys/types.h>

#include "debug_engine/gdb/mi_records.h"
#include "shared/error.h"
#include "shared/error_log.h"
#include "shared/logging.h"



namespace mdbg {

class GdbHandler // Owns the gdb process and the thread that reads its output
{
    friend class GdbInterface;

public:

    GdbHandler(ErrorHandler& error_handler_) : error_h_(error_handler_), log_("GdbHandler", "gdb_logs.txt") {}
    ~GdbHandler();

    GdbHandler(const GdbHandler&) = delete;
    GdbHandler& operator=(const GdbHandler&) = delete;

    // Starts gdb and creates a forked process which execlp's gdb
    Result<> start(const std::string_view executable);
    Result<> stop();
    bool process_active() const;

    Result<> send_command(const std::string& args, std::optional<size_t> token = std::nullopt); // no token by default

    void drain_records(std::vector<mi::Record>& out); // fill 'out' with all records returned by the handlers read thread

    /* #######USE OUTSIDE OF APPLICATION LOOP ONLY########
     * @brief - a blocking version of drain records that waits until records_ is not empty so
     * it can be called in non looped code, mostly just using it for debugging and test cases etc
     *
     * @param abs_time - pass through an absolute time the function should wait till before returning empty
     * by passing through a std::chrono::steady_clock::now() + desired timeout in ms
    */
    bool wait_for_records(std::chrono::steady_clock::time_point deadline);

private:
    ErrorHandler& error_h_;
    StatusLogger log_;

    bool wait_for_exit(int timeout_ms);
    static Result<> write_all(int fd, const char* buf, size_t buf_bytes);
    void reader_loop();


    pid_t pid_          = -1;
    int fd_to_gdb_      = -1;
    int fd_from_gdb_    = -1;

    std::thread reader_thread_;
    std::atomic<bool> reader_done_{false};

    std::condition_variable cv_;
    std::mutex records_mtx_;
    std::vector<mi::Record> records_;

};

} // namespace mdbg
