#include "loadtime/Document.hpp"

#include <filesystem>
#include <ios>
#include <utility>

Document::Document(const std::string& filePath)
    : file(std::filesystem::path(std::u8string(filePath.begin(), filePath.end())), std::ios::binary)
{
    if (!file.is_open())
    {
        throw std::ios_base::failure("Failed to open document: " + filePath);
    }

    std::string line;

    while (std::getline(file, line))
    {
        // Remove CR from CRLF line endings
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        // Remove UTF-8 BOM from the first line
        if (lines.empty() && line.starts_with("\xEF\xBB\xBF"))
        {
            line.erase(0, 3);
        }

        lines.push_back(std::move(line));
    }

    if (file.bad() || !file.eof())
    {
        throw std::ios_base::failure("Failed to read document: " + filePath);
    }
}

const std::vector<std::string>& Document::getLines() const noexcept
{
    return lines;
}
