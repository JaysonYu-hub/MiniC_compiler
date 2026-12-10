#pragma once
#include "backend/backend.hpp"
#include <optional>
namespace minic {
struct ExecutionResult {
    std::vector<std::optional<int64_t>> slots;
    int64_t returnValue = 0;
    size_t steps = 0;
};
ExecutionResult execute(const VMProgram& program, size_t stepLimit = 1000000);
void printResult(const VMProgram& program, const ExecutionResult& result, std::ostream& out);
}
