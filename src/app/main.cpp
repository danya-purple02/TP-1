#include "app/ConcurrentDocumentProcessor.hpp"
#include "app/DocumentClient.hpp"
#include "app/DocumentDiscovery.hpp"
#include "app/RuntimeLibrary.hpp"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>
#include <variant>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
namespace fs = std::filesystem;

struct ElementPrinter
{
    void operator()(const Header& header) const
    {
        std::cout << std::left << std::setw(12) << "header" << header.content << '\n';
    }

    void operator()(const Paragraph& paragraph) const
    {
        std::cout << std::left << std::setw(12) << "paragraph" << paragraph.content << '\n';
    }

    void operator()(const OrderedList& list) const
    {
        std::cout << std::left << std::setw(12) << "olst"
                  << "[items: " << list.items.size() << ", numbering: " << (list.validNumbering ? "valid" : "invalid")
                  << "]\n";

        for (auto it = list.items.cbegin(); it != list.items.cend(); ++it)
        {
            std::cout << "    " << std::left << std::setw(12) << "olst_item" << it->number << ". " << it->content
                      << '\n';
        }
    }
};

std::string displayPath(const fs::path& path)
{
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}
} // namespace

// Use the native wide command line on Windows.
#ifdef _WIN32
int wmain(int argc, wchar_t* argv[])
#else
int main(int argc, char* argv[])
#endif
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    if (argc != 2)
    {
        std::cerr << "Usage: MarkdownParser.exe <directory>" << '\n';
        return 1;
    }

    try
    {
        const fs::path directory(argv[1]);
        const auto documents = DocumentDiscovery::findDocuments(directory);

        if (documents.empty())
        {
            std::cout << "No Markdown documents found." << '\n';
            return 0;
        }

        const RuntimeLibrary parser;
        const auto results = ConcurrentDocumentProcessor::process(documents, parser);
        const ElementPrinter printer;
        std::size_t succeeded = 0;
        int exitCode = 0;

        // Print results in the original sorted order after all workers have joined.
        for (std::size_t index = 0; index < documents.size(); ++index)
        {
            const auto name = displayPath(documents[index].filename());
            const auto& result = results[index];
            try
            {
                if (result.error)
                {
                    std::rethrow_exception(result.error);
                }
                const auto& elements = result.elements;

                std::cout << "=== Document: " << name << " ===\n";
                for (auto element = elements.cbegin(); element != elements.cend(); ++element)
                {
                    std::visit(printer, *element);
                }
                std::cout << '\n';
                ++succeeded;
            }
            catch (const DocumentError& exception)
            {
                std::cerr << "Document error [" << name << "]: " << exception.what() << '\n';
                exitCode = std::max(exitCode, 2);
            }
            catch (const fs::filesystem_error& exception)
            {
                std::cerr << "File system error [" << name << "]: " << exception.what() << '\n';
                exitCode = std::max(exitCode, 2);
            }
            catch (const std::exception& exception)
            {
                std::cerr << "Processing error [" << name << "]: " << exception.what() << '\n';
                exitCode = 3;
            }
            catch (...)
            {
                std::cerr << "Unknown processing error [" << name << "]\n";
                exitCode = 3;
            }
        }

        std::cout << "=== Summary ===\n"
                  << "Processed: " << documents.size() << '\n'
                  << "Succeeded: " << succeeded << '\n'
                  << "Failed: " << documents.size() - succeeded << '\n';
        return exitCode;
    }
    catch (const fs::filesystem_error& exception)
    {
        std::cerr << "Directory error: " << exception.what() << '\n';
        return 2;
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 3;
    }
}
