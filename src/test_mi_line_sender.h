#pragma once


#include <fstream>
#include <fstream>
#include <string>
#include <vector>
#include <string_view>
#include <iostream>
#include "utils/trace.h"



class TestMiLineSender {
public:
    TestMiLineSender(std::string path) {
        std::ifstream file(path);
        if (!file) utl::trace("Could not open file at {}.", path);

        std::string line;
        while (std::getline(file, line)) 
        {
            lines.push_back(line);
        }

    }

    std::string_view getsv() {
        return std::string_view{lines[count++]};
    }


    std::string gets() { 
        return lines[count++];
    }

    void list() {
        for (const auto& line : lines ) std::cout << line << "\n";
    }

    
private:
    std::vector<std::string> lines;
    size_t count = 0;
};
