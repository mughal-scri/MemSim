#include "Input.h"
#include <iostream>
#include <sstream>

InputResult Input::readLine(std::string& value, const std::string& prompt) {
    std::cout << prompt;
    if (!std::getline(std::cin, value)) {
        return INPUT_END;
    }
    return INPUT_OK;
}

InputResult Input::readInt(int& value, const std::string& prompt) {
    std::string line;
    InputResult result = readLine(line, prompt);
    if (result != INPUT_OK) {
        return result;
    }

    std::istringstream input(line);
    int parsed = 0;
    if (!(input >> parsed)) {
        return INPUT_INVALID;
    }
    input >> std::ws;
    if (!input.eof()) {
        return INPUT_INVALID;
    }

    value = parsed;
    return INPUT_OK;
}
