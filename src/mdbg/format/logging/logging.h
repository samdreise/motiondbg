#pragma once
#include <chrono>
#include <filesystem>
#include <fstream>
#include <format>
#include <print>
#include <string_view>
#include <utility>
#include "mdbg/format/location_format.h"
#include "mdbg/format/formatting.h"


#ifndef MDBG_LOG_DIR
#error "MDBG_LOG_DIR is undefined in CMakeLists.txt"
#endif



class Logger {
protected:

    explicit Logger(std::string_view logger_name, std::string_view filename) {
        std::filesystem::path dir(MDBG_LOG_DIR);
        std::filesystem::create_directories(dir);

        path_ = dir / filename;

        file_.open(path_, std::ios::trunc); // overwrite the previous run's log
        
        if (!file_) std::println(stderr, "{} could not open file at {}", logger_name, path_.string());

    }

    // get current time
    static std::chrono::zoned_time<std::chrono::seconds> now() {
        using namespace std::chrono;
        return zoned_time{current_zone(), floor<seconds>(system_clock::now())}; // hey man just wondering what the time is
    }

    std::filesystem::path path_;
    std::ofstream file_;
};

class StatusLogger : public Logger {
public:
    StatusLogger(std::string_view logger_name, std::string_view filename) : Logger(logger_name, filename), name_(logger_name) {}

    template<typename... Args>
    void log(LocationFmt<Args...> fmt, Args&&... args) {
        auto msg = std::format(fmt.fmt, std::forward<Args>(args)...);
        auto func_name = extract_function_name(fmt.where.function_name());
        std::println(file_, "{}", msg);
    }
    
    template<typename... Args>
    void log_header(std::string header, LocationFmt<Args...> fmt, Args&&... args) {
        auto msg = std::format(fmt.fmt, std::forward<Args>(args)...);
        auto func_name = extract_function_name(fmt.where.function_name());
        std::print(file_, "{}{}[{:%F %T}]{}", ansi::dim, ansi::italic, now(), ansi::reset);
        std::print(file_, "{}{} {}::{}() {}", ansi::bright_yellow, ansi::bold, name_, func_name, ansi::reset);
        std::print(file_, " {}{}{} [\n", ansi::bold, header, ansi::reset);

        std::print(file_, "{}\n]\n\n", msg);
    }
    


    void seperator() { std::println(file_, "\n\n{}{}********************************************************************************{}\n", ansi::bold, ansi::blue, ansi::reset); }
    
    template<typename... Args>
    void simple_log(LocationFmt<Args...> fmt, Args&&... args) {
        auto msg = std::format(fmt.fmt, std::forward<Args>(args)...);
        auto func_name = extract_function_name(fmt.where.function_name());
        std::println(file_, "{}{}{}(){} : msg= {}", ansi::yellow, ansi::dim, func_name, ansi::reset, msg);
    }

    std::ofstream& os() { return file_; }

private:
    static std::string_view extract_function_name(std::string_view sv);
    std::string name_;
};




