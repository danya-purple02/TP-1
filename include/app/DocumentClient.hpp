#pragma once

#include <stdexcept>
#include <string>
#include <vector>

class DocumentError : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

class DocumentClient
{
public:
    explicit DocumentClient(const char* filePath);

    [[nodiscard]]
    const std::vector<std::string>& getLines() const noexcept;

private:
    std::vector<std::string> lines;
};
