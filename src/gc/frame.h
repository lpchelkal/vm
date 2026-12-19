#pragma once

#include <cstddef>

struct Frame {
    size_t returnPs;    // адрес возврата (инструкция после CALL)
    size_t returnBase;  // base вызывающего кадра
};
