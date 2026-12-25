#include "mdbg/interface.h"
#include "mdbg/mi/parser.h"
#include "mdbg/mi/records.h"
#include "mdbg/format/error/error.h"
#include "mdbg/format/logging/logging.h"
#include "mdbg/utils/string_helpers.h"
#include "mdbg/session/handler.h"

namespace mdbg {

using Clock = std::chrono::steady_clock;

Result<> Interface::start(const char* executable) {

    std::println(log_.os(), "\033[2J\033[3J\033[H");
    std::println(log_.os(), "{}########################################################################", ansi::green);
    std::println(log_.os(),   "Debugging program: {}", executable);
    std::println(log_.os(),   "########################################################################{}\n", ansi::reset);
    return bridge_.start(executable); //TODO - should catch failure here and log it
}

void Interface::request_command(std::string command, ResponseCallback callback) {
    const size_t token = next_command_token_++; // before increment
    log_.simple_log("{}{}{}{}{}", ansi::dim, ansi::italic, token, command, ansi::reset);

    pending_.emplace(token, std::move(callback));
    
    send_queue_.emplace_back(Pending{ .command = std::move(command), .token = token});
}

void Interface::request_exec_command(std::string command) {
    request_command(std::move(command), [this](const mi::Response& response){
        return on_exec_confirmation(response); 
    });
}


size_t Interface::pump() {
    send_commands();

    bridge_.drain_records(inbox_);

    for (mi::Record& record : inbox_) {
        const mi::Response response{std::move(record)};
        dispatch(response);
    }

    size_t drained = inbox_.size();

    inbox_.clear();

    send_commands(); // send any commands requested by the ResponseCallbacks

    return drained;
}

bool Interface::idle() const {
    return send_queue_.empty() && pending_.empty() && !target_running_; // nothing to do
}

bool Interface::pump_until_idle(std::chrono::milliseconds timeout) {
    const auto deadline = Clock::now() + timeout;
    size_t recieved = 0;
    while (true) {
        size_t drained = pump();
        recieved += drained;
        if (idle()) {
            log_.simple_log("Recieved {} records from gdb subprocess", recieved);
            return true; // nothing to do occured before deadline
        }
        if (!bridge_.wait_for_records(deadline)) {
            return false; // read attempts took longer than the deadline meaning not all pending_ were handled - gdb gone?
        }
    }


}

void Interface::frame_loaded(const Frame::Key& fk) {

    for (auto& handler : handlers_) {
        
    }

}

void Interface::send_commands() {
    for (const Pending& p : send_queue_) {

        auto sent = bridge_.send_command(p.command, p.token);
        if (!sent) {
            error_h_.report(add_fail_context(sent, "Could not send '{}'", p.command).error());
            pending_.erase(p.token); // will not get a response
        }

    }

    send_queue_.clear();
}


void Interface::dispatch(const mi::Response& response) {
    
    if (response.status() == mi::Status::Null) return;

    std::string_view response_class_colour = ansi::bright_red;

    bool print = false;

    if (response.get_async_class() && ( 
        *response.get_async_class() == mi::AsyncClass::Stopped ||
        *response.get_async_class() == mi::AsyncClass::Running ||
        *response.get_async_class() == mi::AsyncClass::BreakpointModified 
        )
    )
    {
        print = true;
        log_.seperator();
        log_.log_header(std::format("{}ASYNC CLASS", ansi::bright_magenta), "{}{}{}", 
                        ansi::dim, response.get_line(), ansi::reset
                        );
    }

    if (response.get_result_class()) {
        if (*response.get_result_class() == mi::ResultClass::Error) {
            log_.log_header(std::format("{} !! RESPONSE ERROR !!", ansi::bright_red), "{}{}{}{}",
                            ansi::red, ansi::underline, response.get_line(), ansi::reset);
        } else {
            log_.seperator();
            log_.log_header(std::format("{}RESULT CLASS", ansi::bright_green), "{}", response.get_line());
            print = true;
        }
    }

    if (print) {
        if (response.get_async_class()) {
            switch (*response.get_async_class()) {
                case mi::AsyncClass::Running:               response_class_colour = ansi::green;            break;
                case mi::AsyncClass::Stopped:               response_class_colour = ansi::red;              break;
                default: response_class_colour = ansi::reset;                                               break;
            }
        }

        if (response.get_result_class()) {
            switch (*response.get_result_class()) {
                    case mi::ResultClass::Running:          response_class_colour = ansi::green;            break;
                    case mi::ResultClass::Done:             response_class_colour = ansi::bright_yellow;    break;
                        default:  response_class_colour = ansi::bright_cyan;                                break;

            }
        }

        std::print(log_.os(), "{}{}{}{}=[\n", ansi::bold, response_class_colour, response.response_class_as_string(), ansi::reset);
        response.print(log_.os());
        std::print(log_.os(), "]\n\n{}", ansi::reset);

    }





    if (response.type() == mi::RecordType::Result) {
        if (!response.token()) { log_unexpected_response(response); return; }

        auto it = pending_.find(*response.token());
        if (it == pending_.end()) { log_unexpected_response(response); return; }

        ResponseCallback callback = std::move(it->second);
        pending_.erase(it);

        if (response.get_result_class() == mi::ResultClass::Running) target_running_ = true;

        if (callback) {
            auto result = callback(response);
            if (!result) error_h_.report(result.error()); // top level callsite of a bad callback - logged here
        }
        return;
    }

    if (response.get_async_class()) { dispatch_async(response); return; }

    log_unexpected_response(response);
}

void Interface::dispatch_async(const mi::Response& response) {

    if (*response.get_async_class() == mi::AsyncClass::Stopped) on_stopped(response);

}

void Interface::log_unexpected_response(const mi::Response& response) {
    log_.seperator();
    log_.log_header(std::format("{}UNEXPECTED RESPONSE RECIEVED", ansi::bright_blue), "{}", response.get_line());
}



// #### async callbacks ####

void Interface::on_stopped(const mi::Response& response) {
    stop_event_.reset();

    auto parsed = StopEvent::from(response.get());
    if (!parsed) {
        report_error(add_fail_context(parsed, "Could not read *stopped record: {}", response.get_line()).error());
        return;
    }
    
    stop_event_ = std::move(*parsed);

    target_running_ = false;

    for (auto& handler : handlers_) {
        log_.seperator();
        log_.log_header("HANDLER->ON_STOPPED()", "{}", handler->type);
        handler->on_stopped();
    }
}



















// ##### result callbacks #####

Result<> Interface::on_exec_confirmation(const mi::Response &response) {
    assert(!response.async() && response.get_result_class());

    if (*response.get_result_class() != mi::ResultClass::Running) 
        return fail(ErrorKind::UnexpectedResultClass, "Recieved: {}", response.get_line());

    target_running_ = true;
    log_.simple_log("{} - {}confirmation recieved{}", response.get_line(), ansi::green, ansi::reset);
    return {};
}



} // namespace mdbg
