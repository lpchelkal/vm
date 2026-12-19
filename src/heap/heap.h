#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <vector>

class HeapError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

class BlockInfo {
public:
    uint64_t virt_addr;
    uint64_t real_addr;
    uint64_t size;
    bool flag;
    BlockInfo(uint64_t virt_addr, uint64_t real_addr, uint64_t size, bool flag = true)
        : virt_addr(virt_addr), real_addr(real_addr), size(size), flag(flag) {};
};

class Heap {
private:
    std::vector<uint8_t> memory;
    std::map<uint64_t, BlockInfo> blocks;
    uint64_t next_addr = 1ULL << 32;
    uint64_t offset = 0;

    uint64_t physical(uint64_t addr, size_t size) const;

    uint64_t new_addr(uint64_t size);
    uint64_t compress();
    bool try_alloc(uint64_t size, uint64_t& addr);

public:
    explicit Heap(uint64_t size) : memory(size, 0) {
        if (size == 0) throw HeapError("incorrect size");
    };
    Heap(const Heap&) = delete;
    Heap& operator=(const Heap&) = delete;

    uint64_t alloc(uint64_t size);
    void free(uint64_t addr);

    uint64_t read(uint64_t addr, size_t size) const;
    void write(uint64_t addr, uint64_t value, size_t size);

    void unmark_all();
    BlockInfo* mark(uint64_t addr);
};
