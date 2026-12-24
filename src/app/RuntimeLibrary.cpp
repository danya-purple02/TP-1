#include "app/RuntimeLibrary.hpp"
#include "runtime/RunTime.hpp"

#include <windows.h>

#include <bit>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace
{
struct ModuleDeleter
{
    void operator()(HMODULE module) const noexcept
    {
        FreeLibrary(module);
    }
};

using ModuleHandle = std::unique_ptr<std::remove_pointer_t<HMODULE>, ModuleDeleter>;

std::runtime_error windowsError(const std::string& message, DWORD code)
{
    return std::runtime_error(message + " (Win32 error: " + std::to_string(code) + ").");
}

std::wstring getLibraryPath()
{
    std::vector<wchar_t> buffer(260);

    for (;;)
    {
        const auto capacity = static_cast<DWORD>(buffer.size());
        const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), capacity);

        if (length == 0)
        {
            const DWORD code = GetLastError();
            throw windowsError("Failed to get executable path", code);
        }

        if (length < capacity)
        {
            const std::wstring executable(buffer.data(), length);
            const auto separator = executable.find_last_of(L"\\/");

            if (separator == std::wstring::npos)
            {
                throw std::runtime_error("Failed to determine executable directory.");
            }

            return executable.substr(0, separator + 1) + L"runtime.dll";
        }

        if (buffer.size() >= 32768)
        {
            throw std::runtime_error("Executable path is too long.");
        }

        buffer.resize(buffer.size() * 2);
    }
}

ModuleHandle loadModule()
{
    const auto path = getLibraryPath();
    ModuleHandle module(LoadLibraryExW(
        path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS));

    if (!module)
    {
        const DWORD code = GetLastError();
        throw windowsError("Failed to load runtime.dll", code);
    }

    return module;
}

template <typename Function>
Function getFunction(HMODULE module, const char* name)
{
    const FARPROC address = GetProcAddress(module, name);

    if (address == nullptr)
    {
        const DWORD code = GetLastError();
        throw windowsError(std::string("Failed to resolve runtime.dll function: ") + name, code);
    }

    // Windows function pointers have the same representation for this target.
    static_assert(sizeof(Function) == sizeof(FARPROC));
    return std::bit_cast<Function>(address);
}

void checkStatus(LibraryStatus status, const LibraryError& error)
{
    if (status != LibraryStatus::Success)
    {
        throw std::runtime_error(std::string("Runtime library error: ") + error.message);
    }
}

std::string copyText(TextView text)
{
    if (text.data == nullptr)
    {
        if (text.size != 0)
        {
            throw std::runtime_error("Invalid text view returned by runtime.dll.");
        }

        return {};
    }

    return std::string(text.data, text.size);
}
} // namespace

struct RuntimeLibrary::Impl
{
    ModuleHandle module = loadModule();
    decltype(&parseDocument) parse = getFunction<decltype(&parseDocument)>(module.get(), "parseDocument");
    decltype(&getElementCount) count = getFunction<decltype(&getElementCount)>(module.get(), "getElementCount");
    decltype(&getElement) element = getFunction<decltype(&getElement)>(module.get(), "getElement");
    decltype(&getListItem) item = getFunction<decltype(&getListItem)>(module.get(), "getListItem");
    decltype(&releaseResult) release = getFunction<decltype(&releaseResult)>(module.get(), "releaseResult");
};

RuntimeLibrary::RuntimeLibrary()
    : impl(std::make_unique<Impl>())
{
}

RuntimeLibrary::~RuntimeLibrary() = default;

std::vector<MarkdownElement> RuntimeLibrary::parse(const std::vector<std::string>& lines) const
{
    std::vector<TextView> input;
    input.reserve(lines.size());

    for (auto it = lines.cbegin(); it != lines.cend(); ++it)
    {
        input.push_back(TextView{it->data(), it->size()});
    }

    ParseResultHandle* handle = nullptr;
    LibraryError error{};
    const auto status = impl->parse(input.data(), input.size(), &handle, &error);

    // Destroy the result before the library can be unloaded.
    const std::unique_ptr<ParseResultHandle, decltype(&releaseResult)> result(handle, impl->release);
    checkStatus(status, error);

    std::size_t count = 0;
    checkStatus(impl->count(result.get(), &count, &error), error);

    std::vector<MarkdownElement> elements;
    elements.reserve(count);

    for (std::size_t index = 0; index < count; ++index)
    {
        ElementView element{};
        checkStatus(impl->element(result.get(), index, &element, &error), error);

        switch (element.type)
        {
            case ElementType::Header:
                elements.emplace_back(Header{element.level, copyText(element.content)});
                break;

            case ElementType::Paragraph:
                elements.emplace_back(Paragraph{copyText(element.content)});
                break;

            case ElementType::OrderedList:
            {
                OrderedList list;
                list.validNumbering = element.validNumbering != 0;
                list.items.reserve(element.itemCount);

                for (std::size_t itemIndex = 0; itemIndex < element.itemCount; ++itemIndex)
                {
                    ListItemView item{};
                    checkStatus(impl->item(result.get(), index, itemIndex, &item, &error), error);
                    list.items.push_back(OrderedListItem{item.number, copyText(item.content)});
                }

                elements.emplace_back(std::move(list));
                break;
            }

            default:
                throw std::runtime_error("Unknown Markdown element returned by runtime.dll.");
        }
    }

    return elements;
}
