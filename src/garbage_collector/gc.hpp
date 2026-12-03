#pragma once

#include <cstddef>
#include <vector>
#include "../verifier/verifier.h"



class GarbageCollector {
private:
    std::vector<std::vector<size_t>> ptr_maps;
public:
    void check_ptrs(size_t pc);
};