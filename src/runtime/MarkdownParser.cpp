#include "runtime/MarkdownParser.hpp"

#include <regex>
#include <utility>

namespace
{
std::string trim(const std::string& text)
{
    const auto first = text.find_first_not_of(" \t");

    if (first == std::string::npos)
    {
        return {};
    }

    const auto last = text.find_last_not_of(" \t");

    return text.substr(first, last - first + 1);
}
} // namespace

MarkdownParser::MarkdownParser()
    : headerPattern(R"(^(#{1,6})[ \t]+([^ \t].*)$)"), orderedListPattern(R"(^([0-9]{1,9})\.[ \t]+([^ \t].*)$)"),
      emptyLinePattern(R"(^[ \t]*$)"), fenceOpeningPattern(R"(^[ ]{0,3}(`{3,}|~{3,}).*$)"),
      fenceClosingPattern(R"(^[ ]{0,3}(`{3,}|~{3,})[ \t]*$)"),
      unsupportedPattern(R"(^([ \t]+[0-9]{1,9}\.[ \t]+|[ \t]*[-+*][ \t]+|[ \t]*>|[ ]{4,}|\t).*$)"),
      horizontalRulePattern(R"(^[ ]{0,3}((\*[ \t]*){3,}|(-[ \t]*){3,}|(_[ \t]*){3,})$)")
{
}

std::vector<MarkdownElement> MarkdownParser::parse(const std::vector<std::string>& lines) const
{
    std::vector<MarkdownElement> elements;

    std::string paragraphBuffer;
    OrderedList listBuffer;

    std::string fenceMarker;

    // Save the accumulated paragraph
    auto flushParagraph = [&]()
    {
        if (!paragraphBuffer.empty())
        {
            elements.emplace_back(Paragraph{std::move(paragraphBuffer)});

            paragraphBuffer.clear();
        }
    };

    // Save the accumulated ordered list
    auto flushList = [&]()
    {
        if (!listBuffer.items.empty())
        {
            elements.emplace_back(std::move(listBuffer));

            listBuffer = OrderedList{};
        }
    };

    // Iterate over document lines
    for (auto it = lines.cbegin(); it != lines.cend(); ++it)
    {
        const std::string& line = *it;

        std::smatch match;

        // Skip fenced code blocks
        if (!fenceMarker.empty())
        {
            if (std::regex_match(line, match, fenceClosingPattern))
            {
                const std::string marker = match[1].str();

                if (marker.front() == fenceMarker.front() && marker.size() >= fenceMarker.size())
                {
                    fenceMarker.clear();
                }
            }

            continue;
        }

        // Detect the beginning of a code block
        if (std::regex_match(line, match, fenceOpeningPattern))
        {
            flushParagraph();
            flushList();

            fenceMarker = match[1].str();

            continue;
        }

        // Detect an empty line
        if (std::regex_match(line, emptyLinePattern))
        {
            flushParagraph();
            flushList();

            continue;
        }

        // Detect a header
        if (std::regex_match(line, match, headerPattern))
        {
            flushParagraph();
            flushList();

            const auto level = static_cast<unsigned int>(match[1].length());

            elements.emplace_back(Header{level, trim(match[2].str())});

            continue;
        }

        // Detect an ordered list item
        if (std::regex_match(line, match, orderedListPattern))
        {
            flushParagraph();

            const auto number = static_cast<unsigned int>(std::stoul(match[1].str()));

            // Start a new list when numbering restarts
            if (number == 1 && !listBuffer.items.empty())
            {
                flushList();
            }

            // Calculate the expected item number
            const unsigned int expectedNumber = listBuffer.items.empty() ? 1 : listBuffer.items.back().number + 1;

            // Validate numbering
            if (number != expectedNumber)
            {
                listBuffer.validNumbering = false;
            }

            // Append the item to the current list
            listBuffer.items.push_back(OrderedListItem{number, trim(match[2].str())});

            continue;
        }

        // Skip nested list content
        if (!listBuffer.items.empty() && (line.front() == ' ' || line.front() == '\t'))
        {
            continue;
        }

        // Detect unsupported elements
        if (std::regex_match(line, unsupportedPattern) || std::regex_match(line, horizontalRulePattern))
        {
            flushParagraph();
            flushList();

            continue;
        }

        // Process a paragraph line
        flushList();

        if (!paragraphBuffer.empty())
        {
            paragraphBuffer += ' ';
        }

        paragraphBuffer += trim(line);
    }

    // Save remaining elements at the end of the document
    flushParagraph();
    flushList();

    return elements;
}
