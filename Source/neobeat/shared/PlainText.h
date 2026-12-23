// Shared by NeoBeat, Batchcut and MidiJaQ - numbers in text, read and written the same way on every computer. The library's
// own readers (atof, strtof, the streams) follow the language settings of the whole program they run in. With Italian or
// German ones, and one other plug-in in the same project that switches them on is enough, "0.35" is read as 0, and every
// stock sound becomes another one. These always take the point.
// And a file's name as text: Windows takes a plain one for its old letters, not for the UTF-8 it is, so a folder with an
// accent in it was never found.
#pragma once

#include <charconv>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <locale>
#include <sstream>
#include <string>

namespace nsr
{
// The number a text begins with, 0 when it begins with none. `end` is where it stopped (at the start when there was none).
inline double plainNumber (const char* text, const char** end = nullptr)
{
    const char* s = text; while (*s == ' ' || *s == '\t') ++s;
    if (*s == '+') ++s;
    double v = 0.0;
   #if defined (__cpp_lib_to_chars) || defined (_MSC_VER)
    const auto got = std::from_chars (s, s + std::strlen (s), v);
    const bool there = got.ec == std::errc(); const char* after = got.ptr;
   #else
    std::istringstream in (s); in.imbue (std::locale::classic());
    const bool there = (bool) (in >> v); const char* after = ! there ? s : in.eof() ? s + std::strlen (s) : s + (size_t) in.tellg();
   #endif
    if (end != nullptr) *end = there ? after : text;
    return there ? v : 0.0;
}
// A line of numbers and words, taken apart with >>.
struct PlainIn : std::istringstream
{
    explicit PlainIn (const std::string& s) : std::istringstream (s) { imbue (std::locale::classic()); }
};
// A file or a text that numbers are written to with <<.
template <class Stream> Stream& plainOut (Stream& s) { s.imbue (std::locale::classic()); return s; }
inline std::filesystem::path pathOf (const std::string& name) { return std::filesystem::u8path (name); }
} // namespace nsr
