#pragma once

#include <filesystem>
#include <utility>
#include <fstream>
#include <print>
#include <chrono>
#include "error.h"


namespace utl {

class ErrorHandler {
public:

    explicit ErrorHandler(const std::filesystem::path& path)
        : file_(path, std::ios::app)
    {
        if (!file_) {
            std::println(stderr, "ErrorLog: couldn't open {}, logging to stderr instead", path.string());
        }
    }

    void report(const Error& e) {
        const auto current_time = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());

        if (file_) {
            std::println(file_, "{:%F %T} {}", current_time, e);
            file_.flush();
        }

        std::println(stderr, "{}", e); // dev echo - swap for utl::trace in the project
        
        if (error_was_critical(e.kind)) critical_errors_.push_back(e);
    
    }

    std::vector<Error> take_critical() {
        return std::exchange(critical_errors_, {});
    }


private:

    std::ofstream file_;
    std::vector<Error> critical_errors_;

};


}
