#include "runtime/RunTime.hpp"
#include "runtime/MarkdownParser.hpp"

#include <algorithm>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <utility>

struct ParseResultHandle
{
    std::vector<MarkdownElement> elements;
};

namespace
{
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

TextView makeView(const std::string& text) noexcept
{
    return TextView{text.data(), text.size()};
}
} // namespace

LibraryStatus RUNTIME_CALL parseDocument(
    const TextView* lines, std::size_t count, ParseResultHandle** result, LibraryError* error) noexcept
{
    setError(error, "");

    if (result != nullptr)
    {
        *result = nullptr;
    }

    try
    {
        if (result == nullptr || (lines == nullptr && count != 0))
        {
            throw std::invalid_argument("Invalid parser input or result output pointer.");
        }

        std::vector<std::string> input;
        input.reserve(count);

        for (std::size_t index = 0; index < count; ++index)
        {
            const auto& line = lines[index];

            if (line.data == nullptr && line.size != 0)
            {
                throw std::invalid_argument("Invalid document line view.");
            }

            input.emplace_back(line.data == nullptr ? "" : line.data, line.size);
        }

        const MarkdownParser parser;
        *result = new ParseResultHandle{parser.parse(input)};
        return LibraryStatus::Success;
    }
    catch (const std::invalid_argument& exception)
    {
        setError(error, exception.what());
        return LibraryStatus::InvalidArgument;
    }
    catch (const std::exception& exception)
    {
        setError(error, exception.what());
        return LibraryStatus::InternalError;
    }
    catch (...)
    {
        setError(error, "Unknown parser error.");
        return LibraryStatus::InternalError;
    }
}

LibraryStatus RUNTIME_CALL getElementCount(
    const ParseResultHandle* result, std::size_t* count, LibraryError* error) noexcept
{
    setError(error, "");

    if (count != nullptr)
    {
        *count = 0;
    }

    if (result == nullptr || count == nullptr)
    {
        setError(error, "Invalid result or element count output pointer.");
        return LibraryStatus::InvalidArgument;
    }

    *count = result->elements.size();
    return LibraryStatus::Success;
}

LibraryStatus RUNTIME_CALL getElement(
    const ParseResultHandle* result, std::size_t index, ElementView* element, LibraryError* error) noexcept
{
    setError(error, "");

    if (element != nullptr)
    {
        *element = ElementView{};
    }

    if (result == nullptr || element == nullptr)
    {
        setError(error, "Invalid result or element output pointer.");
        return LibraryStatus::InvalidArgument;
    }

    if (index >= result->elements.size())
    {
        setError(error, "Markdown element index is out of range.");
        return LibraryStatus::OutOfRange;
    }

    const auto& value = result->elements[index];

    if (const auto* header = std::get_if<Header>(&value))
    {
        element->type = ElementType::Header;
        element->level = header->level;
        element->content = makeView(header->content);
    }
    else if (const auto* paragraph = std::get_if<Paragraph>(&value))
    {
        element->type = ElementType::Paragraph;
        element->content = makeView(paragraph->content);
    }
    else if (const auto* list = std::get_if<OrderedList>(&value))
    {
        element->type = ElementType::OrderedList;
        element->itemCount = list->items.size();
        element->validNumbering = list->validNumbering ? 1U : 0U;
    }
    else
    {
        setError(error, "Unknown Markdown element type.");
        return LibraryStatus::InternalError;
    }

    return LibraryStatus::Success;
}

LibraryStatus RUNTIME_CALL getListItem(
    const ParseResultHandle* result, std::size_t elementIndex, std::size_t itemIndex,
    ListItemView* item, LibraryError* error) noexcept
{
    setError(error, "");

    if (item != nullptr)
    {
        *item = ListItemView{};
    }

    if (result == nullptr || item == nullptr)
    {
        setError(error, "Invalid result or list item output pointer.");
        return LibraryStatus::InvalidArgument;
    }

    if (elementIndex >= result->elements.size())
    {
        setError(error, "Markdown element index is out of range.");
        return LibraryStatus::OutOfRange;
    }

    const auto* list = std::get_if<OrderedList>(&result->elements[elementIndex]);

    if (list == nullptr)
    {
        setError(error, "The selected element is not an ordered list.");
        return LibraryStatus::InvalidArgument;
    }

    if (itemIndex >= list->items.size())
    {
        setError(error, "Ordered list item index is out of range.");
        return LibraryStatus::OutOfRange;
    }

    const auto& value = list->items[itemIndex];
    *item = ListItemView{value.number, makeView(value.content)};
    return LibraryStatus::Success;
}

void RUNTIME_CALL releaseResult(ParseResultHandle* result) noexcept
{
    delete result;
}
