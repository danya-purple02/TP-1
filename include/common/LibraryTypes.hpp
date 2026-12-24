#pragma once

#include <cstddef>
#include <cstdint>

enum class LibraryStatus : std::uint32_t
{
    Success = 0,
    InvalidArgument = 1,
    FileError = 2,
    InternalError = 3,
    OutOfRange = 4
};

struct LibraryError
{
    char message[1024];
};

struct TextView
{
    const char* data;
    std::size_t size;
};
