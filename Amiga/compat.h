/* One task, so a lock has nothing to do. */
#include <string>
#include <mutex>
#include <cmath>
namespace std {
#ifndef _GLIBCXX_HAS_GTHREADS
struct recursive_mutex { void lock() {} void unlock() {} bool try_lock() { return true; } };
#endif
}
