#include "loadtime/LoadTime.hpp"
#include "loadtime/Document.hpp"

#include <algorithm>
#include <cstring>
#include <exception>
#include <ios>

struct DocumentHandle
{
    explicit DocumentHandle(const char* filePath)
        : document(filePath)
    {
    }

    Document document;
};

namespace
{
// Copy diagnostics into caller-owned storage without allocating memory.
void setError(LibraryError* error, const char* message) noexcept
{
    if (error == nullptr)
    {
        return;
    }

    const auto length = std::min(std::strlen(message), sizeof(error->message) - 1);
    std::memcpy(error->message, message, length);
    error->message[length] = '\0';
}
} // namespace

LibraryStatus LOADTIME_CALL openDocument(
    const char* filePath, DocumentHandle** document, LibraryError* error) noexcept
{
    setError(error, "");

    if (document == nullptr)
    {
        setError(error, "Invalid document output pointer.");
        return LibraryStatus::InvalidArgument;
    }

    *document = nullptr;

    if (filePath == nullptr)
    {
        setError(error, "Invalid document path.");
        return LibraryStatus::InvalidArgument;
    }

    try
    {
        *document = new DocumentHandle(filePath);
        return LibraryStatus::Success;
    }
    catch (const std::ios_base::failure& exception)
    {
        setError(error, exception.what());
        return LibraryStatus::FileError;
    }
    catch (const std::exception& exception)
    {
        setError(error, exception.what());
        return LibraryStatus::InternalError;
    }
    catch (...)
    {
        setError(error, "Unknown document error.");
        return LibraryStatus::InternalError;
    }
}

LibraryStatus LOADTIME_CALL getDocumentLineCount(
    const DocumentHandle* document, std::size_t* count, LibraryError* error) noexcept
{
    setError(error, "");

    if (count != nullptr)
    {
        *count = 0;
    }

    if (document == nullptr || count == nullptr)
    {
        setError(error, "Invalid document or line count output pointer.");
        return LibraryStatus::InvalidArgument;
    }

    *count = document->document.getLines().size();
    return LibraryStatus::Success;
}

LibraryStatus LOADTIME_CALL getDocumentLine(
    const DocumentHandle* document, std::size_t index, TextView* line, LibraryError* error) noexcept
{
    setError(error, "");

    if (line != nullptr)
    {
        *line = TextView{};
    }

    if (document == nullptr || line == nullptr)
    {
        setError(error, "Invalid document or line output pointer.");
        return LibraryStatus::InvalidArgument;
    }

    const auto& lines = document->document.getLines();

    if (index >= lines.size())
    {
        setError(error, "Document line index is out of range.");
        return LibraryStatus::OutOfRange;
    }

    const auto& text = lines[index];
    *line = TextView{text.data(), text.size()};
    return LibraryStatus::Success;
}

void LOADTIME_CALL closeDocument(DocumentHandle* document) noexcept
{
    delete document;
}
