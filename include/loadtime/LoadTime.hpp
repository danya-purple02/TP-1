#pragma once

#include "common/LibraryTypes.hpp"

#ifdef _WIN32
    #ifdef LOADTIME_EXPORTS
        #define LOADTIME_API __declspec(dllexport)
    #else
        #define LOADTIME_API __declspec(dllimport)
    #endif
    #define LOADTIME_CALL __cdecl
#else
    #define LOADTIME_API
    #define LOADTIME_CALL
#endif

struct DocumentHandle;

extern "C"
{
// filePath is a null-terminated UTF-8 path.
// The output must not contain a previously owned handle.
LOADTIME_API LibraryStatus LOADTIME_CALL openDocument(
    const char* filePath, DocumentHandle** document, LibraryError* error) noexcept;

LOADTIME_API LibraryStatus LOADTIME_CALL getDocumentLineCount(
    const DocumentHandle* document, std::size_t* count, LibraryError* error) noexcept;

// The returned view is borrowed and valid until closeDocument is called.
LOADTIME_API LibraryStatus LOADTIME_CALL getDocumentLine(
    const DocumentHandle* document, std::size_t index, TextView* line, LibraryError* error) noexcept;

// Releases the document in the library that allocated it. Null is allowed.
LOADTIME_API void LOADTIME_CALL closeDocument(DocumentHandle* document) noexcept;
}
