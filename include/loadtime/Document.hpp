#pragma once

#include <fstream>
#include <string>
#include <vector>

class Document
{
public:
    explicit Document(const std::string& filePath);

    [[nodiscard]]
    const std::vector<std::string>& getLines() const noexcept;

private:
    std::ifstream file;
    std::vector<std::string> lines;
};
