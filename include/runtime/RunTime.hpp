#pragma once

#include "common/LibraryTypes.hpp"

#ifdef _WIN32
#define RUNTIME_CALL __cdecl
#else
#define RUNTIME_CALL
#endif

struct ParseResultHandle;

enum class ElementType : std::uint32_t
{
    Unknown = 0,
    Header = 1,
    Paragraph = 2,
    OrderedList = 3
};

struct ElementView
{
    ElementType type;
    std::uint32_t level;
    TextView content;
    std::size_t itemCount;
    std::uint32_t validNumbering;
};

struct ListItemView
{
    std::uint32_t number;
    TextView content;
};

extern "C"
{
    // Input views are borrowed only for the duration of this call.
    // The output must not contain a previously owned handle.
    LibraryStatus RUNTIME_CALL parseDocument(const TextView* lines, std::size_t count, ParseResultHandle** result,
                                             LibraryError* error) noexcept;

    LibraryStatus RUNTIME_CALL getElementCount(const ParseResultHandle* result, std::size_t* count,
                                               LibraryError* error) noexcept;

    // Returned text views remain valid until releaseResult is called.
    LibraryStatus RUNTIME_CALL getElement(const ParseResultHandle* result, std::size_t index, ElementView* element,
                                          LibraryError* error) noexcept;

    LibraryStatus RUNTIME_CALL getListItem(const ParseResultHandle* result, std::size_t elementIndex,
                                           std::size_t itemIndex, ListItemView* item, LibraryError* error) noexcept;

    // Releases the result in the module that created it. Null is allowed.
    void RUNTIME_CALL releaseResult(ParseResultHandle* result) noexcept;
}
