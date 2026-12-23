// NeoBeat — numbers too small to hear, and up to a hundred times slower to work with than any other (a tail or a filter that
// has all but died away is full of them), are taken as nothing while this is alive. A host does it for the audio thread;
// a thread of our own that makes sound needs it too.
#pragma once

#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif

namespace nb
{
class NoTinyNumbers
{
public:
   #if defined(__SSE__) || defined(_M_X64)
    NoTinyNumbers() noexcept : was (_mm_getcsr()) { _mm_setcsr (was | 0x8040u); }
    ~NoTinyNumbers() { _mm_setcsr (was); }
private:
    unsigned int was;
   #else
    NoTinyNumbers() noexcept {}
   #endif
public:
    NoTinyNumbers (const NoTinyNumbers&) = delete;
    NoTinyNumbers& operator= (const NoTinyNumbers&) = delete;
};
} // namespace nb
