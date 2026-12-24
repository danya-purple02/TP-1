#include "app/RuntimeLibrary.hpp"
#include "loadtime/LoadTime.hpp"
#include "runtime/RunTime.hpp"

#include <windows.h>

#include <bit>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <type_traits>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

struct ModuleDeleter
{
    void operator()(HMODULE module) const noexcept
    {
        FreeLibrary(module);
    }
};

using Module = std::unique_ptr<std::remove_pointer_t<HMODULE>, ModuleDeleter>;
using Document = std::unique_ptr<DocumentHandle, decltype(&closeDocument)>;
using Result = std::unique_ptr<ParseResultHandle, decltype(&releaseResult)>;

template <typename Function>
Function resolve(HMODULE module, const char* name)
{
    const auto address = GetProcAddress(module, name);
    require(address != nullptr, name);
    static_assert(sizeof(Function) == sizeof(FARPROC));
    return std::bit_cast<Function>(address);
}

struct RuntimeApi
{
    static Module load()
    {
        Module module{LoadLibraryW(L"runtime.dll")};
        require(module != nullptr, "Failed to load runtime.dll.");
        return module;
    }

    Module module = load();
    decltype(&parseDocument) parse = resolve<decltype(&parseDocument)>(module.get(), "parseDocument");
    decltype(&getElementCount) count = resolve<decltype(&getElementCount)>(module.get(), "getElementCount");
    decltype(&getElement) element = resolve<decltype(&getElement)>(module.get(), "getElement");
    decltype(&getListItem) item = resolve<decltype(&getListItem)>(module.get(), "getListItem");
    decltype(&releaseResult) release = resolve<decltype(&releaseResult)>(module.get(), "releaseResult");
};

Document open(const char* path)
{
    DocumentHandle* raw = nullptr;
    LibraryError error{};
    const auto status = openDocument(path, &raw, &error);
    Document document(raw, &closeDocument);
    require(status == LibraryStatus::Success && document != nullptr, "Failed to open test document.");
    return document;
}

Result parse(const RuntimeApi& api, std::string_view text)
{
    const TextView view{text.data(), text.size()};
    ParseResultHandle* raw = nullptr;
    LibraryError error{};
    const auto status = api.parse(&view, 1, &raw, &error);
    Result result(raw, api.release);
    require(status == LibraryStatus::Success && result != nullptr, "Failed to parse test document.");
    return result;
}

void testLoadTimeErrors()
{
    LibraryError error{};
    DocumentHandle* raw = nullptr;
    require(openDocument(nullptr, &raw, &error) == LibraryStatus::InvalidArgument &&
                raw == nullptr && error.message[0] != '\0', "Invalid path was not rejected.");
    require(openDocument("data/__missing_test_file__.md", &raw, &error) == LibraryStatus::FileError &&
                raw == nullptr && error.message[0] != '\0', "File exception was not translated.");
    auto document = open("data/headings.md");
    std::size_t count = 0;
    require(getDocumentLineCount(document.get(), &count, &error) == LibraryStatus::Success, "Missing line count.");
    TextView line{};
    require(getDocumentLine(document.get(), count, &line, &error) == LibraryStatus::OutOfRange &&
                error.message[0] != '\0', "Invalid line index was not rejected.");
    closeDocument(nullptr);
}

void testIndependentDocuments()
{
    LibraryError error{};
    auto first = open("data/headings.md");
    auto second = open("data/empty.md");
    std::size_t count = 0;
    require(first.get() != second.get(), "Document handles are not independent.");
    require(getDocumentLineCount(second.get(), &count, &error) == LibraryStatus::Success && count == 0,
            "Empty document is not empty.");
    TextView line{};
    require(getDocumentLine(first.get(), 0, &line, &error) == LibraryStatus::Success, "Missing first line.");
    const std::string original(line.data, line.size);
    require(!original.empty(), "First line is empty.");
    second.reset();
    require(getDocumentLine(first.get(), 0, &line, &error) == LibraryStatus::Success &&
                std::string_view(line.data, line.size) == original, "First document was changed.");
}

void testRunTimeErrors()
{
    const RuntimeApi api;
    LibraryError error{};
    ParseResultHandle* raw = nullptr;
    require(api.parse(nullptr, 1, &raw, &error) == LibraryStatus::InvalidArgument &&
                raw == nullptr && error.message[0] != '\0', "Parser exception was not translated.");
    const TextView invalid{nullptr, 1};
    require(api.parse(&invalid, 1, &raw, &error) == LibraryStatus::InvalidArgument &&
                raw == nullptr && error.message[0] != '\0', "Invalid line view was not rejected.");
    api.release(nullptr);
}

void testIndependentResults()
{
    const RuntimeApi api;
    LibraryError error{};
    auto first = parse(api, "# First");
    auto second = parse(api, "1. Second");
    require(first.get() != second.get(), "Result handles are not independent.");
    std::size_t count = 0;
    require(api.count(second.get(), &count, &error) == LibraryStatus::Success && count == 1, "Invalid result count.");
    ListItemView item{};
    require(api.item(second.get(), 0, 0, &item, &error) == LibraryStatus::Success && item.number == 1 &&
                std::string_view(item.content.data, item.content.size) == "Second", "Invalid list item.");
    require(api.item(second.get(), 0, 1, &item, &error) == LibraryStatus::OutOfRange, "Invalid item index accepted.");
    second.reset();
    ElementView element{};
    require(api.element(first.get(), 0, &element, &error) == LibraryStatus::Success &&
                element.type == ElementType::Header && element.level == 1 &&
                std::string_view(element.content.data, element.content.size) == "First", "First result was changed.");
    require(api.element(first.get(), 1, &element, &error) == LibraryStatus::OutOfRange, "Invalid element index accepted.");
}

void testRepeatedLoading()
{
    require(GetModuleHandleW(L"runtime.dll") == nullptr, "Runtime library loaded before explicit request.");
    for (unsigned int index = 0; index < 3; ++index)
    {
        std::vector<MarkdownElement> elements;
        {
            const RuntimeLibrary library;
            require(GetModuleHandleW(L"runtime.dll") != nullptr, "Runtime library was not loaded.");
            elements = library.parse({"# Heading"});
        }
        require(GetModuleHandleW(L"runtime.dll") == nullptr, "Runtime library was not unloaded.");
        require(elements.size() == 1 && std::get<Header>(elements.front()).content == "Heading",
                "Application-owned result did not survive DLL unloading.");
    }
}
} // namespace

int main(int argc, char* argv[])
{
    try
    {
        require(argc == 2, "Expected one DLL test name.");
        const std::string_view name = argv[1];
        if (name == "loadtime-errors")
        {
            testLoadTimeErrors();
        }
        else if (name == "independent-documents")
        {
            testIndependentDocuments();
        }
        else if (name == "runtime-errors")
        {
            testRunTimeErrors();
        }
        else if (name == "independent-results")
        {
            testIndependentResults();
        }
        else if (name == "repeated-loading")
        {
            testRepeatedLoading();
        }
        else
        {
            throw std::invalid_argument("Unknown DLL test name.");
        }
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 1;
    }
    return 0;
}
