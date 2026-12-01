#pragma once


#include <optional>
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>
#include <sys/types.h>
#include <condition_variable>
#include "debug_engine/mi3_parsing/record.h"


namespace dbg {

static constexpr int COMMAND_NOT_FOUND = 127; // used if execlp gdb falls through
static constexpr size_t CMD_SEND_FAIL = 0; // for prog counter


// gdb's argv
static inline constexpr const char* GDB_MI3_ARGS[] = {
    "gdb",
    "--quiet",
    "--interpreter=mi3",
    "-iex", "set style emoji off",
    "-iex", "set confirm off",
    "-iex", "set pagination off",
};




class GdbHandler // Owns the gdb process and the thread that reads its output
{
    friend class AsyncCommandHandler;

public:

    GdbHandler() = default;
    ~GdbHandler();

    GdbHandler(const GdbHandler&) = delete;
    GdbHandler& operator=(const GdbHandler&) = delete;

    // Starts gdb and creates a forked process which execlp's gdb
    bool start(const std::string_view executable);
    void stop();

    bool send_command(const std::string& args, std::optional<size_t> token = std::nullopt); // no token by default
    bool process_active() const;

    // Moves every record the reader thread has collected into out (out is cleared first).


    void drain_records(std::vector<mi::Record>& out);

    /* #######USE OUTSIDE OF APPLICATION LOOP ONLY########
     * @brief - a blocking version of drain records that waits until records_ is not empty so 
     * it can be called in non looped code, mostly just using it for debugging and test cases etc
     *
     * @param abs_time - pass through an absolute time the function should wait till before returning empty
     * by passing through a std::chrono::steady_clock::now() + desired timeout in ms
    */
    std::vector<mi::Record> wait_drain_records(std::chrono::steady_clock::time_point deadline);

private:


    void reader_loop();
    bool wait_for_exit(int timeout_ms);
    static bool write_all(int fd, const char* buf, size_t bufBytes);


    pid_t pid_          = -1;
    int fd_to_gdb_      = -1;
    int fd_from_gdb_    = -1;


    std::thread reader_thread_;
    std::atomic<bool> reader_done_{false};


    std::condition_variable cv_;
    std::mutex records_mtx_;
    std::vector<mi::Record> records_;


};

} // namespace dbg
