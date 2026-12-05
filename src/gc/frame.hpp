#pragma once

#include <cstddef>

struct FrameInfo {
    size_t base;     // base вызывающего кадра
    size_t call_pc;  // pc инструкции CALL в этом кадре
};
