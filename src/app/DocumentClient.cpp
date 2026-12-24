#include "app/DocumentClient.hpp"
#include "loadtime/LoadTime.hpp"

#include <memory>

namespace
{
void checkStatus(LibraryStatus status, const LibraryError& error)
{
    if (status == LibraryStatus::Success)
    {
        return;
    }

    if (status == LibraryStatus::FileError)
    {
        throw DocumentError(error.message);
    }

    throw std::runtime_error(error.message);
}
} // namespace

DocumentClient::DocumentClient(const char* filePath)
{
    DocumentHandle* handle = nullptr;
    LibraryError error{};

    const auto status = openDocument(filePath, &handle, &error);

    // Always release the handle using the library that created it.
    const std::unique_ptr<DocumentHandle, decltype(&closeDocument)> document(handle, &closeDocument);
    checkStatus(status, error);

    std::size_t count = 0;
    checkStatus(getDocumentLineCount(document.get(), &count, &error), error);
    lines.reserve(count);

    // Copy borrowed strings into application-owned storage.
    for (std::size_t index = 0; index < count; ++index)
    {
        TextView line{};
        checkStatus(getDocumentLine(document.get(), index, &line, &error), error);
        lines.emplace_back(line.data, line.size);
    }
}

const std::vector<std::string>& DocumentClient::getLines() const noexcept
{
    return lines;
}
