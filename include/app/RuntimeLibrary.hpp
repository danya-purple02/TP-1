#pragma once

#include "common/MarkdownElement.hpp"

#include <memory>
#include <string>
#include <vector>

class RuntimeLibrary
{
public:
    RuntimeLibrary();
    ~RuntimeLibrary();

    RuntimeLibrary(const RuntimeLibrary&) = delete;
    RuntimeLibrary& operator=(const RuntimeLibrary&) = delete;

    [[nodiscard]]
    std::vector<MarkdownElement> parse(const std::vector<std::string>& lines) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
