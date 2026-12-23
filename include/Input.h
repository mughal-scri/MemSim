#ifndef INPUT_H
#define INPUT_H

#include <string>

enum InputResult {
    INPUT_OK,
    INPUT_INVALID,
    INPUT_END
};

class Input {
public:
    static InputResult readInt(int& value, const std::string& prompt);
    static InputResult readLine(std::string& value, const std::string& prompt);
};

#endif
