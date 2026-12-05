#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include "../core/value.h"
#include "../verifier/verifier.h"
#include "../heap/heap.h"
#include "frame.hpp"



class GarbageCollector {
public:
    explicit GarbageCollector(Heap& heap, const std::vector<Value>& stack, const std::vector<FrameInfo>& frames, const Verifier::RootMap& ptr_maps):
        heap(heap), stack(stack), frames(frames), ptr_maps(ptr_maps) {};

    const std::vector<uint64_t>& roots_at(size_t pc) const;
    void collect(size_t pc, size_t base);
private:
    Heap& heap;
    const std::vector<Value>& stack;
    const std::vector<FrameInfo>& frames;
    Verifier::RootMap ptr_maps;
};
