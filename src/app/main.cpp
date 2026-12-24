#include "app/DocumentClient.hpp"
#include "app/RuntimeLibrary.hpp"

#include <iostream>
#include <iomanip>
#include <exception>
#include <variant>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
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
} // namespace

int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    // Validate command-line arguments
    if (argc != 2)
    {
        std::cerr << "Usage: MarkdownParser.exe <document.md>" << '\n';

        return 1;
    }

    try
    {
        // Read document using the load-time library
        const DocumentClient document(argv[1]);

        // Load the run-time library and parse the document
        const RuntimeLibrary parser;

        const auto elements = parser.parse(document.getLines());

        // Print extracted elements
        const ElementPrinter printer;

        for (auto it = elements.cbegin(); it != elements.cend(); ++it)
        {
            std::visit(printer, *it);
        }
    }
    catch (const DocumentError& exception)
    {
        std::cerr << exception.what() << '\n';
        return 2;
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 3;
    }

    return 0;
}
