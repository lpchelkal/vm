#include "gc.hpp"
#include <cstddef>
#include <cstdint>
#include <vector>



const std::vector<uint64_t>& GarbageCollector::roots_at(size_t pc) const {
    static const std::vector<uint64_t> empty;
    auto it = ptr_maps.find(pc);
    return it == ptr_maps.end() ? empty : it->second;
}

void GarbageCollector::collect(size_t pc, size_t base) {
    heap.unmark_all();
    std::vector<BlockInfo*> to_check;
    auto mark_register = [&](size_t frame_base, uint64_t reg) {
        size_t index = frame_base + reg;
        if(index >= stack.size()) return;
        uint64_t addr = static_cast<uint64_t>(stack[index].asInt());
        if(BlockInfo* block = heap.mark(addr)) to_check.push_back(block);
    };
    for(uint64_t reg : roots_at(pc)) mark_register(base, reg);
    for(const FrameInfo& frame : frames)
        for(uint64_t reg : roots_at(frame.call_pc))
            mark_register(frame.base, reg);
    while(!to_check.empty()) {
        BlockInfo* block = to_check.back();
        to_check.pop_back();
        for(uint64_t off = 0; off + 8 <= block->size; ++off) {
            uint64_t value = static_cast<uint64_t>(heap.read64(block->virt_addr + off));
            if(value == 0) continue;
            if(BlockInfo* next = heap.mark(value)) to_check.push_back(next);
        }
    }
}
