#pragma once
#include <stdexcept>
#include <string>
namespace minic {
struct Position { int line = 1; int column = 1; };
class Diagnostic : public std::runtime_error {
public:
    std::string stage;
    Position pos;
    Diagnostic(std::string s, Position p, const std::string& message)
        : std::runtime_error(message), stage(std::move(s)), pos(p) {}
};
}
