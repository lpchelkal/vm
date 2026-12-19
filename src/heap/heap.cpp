#include "heap.h"

#include <cstdint>
#include <cstring>

uint64_t Heap::physical(uint64_t addr, size_t size) const {
    auto found = blocks.upper_bound(addr);
    if (found == blocks.begin())
        throw HeapError("address is not allocated");
    --found;

    if (!found->second.flag)
        throw HeapError("use after free");

    uint64_t start = found->first;
    if (addr - start + size > found->second.size)
        throw HeapError("access beyond allocated block");

    return found->second.real_addr + (addr - start);
}

uint64_t Heap::new_addr(uint64_t size) {
    uint64_t res = next_addr;
    next_addr += size;
    return res;
}

uint64_t Heap::compress() {
    uint64_t offset = 0;
    for (auto block = blocks.begin(); block != blocks.end();) {
        bool flag = block->second.flag;
        uint64_t real_addr = block->second.real_addr;
        uint64_t size = block->second.size;
        if (flag) {
            if (real_addr > offset) {
                std::memmove(memory.data() + offset, memory.data() + real_addr, size);
                block->second.real_addr = offset;
            }
            offset += size;
            ++block;
        } else
            block = blocks.erase(block);
    }
    return offset;
}

void Heap::unmark_all() {
    for (auto& block : blocks) block.second.flag = false;
    return;
}

BlockInfo* Heap::mark(uint64_t addr) {
    auto found = blocks.upper_bound(addr);
    if (found == blocks.begin()) return nullptr;
    --found;

    BlockInfo& block = found->second;
    if (addr >= block.virt_addr + block.size) return nullptr;
    if (block.flag) return nullptr;

    block.flag = true;
    return &block;
}

bool Heap::try_alloc(uint64_t size, uint64_t& addr) {
    if (size + offset > memory.size()) return false;
    addr = new_addr(size);
    return true;
}

uint64_t Heap::alloc(uint64_t size) {
    if (size == 0) throw HeapError("size must be > 0");
    uint64_t addr;
    if (!try_alloc(size, addr)) offset = compress();
    if (!try_alloc(size, addr)) throw HeapError("not enough memory");
    blocks.emplace(addr, BlockInfo(addr, offset, size));
    offset += size;
    return addr;
}

void Heap::free(uint64_t addr) {
    auto found = blocks.find(addr);
    if (found == blocks.end() || !found->second.flag)
        throw HeapError("incorrect address");
    blocks.erase(found);
    return;
}

uint64_t Heap::read(uint64_t addr, size_t size) const {
    uint64_t value = 0;
    std::memcpy(&value, memory.data() + physical(addr, size), size);
    return value;
}

void Heap::write(uint64_t addr, uint64_t value, size_t size) {
    std::memcpy(memory.data() + physical(addr, size), &value, size);
}
