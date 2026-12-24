#pragma once

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace DocumentDiscovery
{
namespace fs = std::filesystem;

[[nodiscard]] inline bool isMarkdownFile(const fs::path& path)
{
    auto extension = path.extension().native();

    // Markdown extensions contain only ASCII characters.
    for (auto& character : extension)
    {
        using Character = fs::path::value_type;
        if (character >= static_cast<Character>('A') && character <= static_cast<Character>('Z'))
        {
            character = static_cast<Character>(character + ('a' - 'A'));
        }
    }

    return extension == fs::path(".md").native() || extension == fs::path(".markdown").native();
}

[[nodiscard]] inline std::vector<fs::path> findDocuments(const fs::path& directory)
{
    std::vector<fs::path> documents;

    // Do not recurse into subdirectories or follow symbolic links.
    for (auto it = fs::directory_iterator(directory); it != fs::directory_iterator(); ++it)
    {
        if (isMarkdownFile(it->path()) && fs::is_regular_file(it->symlink_status()))
        {
            documents.push_back(it->path());
        }
    }

    // Directory enumeration order is unspecified.
    std::sort(documents.begin(), documents.end());
    return documents;
}
} // namespace DocumentDiscovery
