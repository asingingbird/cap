#ifndef CAP_H
#define CAP_H

// If `CAP_ENABLE_DEBUG` is defined, cap will run some extra checks when building, parsing and accessing arguments.
// Disable `CAP_ENABLE_DEBUG` to achieve the best performance.
#ifndef NDEBUG
#define CAP_ENABLE_DEBUG
#endif

// `CAP_NO_EXCEPTIONS` controls whether cap should throw an exception or print a message when an error occurs.
// #define CAP_NO_EXCEPTIONS

// `CAP_COLORED_LOG` controls whether cap should print colored logs.
// Note:
// 1. Colors error logs when `CAP_NO_EXCEPTIONS` is defined, and also colors
//    `warning()` messages regardless of `CAP_NO_EXCEPTIONS`.
// #define CAP_COLORED_LOG

#include "app.hpp"

#endif // CAP_H
