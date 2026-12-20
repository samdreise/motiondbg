#include "debug_engine/gdb/gdb_handler.h"

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <iterator>
#include <print>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstring>
#include "shared/error.h"


// TODO: standardize error handling and logging for whole project
// TODO: jthread
// TODO: quit handling

namespace {

constexpr int COMMAND_NOT_FOUND = 127; // used if execlp gdb falls through


// argv sent to gdb on start
constexpr const char* GDB_MI3_ARGS[] = {
    "gdb",
    "--quiet",
    "--interpreter=mi3",
    "-iex", "set style emoji off",
    "-iex", "set confirm off",
    "-iex", "set pagination off",
    "-iex", "set async on",
    "-iex", "python gdb.execute_mi('-enable-pretty-printing')",
    "-iex", "source /home/sjd/Projects/motiondbg/src/py_scripts/mi_frame_keys.py",
    "-iex", "source /home/sjd/Projects/motiondbg/src/py_scripts/mi_frame_blocks.py",
};


std::vector<std::string> extract_complete_lines(std::string& pending_text) {

    std::vector<std::string> complete_lines;
    size_t line_start = 0;

    while (true) {
        size_t newline_pos = pending_text.find('\n', line_start);

        if (newline_pos == std::string::npos) break; // no complete line left, the rest is unfinished

        size_t line_length = newline_pos - line_start;
        std::string line = pending_text.substr(line_start, line_length);

        line_start = newline_pos + 1;


        if (!line.empty() && line.back() == '\r') { // pop \r if the line ended in \n\r
            line.pop_back();
        }


        if (line.empty()) { // ignore empty lines
            continue;
        }

        complete_lines.push_back(std::move(line));
    }

    pending_text.erase(0, line_start); // drop the lines that were handed back, keep the unfinished tail

    return complete_lines;
}

} // namespace


namespace mdbg {

GdbHandler::~GdbHandler() {
    auto r = stop();
    if (!r) error_h_.report(r.error());
}

Result<> GdbHandler::start(const std::string_view executable) {

    if (pid_ != -1) {
        return fail(ErrorKind::GdbRuntime, "Attemping to start and already running gdb instance, was running at pid: {}", pid_);
    }

    // building the start command
    std::vector<std::string> args(std::begin(GDB_MI3_ARGS), std::end(GDB_MI3_ARGS));


    // TODO - begin debugging a program after gdb has been started
    // for now it must be launched onto a debug target
    assert(!executable.empty()); // TEMPORARY

    if (!executable.empty()) { 
        args.emplace_back(executable);
    }

    // execvp takes null terminated array of chars
    std::vector<char*> gdb_argv;
    gdb_argv.reserve(args.size() + 1);
    for (std::string& arg : args) {
        gdb_argv.push_back(arg.data());
    }

    gdb_argv.push_back(nullptr);

    //defs:
    //  SIGPIPE -> write on pipe with no reader process (terminating failure usually)
    //  SIG_IGN -> request this failure be ignored
    signal(SIGPIPE, SIG_IGN); // ignore SIGPIPE for entire process so that a write to gdb after exit fails with errno == EPIPE



    int to_gdb[2];     // [0] gdb read       [1] write pipe
    int from_gdb[2];   // [1] gdb write      [0] read pipe

    // O_CLOEXEC the pipe ends close themselves when gdb is exec'd
    if (pipe2(to_gdb, O_CLOEXEC) == -1) {
        return fail(ErrorKind::GdbPipe, "Pipe to_gdb failed");
    }

    if (pipe2(from_gdb, O_CLOEXEC) == -1) {
        close(to_gdb[0]);
        close(to_gdb[1]);
        return fail(ErrorKind::GdbPipe, "Pipe from_gdb failed on initialization");
    }



    pid_t pid = fork(); // #### ---- FORK AROUND AND FIND OUT ---- #### //

    if (pid == -1) {
        close(to_gdb[0]);
        close(to_gdb[1]);
        close(from_gdb[0]);
        close(from_gdb[1]);
        return fail(ErrorKind::GdbRuntime, "Could not spawn child process");
    }


    //child
    if (pid == 0) {
        dup2(to_gdb[0], STDIN_FILENO);    // copy gdb read fd to ./gdb process's STDIN
        dup2(from_gdb[1], STDOUT_FILENO); // copy gdb write fd to ./gdb process's STDOUT


        // establish default SIGPIPE behaviour for child process as the parent used SIG_IGN
        signal(SIGPIPE, SIG_DFL);

        // close all pipe ends as gdb will use STDIN and OUT for r/w
        close(to_gdb[0]);
        close(to_gdb[1]);
        close(from_gdb[0]);
        close(from_gdb[1]);


        execvp("gdb", gdb_argv.data());


        //fell through error handling
        const char* msg = "Execvp when attempting to start gdb fell through";
        size_t n = strlen(msg);
        write(STDERR_FILENO, msg, n);
        _exit(COMMAND_NOT_FOUND); // (code 127)
    }



    close(to_gdb[0]);
    close(from_gdb[1]);


    pid_            = pid; // copy PID of the child process (gdb)
    fd_to_gdb_      = to_gdb[1];
    fd_from_gdb_    = from_gdb[0];

    log_.log("Child gdb process started successfully, running on pid: {}", pid_);


    // gdb is setup ready to write and read, pipe ends have been configured ->
    reader_done_ = false;
    reader_thread_ = std::thread(&GdbHandler::reader_loop, this);

    return {}; // success
}

// TODO - implement dedicated logger for keeping track of child process health, might move stop() away from returning a Result<>
// I made this when I was learning about signals, can probably just jump to SIGKILL after "-gdb-exit" fail's
Result<> GdbHandler::stop() {

    if (pid_ == -1) { // process is already stopped
        return fail(ErrorKind::GdbRuntime, "Attempted to stop an already stopped gdb");
    }

    auto exit_cmd = send_command("-gdb-exit"); // quit request first w builtin command so gdb can do cleanup
    
    if (!exit_cmd) log_.log("Attempt to send quit request to gdb failed, escalating with SIGTERM");

    close(fd_to_gdb_); //gdb reads EOF on stdin
    fd_to_gdb_ = -1; //sentinel value

    bool exit_success = wait_for_exit(500); // give gdb time to process exit requst before escalating


    // gdb did not quit by itself (it is stuck in something)
    // SIGINT was consumed(?) internally by gdb so we use TERM instead
    if (!exit_success) {
        log_.log("Attempt to indirectly reap child with -gdb-exit failed, reaping child gdb process with SIGTERM");
        kill(pid_, SIGTERM);
        exit_success = wait_for_exit(2000);
    }

    if (!exit_success) {
        log_.log("Attempt to directly reap child with SIGTERM failed, reaping with SIGKILL");
        auto start = std::chrono::steady_clock::now();
        kill(pid_, SIGKILL);
        waitpid(pid_, nullptr, 0);
        auto end = std::chrono::steady_clock::now();

        log_.log("Child successfully reaped with SIGKILL after {:%S}", end - start);
    }

    if(reader_thread_.joinable()) {
        reader_thread_.join();
    }

    close(fd_from_gdb_); //exit status collected
    fd_from_gdb_ = -1;
    pid_ = -1;

    log_.log("Child gdb process reaped successfully");

    return {}; 
}

bool GdbHandler::wait_for_exit(int timeout_ms) {

    for (int ms_count = 0; ms_count < timeout_ms; ms_count += 10) {

        pid_t pid = waitpid(pid_, nullptr, WNOHANG); // pid = 0 -> still running <--> ELSE pid = pid_ -> exited

        if (pid == pid_) {
            log_.log("Gdb exited after {}ms", ms_count);
            return true; // successfully exited
        }

        if (pid == -1 && errno != EINTR) {
            log_.log("Gdb exited after {}ms with errno: {}", ms_count, errno);
            return true;    // something bad happend but we free baby
        }


        std::this_thread::sleep_for(std::chrono::milliseconds(10));

    }

    log_.log("Gdb did not exit after {}ms, escalating...", timeout_ms);

    return false;
}


/**
 * @brief function that returns weather or not the Gdb Handler's reader thread is currently running
 *
 * @retval - TRUE if running - FALSE if not
 *
 * @code
 *
 *  - `pid_` != -1                 //process is spawned
 *  - `!reader_done_` == false     //read thread is running
 *
 * @endcode
 */
bool GdbHandler::process_active() const {
    bool successful_start = (pid_ != -1);

    return successful_start && !reader_done_;
}


Result<> GdbHandler::send_command(const std::string& args, std::optional<size_t> token) {

    if (!process_active()) {
        return fail(ErrorKind::GdbRuntime, "Attempted to send a command to nonexistant child gdb process");
    }


    std::string token_str = {};

    if (token) {
        token_str = std::to_string(*token);
    }

    std::string line = token_str;
    line.append(args);

    log_.log("Sending command: {}", line.data());

    line.append(1, '\n'); // MI commands end in a line feed

    return write_all(fd_to_gdb_, line.data(), line.size());

}

Result<> GdbHandler::write_all(int fd, const char* buf, size_t buf_bytes) {

    while (buf_bytes > 0) { // there are bytes to be written

        ssize_t n = write(fd, buf, buf_bytes); // get number of bytes written

        if (n < 0 && errno == EINTR) {
            continue; // interuppted by a signal before writing, retry
        }

        if (n <= 0) {
            return fail(ErrorKind::GdbPipe, "Could not write {} bytes to gdb, unable to send: {}", n, buf_bytes); // did not write all bytes, was not interrupted by a signal -> write fail
        }

        buf += n; // index n bytes into buf from current write
        buf_bytes -= static_cast<size_t>(n); // reflect number of bytes left to be written
    }

    return {};
}

void GdbHandler::reader_loop() {
    char buf[4096];
    std::string pending_text; // bytes received that do not yet end in '\n'

    while (true) {

        ssize_t n = read(fd_from_gdb_, buf, sizeof(buf)); // get n chars from gdb (through pipe) -> attempt to read 4096

        if (n < 0) {
            if (errno == EINTR) continue; // interrupted by a signal, retry read
            break;
        }

        if (n == 0) { // EOF read, gdb closed its STDOUT ( gdb exited )
            break;
        }

        pending_text.append(buf, static_cast<size_t>(n));

        // pulls the complete lines out of pending_text, leaving any unfinished line behind for the next read
        std::vector<mi::Record> current_read_records{};

        for (std::string& line : extract_complete_lines(pending_text)) {
            auto record = mi::Record::from(std::move(line));
            if (!record) { // skip empty/bad/debug program outputes that that can't become a record 
                continue; //TODO when error logger implemented
            }
            current_read_records.push_back(std::move(*record)); // record is owner
        }


        if (current_read_records.empty()) continue; // only part of a line arrived, nothing to hand over

        { // SAFE MUTEX LOCK_GUARD SCOPE START

            std::scoped_lock<std::mutex> lock(records_mtx_); // shared resource w DrainRecords process

            auto batch_begin = std::make_move_iterator(current_read_records.begin());
            auto batch_end = std::make_move_iterator(current_read_records.end());
            records_.insert(records_.end(), batch_begin, batch_end);

        } // SAFE MUTEX LOCK_GUARD SCOPE END

        cv_.notify_one(); // wake anything hanging off wait_for_records

    }

    {
        std::scoped_lock<std::mutex> lock(records_mtx_); // set under the lock so a waiter can't miss it
        reader_done_ = true;
    }

    cv_.notify_all();

}

void GdbHandler::drain_records(std::vector<mi::Record>& out) {

    out.clear();

    std::scoped_lock<std::mutex> lock(records_mtx_); // protecting against a write from readerloop() while draining

    out.swap(records_);
}

bool GdbHandler::wait_for_records(std::chrono::steady_clock::time_point deadline) {
    std::unique_lock lock(records_mtx_);
    cv_.wait_until(lock, deadline, [&] { return !records_.empty() || reader_done_; });
    return !records_.empty();
}

} // namespace mdbg
